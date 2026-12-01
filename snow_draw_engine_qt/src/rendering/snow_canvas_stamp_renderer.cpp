#include "snow_canvas_stamp_renderer.h"

#include <QBuffer>
#include <QCache>
#include <QCryptographicHash>
#include <QFont>
#include <QFontMetricsF>
#include <QHash>
#include <QImageReader>
#include <QMutex>
#include <QPainter>
#include <QPainterPath>
#include <QPicture>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {

constexpr qsizetype maxAssetBytes = 16 * 1024 * 1024;
constexpr qsizetype maxSessionBytes = 128 * 1024 * 1024;
constexpr qint64 maxPixels = 16 * 1024 * 1024;

struct Assets {
    QMutex lock;
    QHash<QByteArray, QByteArray> encoded;
    QCache<QByteArray, QImage> decoded{32 * 1024};
    qsizetype bytes = 0;
};

Assets& assets() {
    static Assets registry;
    return registry;
}

QByteArray keyFor(const QByteArray& data) {
    return QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex();
}

QImage decodePng(QByteArray png) {
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::ReadOnly))
        return {};
    QImageReader reader(&buffer, "png");
    const QSize size = reader.size();
    if (size.isEmpty() || qint64(size.width()) * size.height() > maxPixels)
        return {};
    return reader.read().convertToFormat(QImage::Format_ARGB32_Premultiplied);
}

bool addAsset(const QByteArray& key, const QByteArray& png, const QImage& image) {
    auto& cache = assets();
    const QMutexLocker lock(&cache.lock);
    if (cache.encoded.contains(key))
        return true;
    if (png.size() > maxAssetBytes || cache.bytes + png.size() > maxSessionBytes)
        return false;
    cache.bytes += png.size();
    cache.encoded.insert(key, png);
    cache.decoded.insert(key, new QImage(image), (image.sizeInBytes() + 1023) / 1024);
    return true;
}

SnowColorRgba8 abiColor(const QColor& color) {
    return {static_cast<std::uint8_t>(color.red()), static_cast<std::uint8_t>(color.green()),
            static_cast<std::uint8_t>(color.blue()), static_cast<std::uint8_t>(color.alpha())};
}

QColor qtColor(SnowColorRgba8 color) {
    return {color.r, color.g, color.b, color.a};
}

QPainterPath textOutline(const SnowCanvasStampStyle& style) {
    QFont font(style.fontFamily);
    font.setPixelSize(128);
    const QFontMetricsF metrics(font);
    QPainterPath path;
    const QStringList lines = style.text.split(u'\n');
    qreal y = metrics.ascent();
    for (const QString& line : lines) {
        path.addText(QPointF(-metrics.horizontalAdvance(line) / 2, y), font, line);
        y += metrics.lineSpacing();
    }
    return path;
}

void paintContent(QPainter& painter, const SnowCanvasStampStyle& style, const QRectF& area) {
    if (!style.imageKey.isEmpty()) {
        const QImage image = snowCanvasStampImage(style.imageKey);
        if (!image.isNull()) {
            QSizeF size(image.size());
            size.scale(area.size(), Qt::KeepAspectRatio);
            const QRectF target(area.center() - QPointF(size.width(), size.height()) / 2, size);
            painter.drawImage(target, image);
        } else {
            painter.setPen(QPen(style.color, 1, Qt::DashLine));
            painter.setBrush(Qt::NoBrush);
            painter.drawRect(area);
            painter.drawLine(area.topLeft(), area.bottomRight());
            painter.drawLine(area.topRight(), area.bottomLeft());
        }
        return;
    }
    const QPainterPath outline = textOutline(style);
    const QRectF bounds = outline.boundingRect();
    if (bounds.isEmpty())
        return;
    const qreal scale = std::min(area.width() / bounds.width(), area.height() / bounds.height());
    QTransform transform;
    transform.translate(area.center().x(), area.center().y());
    transform.scale(scale, scale);
    transform.translate(-bounds.center().x(), -bounds.center().y());
    painter.fillPath(transform.map(outline), style.color);
}

} // namespace

