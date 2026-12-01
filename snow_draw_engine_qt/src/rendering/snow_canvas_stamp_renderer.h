#pragma once

#include "snow_draw_engine.h"
#include "snow_draw_engine_qt/snow_canvas_stamp_types.h"

#include <QSizeF>

class QPainter;
class QPointF;
class QRectF;

namespace snow_canvas_stamp {

struct AbiAppearance {
    QByteArray content;
    QByteArray font;
    SnowStampAppearance value{};
    explicit AbiAppearance(const SnowCanvasStampStyle& style);
};

SnowCanvasStampStyle fromAbi(const SnowStampWatermark& raw);
SnowCanvasStampStyle fromSceneItem(const SnowSceneDisplayItem& raw);
QSizeF measure(const SnowCanvasStampStyle& style);
void renderUnit(QPainter& painter, const SnowCanvasStampStyle& style, const QPointF& center,
                const QSizeF& size);
void renderWatermark(QPainter& painter, const SnowCanvasStampStyle& style, const QRectF& anchor,
                     qreal zoom);

} // namespace snow_canvas_stamp
