#pragma once

#include "snow_draw_engine_qt/snow_canvas_stamp_types.h"

#include <QJsonObject>
#include <QList>

namespace snow_shot::storage {

struct StampTemplate {
    QString id;
    QString name;
    SnowCanvasStampStyle style;
    QByteArray original;
    QByteArray cutout;
    bool useCutout = false;
};

class StampTemplateRepository {
  public:
    explicit StampTemplateRepository(QString root = {});
    QList<StampTemplate> list() const;
    bool save(StampTemplate& stamp) const;
    bool remove(const QString& id) const;
    bool loadImages(const StampTemplate& stamp) const;

  private:
    bool writeIndex(const QList<StampTemplate>& stamps) const;
    QString m_root;
};

// Shared encoding for the preset library and tool-style defaults.
QJsonObject encodeStampStyle(const SnowCanvasStampStyle& style);
SnowCanvasStampStyle decodeStampStyle(const QJsonObject& value);

} // namespace snow_shot::storage