bool SnowCanvasStampStyle::operator==(const SnowCanvasStampStyle& other) const {
    return text == other.text && fontFamily == other.fontFamily && color == other.color &&
           imageKey == other.imageKey && imageAspectRatio == other.imageAspectRatio &&
           border == other.border && size == other.size && opacity == other.opacity &&
           angle == other.angle && gap == other.gap && tiled == other.tiled;
}

bool SnowCanvasStampStyle::isValid() const {
    if (!(size >= 16 && size <= 600) || !(opacity >= 0.0 && opacity <= 1.0) ||
        !(angle >= -180 && angle <= 180) || !(gap >= 10 && gap <= 400))
        return false;
    if (!imageKey.isEmpty())
        return imageKey.size() == 64 && std::isfinite(imageAspectRatio) && imageAspectRatio > 0;
    return !text.trimmed().isEmpty() && text.toUtf8().size() <= 1024 &&
           fontFamily.toUtf8().size() <= 512;
}

QByteArray snowCanvasRegisterStampImage(const QImage& image) {
    if (image.isNull() || qint64(image.width()) * image.height() > maxPixels)
        return {};
    QImage pixels = image.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    pixels.setDevicePixelRatio(1.0);
    QByteArray png;
    QBuffer buffer(&png);
    if (!buffer.open(QIODevice::WriteOnly) || !pixels.save(&buffer, "PNG") ||
        png.size() > maxAssetBytes)
        return {};
    const QByteArray key = keyFor(png);
    return addAsset(key, png, pixels) ? key : QByteArray{};
}

bool snowCanvasRestoreStampImage(const QByteArray& key, const QByteArray& png) {
    if (key.size() != 64 || png.isEmpty() || png.size() > maxAssetBytes || key != keyFor(png))
        return false;
    if (!snowCanvasStampImagePayload(key).isEmpty())
        return true;
    const QImage image = decodePng(png);
    return !image.isNull() && addAsset(key, png, image);
}

QByteArray snowCanvasStampImagePayload(const QByteArray& key) {
    auto& cache = assets();
    const QMutexLocker lock(&cache.lock);
    return cache.encoded.value(key);
}

QImage snowCanvasStampImage(const QByteArray& key) {
    auto& cache = assets();
    const QMutexLocker lock(&cache.lock);
    if (const QImage* image = cache.decoded.object(key))
        return *image;
    const QByteArray png = cache.encoded.value(key);
    if (png.isEmpty())
        return {};
    const QImage image = decodePng(png);
    if (!image.isNull())
        cache.decoded.insert(key, new QImage(image), (image.sizeInBytes() + 1023) / 1024);
    return image;
}

