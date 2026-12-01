#include "snow_shot/storage/stamptemplaterepository.h"

#include "snow_shot/storage/applicationstorage.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QUuid>

#include <algorithm>
#include <cmath>
#include <utility>

namespace snow_shot::storage {
namespace {

constexpr qint64 maxAssetBytes = 16 * 1024 * 1024;
constexpr qint64 maxIndexBytes = 2 * 1024 * 1024;

bool validKey(const QByteArray& key) {
    static const QRegularExpression pattern(QStringLiteral("^[0-9a-f]{64}$"));
    return key.size() == 64 && pattern.match(QString::fromLatin1(key)).hasMatch();
}

QString assetPath(const QString& root, const QByteArray& key) {
    return QDir(root).filePath(QStringLiteral("images/") + QString::fromLatin1(key) +
                               QStringLiteral(".png"));
}

bool writeAtomic(const QString& path, const QByteArray& data) {
    QSaveFile output(path);
    return output.open(QIODevice::WriteOnly) && output.write(data) == data.size() &&
           output.commit();
}

std::optional<QJsonArray> readStampIndex(const QString& root) {
    if (root.isEmpty())
        return std::nullopt;
    QFile index(QDir(root).filePath(QStringLiteral("templates.json")));
    if (!index.exists())
        return QJsonArray{};
    if (!index.open(QIODevice::ReadOnly) || index.size() > maxIndexBytes)
        return std::nullopt;
    const auto document = QJsonDocument::fromJson(index.read(maxIndexBytes + 1));
    const auto object = document.object();
    const auto entries = object.value(QStringLiteral("templates"));
    if (!document.isObject() || object.value(QStringLiteral("schema_version")).toInt() != 1 ||
        !entries.isArray())
        return std::nullopt;
    return entries.toArray();
}

bool restoreAsset(const QString& root, const QByteArray& key) {
    if (!validKey(key))
        return false;
    QFile file(assetPath(root, key));
    return file.open(QIODevice::ReadOnly) && file.size() <= maxAssetBytes &&
           snowCanvasRestoreStampImage(key, file.read(maxAssetBytes + 1));
}

bool storeAsset(const QString& root, const QByteArray& key) {
    if (!validKey(key))
        return false;
    if (restoreAsset(root, key))
        return true;
    const QByteArray data = snowCanvasStampImagePayload(key);
    return !data.isEmpty() && writeAtomic(assetPath(root, key), data);
}

void pruneRetiredAssets(const QString& root, const QList<StampTemplate>& previous,
                        const QList<StampTemplate>& committed) {
    QSet<QByteArray> retained;
    for (const auto& item : committed) {
        retained.insert(item.original);
        retained.insert(item.cutout);
    }
    for (const auto& item : previous) {
        for (const QByteArray& key : {item.original, item.cutout}) {
            if (validKey(key) && !retained.contains(key))
                QFile::remove(assetPath(root, key));
        }
    }
}

double parameter(const QJsonObject& config, const QString& key, double fallback, double minimum,
                 double maximum) {
    const double value = config.value(key).toDouble(fallback);
    return std::isfinite(value) ? std::clamp(value, minimum, maximum) : fallback;
}

} // namespace

QJsonObject encodeStampStyle(const SnowCanvasStampStyle& style) {
    return {
        {QStringLiteral("text"), style.text},
        {QStringLiteral("font"), style.fontFamily},
        {QStringLiteral("color"), style.color.name(QColor::HexArgb)},
        {QStringLiteral("border"), style.border ? style.border->name(QColor::HexArgb) : QString()},
        {QStringLiteral("size"), style.size},
        {QStringLiteral("opacity"), style.opacity},
        {QStringLiteral("angle"), style.angle},
        {QStringLiteral("gap"), style.gap},
        {QStringLiteral("tiled"), style.tiled},
        {QStringLiteral("image_aspect_ratio"), style.imageAspectRatio}};
}

SnowCanvasStampStyle decodeStampStyle(const QJsonObject& config) {
    SnowCanvasStampStyle style;
    style.text = config.value(QStringLiteral("text")).toString().left(256);
    style.fontFamily = config.value(QStringLiteral("font")).toString().left(128);
    const QColor color(config.value(QStringLiteral("color")).toString());
    if (color.isValid())
        style.color = color;
    const QColor border(config.value(QStringLiteral("border")).toString());
    if (border.isValid())
        style.border = border;
    style.size = parameter(config, QStringLiteral("size"), style.size, 16, 600);
    style.opacity = parameter(config, QStringLiteral("opacity"), style.opacity, 0, 1);
    style.angle = parameter(config, QStringLiteral("angle"), style.angle, -180, 180);
    style.gap = parameter(config, QStringLiteral("gap"), style.gap, 10, 400);
    style.imageAspectRatio =
        parameter(config, QStringLiteral("image_aspect_ratio"), 1, 1.0 / 100000, 100000);
    style.tiled = config.value(QStringLiteral("tiled")).toBool();
    return style;
}

StampTemplateRepository::StampTemplateRepository(QString root) : m_root(std::move(root)) {
    if (m_root.isEmpty()) {
        const auto directory = ApplicationStorage::instance().status().effectiveDirectory;
        if (!directory.isEmpty())
            m_root = QDir(directory).filePath(QStringLiteral("stamps"));
    }
}

QList<StampTemplate> StampTemplateRepository::list() const {
    const auto entries = readStampIndex(m_root);
    if (!entries)
        return {};
    QList<StampTemplate> stamps;
    QSet<QString> ids;
    for (const auto& entry : *entries) {
        const auto item = entry.toObject();
        StampTemplate stamp;
        stamp.id = item.value(QStringLiteral("id")).toString();
        stamp.name = item.value(QStringLiteral("name")).toString();
        stamp.style = decodeStampStyle(item.value(QStringLiteral("style")).toObject());
        stamp.original = item.value(QStringLiteral("original")).toString().toLatin1();
        stamp.cutout = item.value(QStringLiteral("cutout")).toString().toLatin1();
        stamp.useCutout = item.value(QStringLiteral("use_cutout")).toBool();
        if (QUuid(stamp.id).isNull() || stamp.name.trimmed().isEmpty() || ids.contains(stamp.id) ||
            (!stamp.original.isEmpty() && !validKey(stamp.original)) ||
            (!stamp.cutout.isEmpty() && !validKey(stamp.cutout)))
            continue;
        stamp.style.imageKey =
            stamp.useCutout && !stamp.cutout.isEmpty() ? stamp.cutout : stamp.original;
        if (!stamp.style.isValid())
            continue;
        ids.insert(stamp.id);
        stamps.push_back(std::move(stamp));
    }
    return stamps;
}

bool StampTemplateRepository::writeIndex(const QList<StampTemplate>& stamps) const {
    QJsonArray records;
    for (const auto& stamp : stamps) {
        records.append(
            QJsonObject{{QStringLiteral("id"), stamp.id},
                        {QStringLiteral("name"), stamp.name},
                        {QStringLiteral("style"), encodeStampStyle(stamp.style)},
                        {QStringLiteral("original"), QString::fromLatin1(stamp.original)},
                        {QStringLiteral("cutout"), QString::fromLatin1(stamp.cutout)},
                        {QStringLiteral("use_cutout"), stamp.useCutout}});
    }
    const auto bytes = QJsonDocument(QJsonObject{{QStringLiteral("schema_version"), 1},
                                                 {QStringLiteral("templates"), records}})
                           .toJson(QJsonDocument::Compact);
    return bytes.size() <= maxIndexBytes &&
           writeAtomic(QDir(m_root).filePath(QStringLiteral("templates.json")), bytes);
}

bool StampTemplateRepository::save(StampTemplate& stamp) const {
    if (m_root.isEmpty() || !stamp.style.isValid() || stamp.name.trimmed().isEmpty() ||
        stamp.name.size() > 120 || !QDir().mkpath(QDir(m_root).filePath(QStringLiteral("images"))))
        return false;
    if (!stamp.style.imageKey.isEmpty()) {
        const QByteArray selected =
            stamp.useCutout && !stamp.cutout.isEmpty() ? stamp.cutout : stamp.original;
        if (selected != stamp.style.imageKey)
            return false;
    }
    QLockFile lock(QDir(m_root).filePath(QStringLiteral("templates.lock")));
    if (!lock.tryLock(1000) || !readStampIndex(m_root))
        return false;
    if ((!stamp.original.isEmpty() && !storeAsset(m_root, stamp.original)) ||
        (!stamp.cutout.isEmpty() && !storeAsset(m_root, stamp.cutout)))
        return false;
    const auto previous = list();
    auto next = previous;
    if (stamp.id.isEmpty())
        stamp.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto existing = std::find_if(next.begin(), next.end(),
                                 [&](const auto& item) { return item.id == stamp.id; });
    if (existing == next.end())
        next.append(stamp);
    else
        *existing = stamp;
    if (!writeIndex(next))
        return false;
    pruneRetiredAssets(m_root, previous, next);
    return true;
}

bool StampTemplateRepository::remove(const QString& id) const {
    if (m_root.isEmpty())
        return false;
    QLockFile lock(QDir(m_root).filePath(QStringLiteral("templates.lock")));
    if (!lock.tryLock(1000) || !readStampIndex(m_root))
        return false;
    const auto previous = list();
    auto next = previous;
    if (next.removeIf([&](const auto& item) { return item.id == id; }) == 0 || !writeIndex(next))
        return false;
    pruneRetiredAssets(m_root, previous, next);
    return true;
}

bool StampTemplateRepository::loadImages(const StampTemplate& stamp) const {
    return (stamp.original.isEmpty() || restoreAsset(m_root, stamp.original)) &&
           (stamp.cutout.isEmpty() || restoreAsset(m_root, stamp.cutout));
}

} // namespace snow_shot::storage
