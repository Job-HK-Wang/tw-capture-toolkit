#include "snow_shot/image/stampimageprocessor.h"
#include "snow_shot/storage/stamptemplaterepository.h"
#include "snow_draw_engine_qt/snow_canvas_runtime.h"
#include "snow_draw_engine_qt/snow_canvas_widget.h"

#include <QApplication>
#include <QFile>
#include <QMouseEvent>
#include <QPainter>
#include <QTemporaryDir>

#include <cstdio>
#include <cstdlib>

using namespace snow_shot::image;
using namespace snow_shot::storage;

namespace {

void require(bool ok, const char* failure) {
    if (!ok) {
        std::fprintf(stderr, "%s\n", failure);
        std::exit(1);
    }
}

QImage stampFixture(QColor background) {
    QImage image(120, 100, QImage::Format_RGBA8888);
    image.fill(background);
    QPainter painter(&image);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(QColor(192, 25, 34), 7));
    painter.setBrush(Qt::NoBrush);
    painter.drawEllipse(QRectF(24.5, 14.5, 71, 71));
    painter.end();
    return image;
}

void processorTests() {
    QImage transparent = stampFixture(Qt::transparent);
    const auto kept = removeStampBackground(transparent);
    require(kept.status == StampImageStatus::ExistingTransparency && kept.original == transparent,
            "Existing alpha and color must be preserved.");
    for (const QColor background : {QColor(Qt::white), QColor(220, 201, 165)}) {
        const auto result = removeStampBackground(stampFixture(background));
        require(result.status == StampImageStatus::RemovedBackground,
                "Solid background should be removed.");
        require(result.cutout.pixelColor(0, 0).alpha() == 0 &&
                    result.cutout.pixelColor(60, 50).alpha() == 0,
                "Outside background and enclosed letter holes should be transparent.");
        require(result.cutout.pixelColor(60, 15).alpha() == 255, "Stamp ink should be retained.");
        bool softEdge = false;
        for (int y = 0; y < result.cutout.height(); ++y) {
            for (int x = 0; x < result.cutout.width(); ++x) {
                const auto color = result.cutout.pixelColor(x, y);
                if (color.alpha() >= 32 && color.alpha() < 230 && color.red() > color.green() + 45)
                    softEdge = true;
            }
        }
        require(softEdge, "Antialiased ink should retain clean translucent edge pixels.");
    }
    QImage complex(120, 100, QImage::Format_RGBA8888);
    for (int y = 0; y < complex.height(); ++y)
        for (int x = 0; x < complex.width(); ++x)
            complex.setPixelColor(
                x, y, QColor((x * 113 + y * 5) % 255, (x + y * 69) % 255, (x * 7 + y * 139) % 255));
    const auto retained = removeStampBackground(complex);
    require(retained.status == StampImageStatus::UnreliableBackground &&
                retained.original == complex,
            "The original must be retained on a complex background.");
    QTemporaryDir temp;
    require(temp.isValid(), "Fixture directory should be available.");
    const auto path = temp.filePath(QStringLiteral("bad.png"));
    QFile broken(path);
    require(broken.open(QIODevice::WriteOnly) && broken.write("not a PNG") > 0,
            "Malformed fixture should be writable.");
    broken.close();
    require(importStampImage(path).status == StampImageStatus::InvalidImage,
            "A malformed PNG must be rejected.");
    require(transparent.save(temp.filePath(QStringLiteral("valid.png"))) &&
                importStampImage(temp.filePath(QStringLiteral("valid.png"))).status ==
                    StampImageStatus::ExistingTransparency,
            "A transparent PNG should decode from a real file.");

    // Two-pixel-wide synthetic codec fixtures keep this test independent of the Qt writers.
    const QByteArray jpeg = QByteArray::fromBase64(
        "/9j/4AAQSkZJRgABAQAAAQABAAD/2wBDAAUDBAQEAwUEBAQFBQUGBwwIBwcHBw8LCwkMEQ8SEhEP"
        "ERETFhwXExQaFRERGCEYGh0dHx8fExciJCIeJBweHx7/wAALCAACAAIBAREA/8QAFAABAAAAAAAA"
        "AAAAAAAAAAAACP/EABQQAQAAAAAAAAAAAAAAAAAAAAD/2gAIAQEAAD8AWb//2Q==");
    const QByteArray webp =
        QByteArray::fromBase64("UklGRh4AAABXRUJQVlA4TBEAAAAvAUAAEAdQivrXoKqBiOh/AAA=");
    const auto importFixture = [&temp](const QString& name, const QByteArray& encoded) {
        QFile fixture(temp.filePath(name));
        require(fixture.open(QIODevice::WriteOnly) && fixture.write(encoded) == encoded.size(),
                "Codec fixture should be writable.");
        fixture.close();
        return importStampImage(fixture.fileName());
    };
    for (const auto& suffix : {QStringLiteral("valid.jpg"), QStringLiteral("valid.jpeg")}) {
        const auto result = importFixture(suffix, jpeg);
        require(result.original.size() == QSize(2, 2) &&
                    result.status == StampImageStatus::UnreliableBackground,
                "JPEG should decode from a real file even without a Qt JPEG plugin.");
    }
#ifdef Q_OS_WIN
    QByteArray rotatedJpeg = jpeg;
    const qsizetype frame = rotatedJpeg.indexOf(QByteArray::fromHex("ffc0000b08"));
    require(frame >= 0, "The synthetic JPEG should contain a baseline frame header.");
    rotatedJpeg[frame + 6] = char(3); // Height of three pixels still fits in the same JPEG block.
    rotatedJpeg.insert(
        2, QByteArray::fromHex("ffe1002245786966000049492a0008000000010012010300"
                               "010000000600000000000000")); // EXIF orientation 6 (90 degrees).
    require(importFixture(QStringLiteral("rotated.jpg"), rotatedJpeg).original.size() ==
                QSize(3, 2),
            "JPEG import should apply EXIF orientation.");
#endif
    require(importFixture(QStringLiteral("broken.jpg"), jpeg.first(12)).status ==
                StampImageStatus::InvalidImage,
            "A JPEG missing its frame should be rejected.");
    const auto webpResult = importFixture(QStringLiteral("valid.webp"), webp);
    require(webpResult.original.size() == QSize(2, 2) &&
                webpResult.status == StampImageStatus::ExistingTransparency &&
                webpResult.original.pixelColor(0, 0).alpha() == 170,
            "WebP should decode from a real file and preserve alpha.");
    require(importFixture(QStringLiteral("wrong.png"), jpeg).status ==
                StampImageStatus::InvalidImage,
            "A mismatched image extension must be rejected.");
}

