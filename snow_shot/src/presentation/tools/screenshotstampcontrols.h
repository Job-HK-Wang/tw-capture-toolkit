#pragma once

#include "snow_draw_engine_qt/snow_canvas_stamp_types.h"

#include <QWidget>

#include <functional>

QWidget* makeScreenshotStampControls(
    QWidget* parent, QWidget* dialogParent,
    std::function<void(const SnowCanvasStampStyle&)> styleChanged,
    std::function<void()> sizeChanged,
    std::function<void(bool)> watermarkRequested,
    std::function<std::optional<SnowCanvasStampStyle>()> committedWatermark);

void refreshScreenshotStampWatermarkActions(QWidget* controls);
