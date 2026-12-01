#include "snow_shot/image/stampimageprocessor.h"

#include "snowimageqtcodec.h"

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>

#ifdef Q_OS_WIN
#include <QScopeGuard>
#include <QTransform>
#include <wrl/client.h>
#include <wincodec.h>
#endif

#include <opencv2/imgproc.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <map>
#include <numeric>
#include <vector>

namespace snow_shot::image {
namespace {

constexpr qint64 maxPixels = 8 * 1024 * 1024;
constexpr qint64 maxFileBytes = 32 * 1024 * 1024;

bool allowedSize(QSize size) {
    return !size.isEmpty() && qint64(size.width()) * size.height() <= maxPixels;
}

#ifdef Q_OS_WIN
using Microsoft::WRL::ComPtr;

QImage orientWindowsJpeg(QImage image, IWICBitmapFrameDecode* frame) {
    ComPtr<IWICMetadataQueryReader> metadata;
    if (FAILED(frame->GetMetadataQueryReader(&metadata)))
        return image;

    PROPVARIANT value{};
    const auto clearValue = qScopeGuard([&] { PropVariantClear(&value); });
    if (FAILED(metadata->GetMetadataByName(L"/app1/ifd/{ushort=274}", &value)) ||
        value.vt != VT_UI2 || value.uiVal < 2 || value.uiVal > 8)
        return image;

    const std::array transforms{
        QTransform(-1, 0, 0, 1, 0, 0), QTransform(-1, 0, 0, -1, 0, 0),
        QTransform(1, 0, 0, -1, 0, 0), QTransform(0, 1, 1, 0, 0, 0),
        QTransform(0, 1, -1, 0, 0, 0), QTransform(0, -1, -1, 0, 0, 0),
        QTransform(0, -1, 1, 0, 0, 0),
    };
    return image.transformed(transforms[value.uiVal - 2]);
}

QImage decodeWindowsJpeg(QByteArray& bytes) {
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE)
        return {};
    const auto uninitialize = qScopeGuard([apartment] {
        if (SUCCEEDED(apartment))
            CoUninitialize();
    });

    ComPtr<IWICImagingFactory2> factory;
    ComPtr<IWICStream> stream;
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory2, nullptr, CLSCTX_INPROC_SERVER,
                                IID_PPV_ARGS(&factory))) ||
        FAILED(factory->CreateStream(&stream)) ||
        FAILED(stream->InitializeFromMemory(reinterpret_cast<BYTE*>(bytes.data()),
                                            static_cast<DWORD>(bytes.size()))) ||
        FAILED(factory->CreateDecoder(GUID_ContainerFormatJpeg, &GUID_VendorMicrosoft, &decoder)) ||
        FAILED(decoder->Initialize(stream.Get(), WICDecodeMetadataCacheOnDemand)) ||
        FAILED(decoder->GetFrame(0, &frame)))
        return {};

    UINT width = 0;
    UINT height = 0;
    if (FAILED(frame->GetSize(&width, &height)) || width == 0 || height == 0 ||
        quint64(width) * height > maxPixels)
        return {};

    ComPtr<IWICFormatConverter> converter;
    if (FAILED(factory->CreateFormatConverter(&converter)) ||
        FAILED(converter->Initialize(frame.Get(), GUID_WICPixelFormat32bppBGRA,
                                     WICBitmapDitherTypeNone, nullptr, 0.0,
                                     WICBitmapPaletteTypeCustom)))
        return {};

    QImage image(static_cast<int>(width), static_cast<int>(height), QImage::Format_ARGB32);
    if (image.isNull() ||
        FAILED(converter->CopyPixels(nullptr, static_cast<UINT>(image.bytesPerLine()),
                                     static_cast<UINT>(image.sizeInBytes()), image.bits())))
        return {};

    return orientWindowsJpeg(image, frame.Get());
}
#endif

struct EdgeSamples {
    std::array<std::vector<cv::Vec3f>, 4> sides;
    cv::Vec3f background{};
    float sigma = 0;
};

float distance(cv::Vec3f a, cv::Vec3f b) {
    const cv::Vec3f delta = a - b;
    return std::sqrt(delta.dot(delta));
}