void repositoryTests() {
    QTemporaryDir temp;
    require(temp.isValid(), "Fixture directory should be available.");
    const auto processed = removeStampBackground(stampFixture(Qt::white));
    StampTemplate stamp;
    stamp.name = QStringLiteral("Ring");
    stamp.original = snowCanvasRegisterStampImage(processed.original);
    stamp.cutout = snowCanvasRegisterStampImage(processed.cutout);
    stamp.useCutout = true;
    stamp.style.imageKey = stamp.cutout;
    require(!stamp.original.isEmpty() && !stamp.cutout.isEmpty() &&
                StampTemplateRepository(temp.path()).save(stamp),
            "Image preset should save atomically.");
    StampTemplateRepository reopened(temp.path());
    const auto list = reopened.list();
    require(list.size() == 1 && list.front().id == stamp.id && reopened.loadImages(list.front()),
            "Preset should open from its independent image copies.");
    stamp.name = QStringLiteral("Renamed");
    require(reopened.save(stamp) && reopened.list().front().name == stamp.name,
            "Renaming should update the existing preset.");
    require(reopened.remove(stamp.id) && reopened.list().isEmpty() &&
                !snowCanvasStampImage(stamp.cutout).isNull(),
            "Deleting the preset must not invalidate a registered canvas image.");
    QFile index(temp.filePath(QStringLiteral("templates.json")));
    require(index.open(QIODevice::WriteOnly | QIODevice::Truncate) && index.write("{ broken") > 0,
            "A damaged index fixture should be writable.");
    index.close();
    require(!reopened.save(stamp) && index.open(QIODevice::ReadOnly) &&
                index.readAll() == "{ broken",
            "Saving must preserve an unreadable index for recovery.");
}