namespace snow_canvas_stamp {

AbiAppearance::AbiAppearance(const SnowCanvasStampStyle& style)
    : content(style.imageKey.isEmpty() ? style.text.toUtf8() : style.imageKey),
      font(style.fontFamily.toUtf8()) {
    value = {content.constData(),
             font.constData(),
             static_cast<std::uint32_t>(content.size()),
             static_cast<std::uint32_t>(font.size()),
             abiColor(style.color),
             abiColor(style.border.value_or(Qt::transparent)),
             static_cast<std::uint8_t>(!style.imageKey.isEmpty()),
             static_cast<std::uint8_t>(style.border.has_value()),
             style.imageAspectRatio};
}

SnowCanvasStampStyle fromAbi(const SnowStampWatermark& raw) {
    SnowCanvasStampStyle style;
    const auto& spec = raw.appearance;
    if (spec.is_image != 0) {
        style.imageKey = QByteArray(spec.content, spec.content_len);
        style.imageAspectRatio = spec.image_aspect_ratio;
    } else {
        style.text = QString::fromUtf8(spec.content, spec.content_len);
        style.fontFamily = QString::fromUtf8(spec.font, spec.font_len);
        style.color = qtColor(spec.color);
    }
    if (spec.has_border != 0)
        style.border = qtColor(spec.border);
    style.size = raw.size;
    style.opacity = raw.opacity;
    style.angle = raw.angle;
    style.gap = raw.gap;
    style.tiled = true;
    return style;
}

SnowCanvasStampStyle fromSceneItem(const SnowSceneDisplayItem& raw) {
    SnowCanvasStampStyle style;
    if (raw.brush_mode != 0) {
        style.imageKey = QByteArray(raw.text_utf8, raw.text_utf8_len);
    } else {
        style.text = QString::fromUtf8(raw.text_utf8, raw.text_utf8_len);
        style.fontFamily = QString::fromUtf8(raw.font_family_utf8, raw.font_family_utf8_len);
        style.color = qtColor(raw.text_color);
    }
    if (raw.stroke_width > 0)
        style.border = qtColor(raw.stroke);
    style.opacity = raw.opacity;
    style.angle = raw.rotation * 180.0 / std::acos(-1.0);
    return style;
}

QSizeF measure(const SnowCanvasStampStyle& style) {
    qreal ratio = style.imageAspectRatio;
    if (style.imageKey.isEmpty()) {
        const QRectF bounds = textOutline(style).boundingRect();
        if (bounds.isEmpty())
            return {};
        ratio = bounds.width() / bounds.height();
    }
    if (!std::isfinite(ratio) || ratio <= 0)
        return {};
    const QSizeF content = ratio >= 1 ? QSizeF(style.size, style.size / ratio)
                                      : QSizeF(style.size * ratio, style.size);
    const qreal margin = style.border ? qMin(content.width(), content.height()) * 0.10 : 0;
    return content + QSizeF(2 * margin, 2 * margin);
}

void renderUnit(QPainter& painter, const SnowCanvasStampStyle& style, const QPointF& center,
                const QSizeF& size) {
    if (size.isEmpty() || style.opacity <= 0)
        return;
    painter.save();
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);
    painter.setOpacity(painter.opacity() * style.opacity);
    painter.translate(center);
    painter.rotate(style.angle);
    const QRectF area(-size.width() / 2, -size.height() / 2, size.width(), size.height());
    if (style.border) {
        const qreal edge = qMin(size.width(), size.height());
        const qreal stroke = edge * 0.035;
        const qreal margin = edge / 12.0;
        paintContent(painter, style, area.adjusted(margin, margin, -margin, -margin));
        painter.setPen(QPen(*style.border, stroke));
        painter.setBrush(Qt::NoBrush);
        painter.drawRoundedRect(area.adjusted(stroke / 2, stroke / 2, -stroke / 2, -stroke / 2),
                                edge * 0.09, edge * 0.09);
    } else {
        paintContent(painter, style, area);
    }
    painter.restore();
}

void renderWatermark(QPainter& painter, const SnowCanvasStampStyle& style, const QRectF& anchor,
                     qreal zoom) {
    if (anchor.isEmpty() || !style.isValid() || style.opacity <= 0 || !std::isfinite(zoom) ||
        zoom <= 0)
        return;
    const QSizeF unit = measure(style) * zoom;
    if (unit.isEmpty())
        return;
    const qreal stepX = unit.width() + zoom * style.gap;
    const qreal stepY = unit.height() + zoom * style.gap;
    const QRectF visible =
        painter.hasClipping() ? anchor.intersected(painter.clipBoundingRect()) : anchor;
    if (visible.isEmpty())
        return;
    const QPointF center = anchor.center();
    const QTransform unrotate = QTransform().rotate(-style.angle);
    const QRectF limits = unrotate.mapRect(visible.translated(-center))
                              .adjusted(-unit.width(), -unit.height(), unit.width(), unit.height());
    const qint64 firstRow = qint64(std::floor(limits.top() / stepY));
    const qint64 lastRow = qint64(std::ceil(limits.bottom() / stepY));
    const qint64 firstColumn = qint64(std::floor(limits.left() / stepX)) - 1;
    const qint64 lastColumn = qint64(std::ceil(limits.right() / stepX));
    painter.save();
    painter.setClipRect(anchor, Qt::IntersectClip);
    painter.translate(center);
    painter.rotate(style.angle);
    auto tile = style;
    tile.angle = 0;
    tile.opacity = 1;
    QPicture glyph;
    {
        QPainter recorder(&glyph);
        renderUnit(recorder, tile, QPointF{}, unit);
    }
    painter.setOpacity(painter.opacity() * style.opacity);
    for (qint64 row = firstRow; row <= lastRow; ++row) {
        const qreal offset = (row % 2) != 0 ? stepX / 2 : 0;
        for (qint64 column = firstColumn; column <= lastColumn; ++column)
            painter.drawPicture(QPointF(column * stepX + offset, row * stepY), glyph);
    }
    painter.restore();
}

} // namespace snow_canvas_stamp