EdgeSamples sampleEdges(const cv::Mat& lab) {
    EdgeSamples result;
    const int thickness = std::clamp(std::min(lab.cols, lab.rows) / 40, 2, 6);
    std::map<std::array<int, 3>, int> bins;
    const auto append = [&](int edge, int x, int y) {
        const auto value = lab.at<cv::Vec3f>(y, x);
        result.sides[edge].push_back(value);
        ++bins[{qRound(value[0] / 12), qRound(value[1] / 12), qRound(value[2] / 12)}];
    };
    for (int offset = 0; offset < thickness; ++offset) {
        for (int x = 0; x < lab.cols; ++x) {
            append(0, x, offset);
            append(1, x, lab.rows - 1 - offset);
        }
        for (int y = 0; y < lab.rows; ++y) {
            append(2, offset, y);
            append(3, lab.cols - 1 - offset, y);
        }
    }
    const auto dominant = std::max_element(
        bins.begin(), bins.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    const auto& bin = dominant->first;
    const cv::Vec3f seed(bin[0] * 12.0F, bin[1] * 12.0F, bin[2] * 12.0F);
    std::array<std::vector<float>, 3> channels;
    for (const auto& side : result.sides) {
        for (const auto& value : side) {
            if (distance(value, seed) <= 19.0F) {
                for (int channel = 0; channel < 3; ++channel)
                    channels[channel].push_back(value[channel]);
            }
        }
    }
    for (int channel = 0; channel < 3; ++channel) {
        auto& values = channels[channel];
        auto median = values.begin() + values.size() / 2;
        std::nth_element(values.begin(), median, values.end());
        result.background[channel] = *median;
    }
    double squared = 0;
    qsizetype population = 0;
    for (const auto& side : result.sides) {
        for (const auto& value : side) {
            const float delta = distance(value, result.background);
            if (delta <= 19.0F) {
                squared += delta * delta;
                ++population;
            }
        }
    }
    result.sigma = population == 0 ? 99.0F : float(std::sqrt(squared / population));
    return result;
}

bool reliable(const EdgeSamples& samples) {
    if (samples.sigma > 12)
        return false;
    const float tolerance = std::max(14.0F, 3.0F * samples.sigma);
    qsizetype total = 0;
    qsizetype matches = 0;
    int sides = 0;
    for (const auto& side : samples.sides) {
        const auto count = std::count_if(side.begin(), side.end(), [&](cv::Vec3f value) {
            return distance(value, samples.background) <= tolerance;
        });
        matches += count;
        total += side.size();
        sides += double(count) >= double(side.size()) * 0.72;
    }
    return sides >= 3 && double(matches) >= double(total) * 0.72;
}

cv::Mat backgroundMask(const cv::Mat& distances, float outside, float inside) {
    cv::Mat mask;
    cv::compare(distances, outside, mask, cv::CMP_LE);
    // Flood from one surrounding border so all outer components are found in
    // one pass. Pixels inside glyphs are admitted by the tighter threshold.
    cv::Mat frame;
    cv::copyMakeBorder(mask, frame, 1, 1, 1, 1, cv::BORDER_CONSTANT, cv::Scalar(255));
    cv::floodFill(frame, {0, 0}, cv::Scalar(127), nullptr, cv::Scalar(), cv::Scalar(), 8);
    cv::Mat external;
    cv::compare(frame(cv::Rect(1, 1, mask.cols, mask.rows)), 127, external, cv::CMP_EQ);
    cv::compare(distances, inside, mask, cv::CMP_LE);
    cv::bitwise_or(external, mask, mask);
    return mask;
}

QImage cutoutImage(const QImage& original, const cv::Mat& lab) {
    const auto edges = sampleEdges(lab);
    if (!reliable(edges))
        return {};
    const float outside = std::max(14.0F, edges.sigma * 2.8F);
    const float inside = std::max(11.0F, edges.sigma * 2.4F);
    cv::Mat distances(lab.rows, lab.cols, CV_32F);
    for (int y = 0; y < lab.rows; ++y) {
        const auto* source = lab.ptr<cv::Vec3f>(y);
        auto* row = distances.ptr<float>(y);
        for (int x = 0; x < lab.cols; ++x)
            row[x] = distance(source[x], edges.background);
    }
    const auto mask = backgroundMask(distances, outside, inside);
    const double foreground = 1.0 - double(cv::countNonZero(mask)) / double(mask.total());
    if (foreground < 0.003 || foreground > 0.98)
        return {};
    cv::Mat inverted;
    cv::bitwise_not(mask, inverted);
    cv::Mat band;
    cv::distanceTransform(inverted, band, cv::DIST_L2, 3);

    cv::Mat labBackground(1, 1, CV_32FC3);
    labBackground.at<cv::Vec3f>(0, 0) = edges.background;
    cv::Mat rgbBackground;
    cv::cvtColor(labBackground, rgbBackground, cv::COLOR_Lab2RGB);
    const auto background = rgbBackground.at<cv::Vec3f>(0, 0) * 255.0F;
    QImage output = original.copy();
    if (output.isNull())
        return {};
    for (int y = 0; y < output.height(); ++y) {
        auto* pixel = output.scanLine(y);
        const auto* matched = mask.ptr<uchar>(y);
        const auto* edge = band.ptr<float>(y);
        const auto* delta = distances.ptr<float>(y);
        for (int x = 0; x < output.width(); ++x, pixel += 4) {
            if (matched[x] != 0) {
                pixel[3] = 0;
                continue;
            }
            if (edge[x] > 2.8F)
                continue;
            const float t =
                std::clamp((delta[x] - inside) / (outside + 22.0F - inside), 0.0F, 1.0F);
            const float alpha = t * t * (3 - 2 * t);
            pixel[3] = uchar(qRound(alpha * 255));
            if (pixel[3] == 0 || pixel[3] == 255)
                continue;
            for (int c = 0; c < 3; ++c) {
                const float straight = (pixel[c] - (1 - alpha) * background[c]) / alpha;
                pixel[c] = uchar(qRound(std::clamp(straight, 0.0F, 255.0F)));
            }
        }
    }
    return output.convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

} // namespace

StampImageResult removeStampBackground(const QImage& image) {
    if (!allowedSize(image.size()))
        return {};
    const QImage rgba = image.convertToFormat(QImage::Format_RGBA8888);
    if (rgba.isNull())
        return {};
    for (int y = 0; y < rgba.height(); ++y) {
        const uchar* row = rgba.constScanLine(y);
        for (int x = 0; x < rgba.width(); ++x) {
            if (row[x * 4 + 3] < 255)
                return {rgba, {}, StampImageStatus::ExistingTransparency};
        }
    }
    if (rgba.width() < 8 || rgba.height() < 8)
        return {rgba, {}, StampImageStatus::UnreliableBackground};
    try {
        cv::Mat source(rgba.height(), rgba.width(), CV_8UC4, const_cast<uchar*>(rgba.constBits()),
                       rgba.bytesPerLine());
        cv::Mat rgb;
        cv::cvtColor(source, rgb, cv::COLOR_RGBA2RGB);
        rgb.convertTo(rgb, CV_32FC3, 1.0 / 255.0);
        cv::Mat lab;
        cv::cvtColor(rgb, lab, cv::COLOR_RGB2Lab);
        const QImage cutout = cutoutImage(rgba, lab);
        if (!cutout.isNull())
            return {rgba, cutout, StampImageStatus::RemovedBackground};
    } catch (const cv::Exception&) {
        return {rgba, {}, StampImageStatus::UnreliableBackground};
    }
    return {rgba, {}, StampImageStatus::UnreliableBackground};
}

StampImageResult importStampImage(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() <= 0 || file.size() > maxFileBytes)
        return {};
    QByteArray bytes = file.read(maxFileBytes + 1);
    if (bytes.isEmpty() || bytes.size() > maxFileBytes || file.error() != QFileDevice::NoError)
        return {};
    const QString suffix = QFileInfo(path).suffix().toLower();
    using snow::image::Format;
    Format format = Format::unknown;
    if (suffix == QStringLiteral("png") && bytes.startsWith("\x89PNG\r\n\x1a\n")) {
        format = Format::png;
    } else if ((suffix == QStringLiteral("jpg") || suffix == QStringLiteral("jpeg")) &&
               bytes.startsWith("\xff\xd8\xff")) {
        format = Format::jpeg;
    } else if (suffix == QStringLiteral("webp") && bytes.startsWith("RIFF") &&
               bytes.mid(8, 4) == "WEBP") {
        format = Format::webp;
    }
#ifdef Q_OS_WIN
    // Use the system codec before inspecting JPEG with the statically linked codec libraries.
    if (format == Format::jpeg)
        return removeStampBackground(decodeWindowsJpeg(bytes));
#endif
    if (format == Format::unknown || !allowedSize(image_codec::inspectCanvasSize(bytes, format)))
        return {};

    QBuffer buffer(&bytes);
    if (!buffer.open(QIODevice::ReadOnly))
        return {};
    QImageReader reader(&buffer);
    reader.setDecideFormatFromContent(true);
    reader.setAutoTransform(true);
    QImage image;
    if (reader.canRead() && allowedSize(reader.size()))
        image = image_codec::readManagedImage(reader);
    // Static Qt builds can omit image plugins even when Snow Image has the codec.
    if (image.isNull())
        image = image_codec::decodeStaticBytes(bytes, format);
    return removeStampBackground(image);
}

} // namespace snow_shot::image