void click(SnowCanvasWidget& canvas, QPointF point) {
    QMouseEvent down(QEvent::MouseButtonPress, point, point, canvas.mapToGlobal(point.toPoint()),
                     Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &down);
    QMouseEvent up(QEvent::MouseButtonRelease, point, point, canvas.mapToGlobal(point.toPoint()),
                   Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(&canvas, &up);
    QApplication::processEvents();
}

void canvasTests() {
    SnowCanvasRuntime runtime;
    SnowCanvasWidget canvas(runtime);
    canvas.resize(320, 240);
    canvas.show();
    canvas.setInteractionEnabled(true);
    QApplication::processEvents();

    SnowCanvasStampStyle style;
    style.text = QStringLiteral("CHECKED");
    style.size = 74;
    style.border = QColor(Qt::blue);
    canvas.setStampToolStyle(style);
    require(canvas.setCanvasTool(SnowCanvasTool::Stamp), "Stamp tool should be selectable.");
    click(canvas, {80, 80});
    click(canvas, {210, 150});
    require(runtime.hasDocumentContent() && canvas.undo() && runtime.hasDocumentContent() &&
                canvas.undo() && !runtime.hasDocumentContent(),
            "Every single stamp should be a separate undo step.");

    style.imageKey = snowCanvasRegisterStampImage(stampFixture(Qt::transparent));
    style.imageAspectRatio = 1.2;
    style.text.clear();
    style.tiled = true;
    style.angle = 22;
    style.opacity = 0.5;
    canvas.setStampToolStyle(style);
    require(!runtime.hasDocumentContent() && canvas.applyStampWatermark() &&
                runtime.hasDocumentContent(),
            "A committed tiled layer is document content.");
    const auto layer = canvas.stampWatermark();
    require(layer && layer->imageKey == style.imageKey && layer->angle == 22,
            "Committed tile configuration should survive the display patch.");
    SnowCanvasWatermarkConfig text;
    text.text = QStringLiteral("TEXT WATERMARK");
    text.color = Qt::black;
    require(canvas.setCanvasWatermarkConfig(text) && canvas.stampWatermark().has_value(),
            "Both watermark layers should coexist.");
    const auto packed = runtime.serializePinnedStampSession();
    require(packed.startsWith("SNSTP1") && packed.contains(style.imageKey),
            "Pinned sessions must contain their stamp image attachment.");
    SnowCanvasRuntime reopened;
    require(reopened.restoreDocumentSession(packed) && reopened.hasDocumentContent(),
            "Pinned stamps and document content should restore.");
    const auto image = runtime.renderToImage(QRectF(0, 0, 320, 240), QSize(320, 240), {});
    require(!image.isNull() && image.size() == QSize(320, 240), "Watermark export should render.");
    require(canvas.applyStampWatermark(true) && !canvas.stampWatermark() &&
                canvas.canvasWatermarkConfig().text == text.text && canvas.undo() &&
                canvas.stampWatermark().has_value(),
            "Removing and undoing the stamp layer should preserve the text watermark.");
}

} // namespace

int main(int argc, char** argv) {
    QApplication app(argc, argv);
    if (app.arguments().contains(QStringLiteral("--processor")))
        processorTests();
    else if (app.arguments().contains(QStringLiteral("--repository")))
        repositoryTests();
    else
        canvasTests();
    return 0;
}
