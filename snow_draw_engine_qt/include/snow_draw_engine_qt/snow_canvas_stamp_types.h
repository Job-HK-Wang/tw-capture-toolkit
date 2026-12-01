#pragma once

#include <QByteArray>
#include <QColor>
#include <QImage>
#include <QString>

#include <optional>

struct SnowCanvasStampStyle {
    QString text;
    QString fontFamily;
    QColor color{185, 25, 35};
    QByteArray imageKey;
    qreal imageAspectRatio = 1.0;
    std::optional<QColor> border;
    qreal size = 160.0;
    qreal opacity = 1.0;
    qreal angle = 0.0;
    qreal gap = 56.0;
    bool tiled = false;

    bool isValid() const;
    bool operator==(const SnowCanvasStampStyle& other) const;
};

// Assets are keyed by SHA-256 of the registered PNG. Persistence uses copies
// of the same bytes, independent of the original file or preset.
QByteArray snowCanvasRegisterStampImage(const QImage& image);
bool snowCanvasRestoreStampImage(const QByteArray& key, const QByteArray& png);
QByteArray snowCanvasStampImagePayload(const QByteArray& key);
QImage snowCanvasStampImage(const QByteArray& key);
