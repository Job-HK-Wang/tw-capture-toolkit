#pragma once

#include <QImage>
#include <QString>

namespace snow_shot::image {

enum class StampImageStatus {
    InvalidImage,
    ExistingTransparency,
    RemovedBackground,
    UnreliableBackground,
};

struct StampImageResult {
    QImage original;
    QImage cutout;
    StampImageStatus status = StampImageStatus::InvalidImage;
};

StampImageResult importStampImage(const QString& path);
StampImageResult removeStampBackground(const QImage& image);

} // namespace snow_shot::image
