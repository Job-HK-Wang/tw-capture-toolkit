#include "screenshotstampcontrols.h"

#include "snow_shot/image/stampimageprocessor.h"
#include "snow_shot/storage/applicationstorage.h"
#include "snow_shot/storage/settingsadapters.h"
#include "snow_shot/storage/stamptemplaterepository.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QFileDialog>
#include <QFontComboBox>
#include <QFontMetrics>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QtConcurrentRun>

#include <algorithm>
#include <utility>

namespace {

using snow_shot::image::StampImageResult;
using snow_shot::image::StampImageStatus;
using snow_shot::storage::StampTemplate;
using snow_shot::storage::StampTemplateRepository;

const QString stampStyleKey = QStringLiteral("drawing/stamp_style");

class ScreenshotStampControls final : public QWidget {
    Q_DECLARE_TR_FUNCTIONS(ScreenshotStampControls)
  public:
    ScreenshotStampControls(QWidget* parent, QWidget* dialogParent,
                            std::function<void(const SnowCanvasStampStyle&)> onStyle,
                            std::function<void()> onSize,
                            std::function<void(bool)> onWatermark,
                            std::function<std::optional<SnowCanvasStampStyle>()> committed)
        : QWidget(parent), m_dialogParent(dialogParent), m_onStyle(std::move(onStyle)),
          m_onSize(std::move(onSize)),
          m_onWatermark(std::move(onWatermark)), m_committed(std::move(committed)) {
        setObjectName(QStringLiteral("screenshotStampControls"));
        auto* root = new QVBoxLayout(this);
        root->setContentsMargins(4, 3, 4, 3);
        root->setSpacing(4);
        auto* first = new QHBoxLayout;
        m_presets = new QComboBox(this);
        m_presets->setObjectName(QStringLiteral("screenshotStampPresets"));
        m_presets->setAccessibleName(tr("Saved stamps"));
        m_presets->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
        m_presets->setMinimumContentsLength(10);
        m_presets->setMaximumWidth(150);
        first->addWidget(m_presets);
        auto* manage = new QToolButton(this);
        manage->setText(tr("Manage stamps"));
        manage->setPopupMode(QToolButton::InstantPopup);
        auto* menu = new QMenu(manage);
        menu->addAction(tr("Save as a new stamp"), this, [this] { savePreset(true); });
        m_update = menu->addAction(tr("Update current stamp"), this, [this] { savePreset(false); });
        m_rename = menu->addAction(tr("Rename stamp"), this, [this] { renamePreset(); });
        m_delete = menu->addAction(tr("Delete stamp"), this, [this] { deletePreset(); });
        menu->addAction(tr("Edit applied watermark"), this, [this] {
            const auto layer = m_committed();
            if (!layer)
                return;
            if (layer->imageKey != m_original && layer->imageKey != m_cutout) {
                m_original = layer->imageKey;
                m_cutout.clear();
            }
            m_imageRatio = layer->imageAspectRatio;
            applyInputs(*layer, layer->imageKey == m_cutout && !m_cutout.isEmpty());
        });
        manage->setMenu(menu);
        first->addWidget(manage);
        m_mode = new QComboBox(this);
        m_mode->setObjectName(QStringLiteral("screenshotStampMode"));
        m_mode->addItems({tr("Single stamp"), tr("Tiled watermark")});
        first->addWidget(m_mode);
        m_kind = new QComboBox(this);
        m_kind->setObjectName(QStringLiteral("screenshotStampContentType"));
        m_kind->addItems({tr("Text"), tr("Image")});
        first->addWidget(m_kind);
        m_text = new QLineEdit(this);
        m_text->setObjectName(QStringLiteral("screenshotStampText"));
        m_text->setPlaceholderText(tr("Stamp text"));
        m_text->setMaxLength(256);
        first->addWidget(m_text, 1);
        m_font = new QFontComboBox(this);
        m_font->setMaximumWidth(137);
        m_font->setAccessibleName(tr("Stamp font"));
        first->addWidget(m_font);
        m_textColor = new QPushButton(tr("Text color"), this);
        first->addWidget(m_textColor);
        m_import = new QPushButton(tr("Choose image"), this);
        m_import->setObjectName(QStringLiteral("screenshotStampImport"));
        first->addWidget(m_import);
        m_thumbnail = new QLabel(this);
        m_thumbnail->setFixedSize(44, 30);
        m_thumbnail->setAccessibleName(tr("Stamp preview"));
        first->addWidget(m_thumbnail);
        m_cutoutCheck = new QCheckBox(tr("Auto remove background"), this);
        m_cutoutCheck->setObjectName(QStringLiteral("screenshotStampCutout"));
        first->addWidget(m_cutoutCheck);
        root->addLayout(first);

        auto* second = new QHBoxLayout;
        m_border = new QCheckBox(tr("Border"), this);
        m_border->setObjectName(QStringLiteral("screenshotStampBorder"));
        second->addWidget(m_border);
        m_borderColor = new QPushButton(tr("Border color"), this);
        second->addWidget(m_borderColor);
        m_size = spin(second, tr("Size"), 16, 600, QStringLiteral(" px"));
        m_opacity = spin(second, tr("Opacity"), 0, 100, QStringLiteral("%"));
        m_angle = spin(second, tr("Angle"), -180, 180, QString(QChar(0x00b0)));
        m_gap = spin(second, tr("Spacing"), 10, 400, QStringLiteral(" px"));
        m_apply = new QPushButton(tr("Apply"), this);
        m_apply->setObjectName(QStringLiteral("screenshotStampApply"));
        second->addWidget(m_apply);
        m_remove = new QPushButton(tr("Remove"), this);
        m_remove->setObjectName(QStringLiteral("screenshotStampRemove"));
        second->addWidget(m_remove);

        m_status = new QLabel(this);
        m_status->setObjectName(QStringLiteral("screenshotStampStatus"));
        m_status->hide();
        second->addWidget(m_status);
        root->addLayout(second);

        connect(m_presets, qOverload<int>(&QComboBox::activated), this, [this] { choosePreset(); });
        for (auto* combo : {m_mode, m_kind})
            connect(combo, qOverload<int>(&QComboBox::currentIndexChanged), this,
                    [this] { changed(); });
        connect(m_text, &QLineEdit::textChanged, this, [this] { changed(); });
        connect(m_font, &QFontComboBox::currentFontChanged, this, [this] { changed(); });
        for (auto* check : {m_border, m_cutoutCheck})
            connect(check, &QCheckBox::toggled, this, [this] { changed(); });
        for (auto* number : {m_size, m_opacity, m_angle, m_gap})
            connect(number, qOverload<int>(&QSpinBox::valueChanged), this, [this] { changed(); });
        connect(m_textColor, &QPushButton::clicked, this, [this] { chooseColor(m_color); });
        connect(m_borderColor, &QPushButton::clicked, this,
                [this] { chooseColor(m_outlineColor); });
        connect(m_import, &QPushButton::clicked, this, [this] { importFile(); });
        connect(m_apply, &QPushButton::clicked, this, [this] {
            m_onWatermark(false);
            refreshWatermarkActions();
        });
        connect(m_remove, &QPushButton::clicked, this, [this] {
            m_onWatermark(true);
            refreshWatermarkActions();
        });
        m_persist.setSingleShot(true);
        m_persist.setInterval(300);
        connect(&m_persist, &QTimer::timeout, this, [this] {
            auto settings = currentStyle();
            settings.text.clear();
            auto& storage = snow_shot::storage::ApplicationStorage::instance();
            if (storage.isInitialized()) {
                static_cast<void>(snow_shot::storage::setDrawingStyleValues(
                    {{stampStyleKey, snow_shot::storage::encodeStampStyle(settings)}}));
            }
        });

        auto& storage = snow_shot::storage::ApplicationStorage::instance();
        const auto stored = storage.isInitialized()
                                ? storage.configuration().value(stampStyleKey).toObject()
                                : QJsonObject{};
        applyInputs(snow_shot::storage::decodeStampStyle(stored), false);
        reloadPresets();
    }

    void refreshWatermarkActions() {
        m_remove->setEnabled(m_committed().has_value());
    }

  private:
    QSpinBox* spin(QHBoxLayout* row, const QString& label, int low, int high,
                   const QString& suffix) {
        auto* field = new QSpinBox(this);
        field->setAccessibleName(label);
        field->setRange(low, high);
        field->setSuffix(suffix);
        auto* title = new QLabel(label, this);
        title->setBuddy(field);
        row->addWidget(title);
        row->addWidget(field);
        if (low == 10)
            m_gapLabel = title;
        return field;
    }

    QWidget* dialogParent() {
        return m_dialogParent ? m_dialogParent.data() : window();
    }

    SnowCanvasStampStyle currentStyle() const {
        SnowCanvasStampStyle style;
        if (m_kind->currentIndex() == 0) {
            style.text = m_text->text();
            style.fontFamily = m_font->currentFont().family();
            style.color = m_color;
        } else {
            style.imageKey =
                m_cutoutCheck->isChecked() && !m_cutout.isEmpty() ? m_cutout : m_original;
            style.imageAspectRatio = m_imageRatio;
        }
        if (m_border->isChecked())
            style.border = m_outlineColor;
        style.size = m_size->value();
        style.opacity = m_opacity->value() / 100.0;
        style.angle = m_angle->value();
        style.gap = m_gap->value();
        style.tiled = m_mode->currentIndex() == 1;
        return style;
    }

    void applyInputs(const SnowCanvasStampStyle& style, bool useCutout) {
        m_sync = true;
        m_kind->setCurrentIndex(style.imageKey.isEmpty() ? 0 : 1);
        m_mode->setCurrentIndex(style.tiled ? 1 : 0);
        m_text->setText(style.text);
        if (!style.fontFamily.isEmpty())
            m_font->setCurrentFont(QFont(style.fontFamily));
        m_color = style.color;
        m_outlineColor = style.border.value_or(QColor(185, 25, 35));
        m_border->setChecked(style.border.has_value());
        m_cutoutCheck->setChecked(useCutout && !m_cutout.isEmpty());
        m_size->setValue(qRound(style.size));
        m_opacity->setValue(qRound(style.opacity * 100));
        m_angle->setValue(qRound(style.angle));
        m_gap->setValue(qRound(style.gap));
        m_sync = false;
        changed();
    }

    void changed() {
        if (m_sync)
            return;
        auto style = currentStyle();
        const bool picture = m_kind->currentIndex() == 1;
        m_text->setVisible(!picture);
        m_font->setVisible(!picture);
        m_textColor->setVisible(!picture);
        m_import->setVisible(picture);
        m_thumbnail->setVisible(picture && !style.imageKey.isEmpty());
        m_cutoutCheck->setVisible(picture);
        m_cutoutCheck->setEnabled(!m_cutout.isEmpty());
        m_borderColor->setEnabled(m_border->isChecked());
        m_gap->setVisible(style.tiled);
        m_gapLabel->setVisible(style.tiled);
        m_apply->setVisible(style.tiled);
        m_apply->setEnabled(style.isValid());
        m_remove->setVisible(style.tiled);
        refreshWatermarkActions();
        m_textColor->setStyleSheet(QStringLiteral("color: %1").arg(m_color.name()));
        m_borderColor->setStyleSheet(QStringLiteral("color: %1").arg(m_outlineColor.name()));
        if (!style.imageKey.isEmpty())
            updateThumbnail(style.imageKey);
        m_onStyle(style);
        m_onSize();
        m_persist.start();
    }

    void updateThumbnail(const QByteArray& key) {
        const QImage image = snowCanvasStampImage(key);
        QPixmap preview(m_thumbnail->size());
        preview.fill(Qt::white);
        QPainter painter(&preview);
        for (int y = 0; y < preview.height(); y += 5) {
            for (int x = 0; x < preview.width(); x += 5) {
                if (((x + y) / 5) % 2)
                    painter.fillRect(x, y, 5, 5, QColor(208, 208, 208));
            }
        }
        if (!image.isNull()) {
            const QSizeF size = image.size().scaled(preview.size(), Qt::KeepAspectRatio);
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            const QPointF origin((preview.width() - size.width()) / 2,
                                 (preview.height() - size.height()) / 2);
            painter.drawImage(QRectF(origin, size), image);
        }
        painter.end();
        m_thumbnail->setPixmap(preview);
    }

    void notify(const QString& message) {
        m_status->setText(m_status->fontMetrics().elidedText(message, Qt::ElideRight, 345));
        m_status->setAccessibleName(message);
        m_status->setToolTip(message);
        m_status->setVisible(!message.isEmpty());
        m_onSize();
    }

    void chooseColor(QColor& color) {
        const QColor value = QColorDialog::getColor(color, dialogParent(), tr("Choose color"),
                                                    QColorDialog::ShowAlphaChannel);
        if (value.isValid()) {
            color = value;
            changed();
        }
    }

    void importFile() {
        const auto file =
            QFileDialog::getOpenFileName(dialogParent(), tr("Choose stamp image"), {},
                                         tr("Stamp images (*.png *.jpg *.jpeg *.webp)"));
        if (file.isEmpty())
            return;
        m_import->setEnabled(false);
        auto* pending = new QFutureWatcher<StampImageResult>(this);
        connect(pending, &QFutureWatcher<StampImageResult>::finished, this, [this, pending] {
            const auto result = pending->result();
            pending->deleteLater();
            m_import->setEnabled(true);
            if (result.original.isNull()) {
                notify(tr("The image could not be read or is damaged"));
                return;
            }
            const QByteArray original = snowCanvasRegisterStampImage(result.original);
            const QByteArray cutout = snowCanvasRegisterStampImage(result.cutout);
            if (original.isEmpty()) {
                notify(tr("The image exceeds the stamp memory limit"));
                return;
            }
            m_original = original;
            m_cutout = cutout;
            m_imageRatio = double(result.original.width()) / result.original.height();
            m_cutoutCheck->setChecked(!m_cutout.isEmpty());
            if (result.status == StampImageStatus::ExistingTransparency)
                notify(tr("Original transparency was preserved"));
            else if (result.status == StampImageStatus::UnreliableBackground)
                notify(tr("The background could not be identified reliably. The original image was "
                          "kept."));
            else if (cutout.isEmpty())
                notify(tr("The image exceeds the stamp memory limit"));
            else
                notify({});
            changed();
        });
        pending->setFuture(
            QtConcurrent::run([file] { return snow_shot::image::importStampImage(file); }));
    }

    void reloadPresets(const QString& select = {}) {
        const QSignalBlocker blocked(m_presets);
        m_presets->clear();
        m_presets->addItem(tr("Saved stamps"));
        for (const auto& stamp : StampTemplateRepository().list())
            m_presets->addItem(stamp.name, stamp.id);
        const int index = m_presets->findData(select);
        m_presets->setCurrentIndex(index < 0 ? 0 : index);
        setPresetActions();
    }

    void setPresetActions() {
        const bool selected = !m_presets->currentData().toString().isEmpty();
        for (auto* action : {m_update, m_rename, m_delete})
            action->setEnabled(selected);
    }

    std::optional<StampTemplate> selectedPreset() const {
        const auto id = m_presets->currentData().toString();
        for (const auto& stamp : StampTemplateRepository().list()) {
            if (stamp.id == id)
                return stamp;
        }
        return std::nullopt;
    }

    void choosePreset() {
        setPresetActions();
        const auto stamp = selectedPreset();
        if (!stamp)
            return;
        if (!StampTemplateRepository().loadImages(*stamp)) {
            notify(tr("The stamp image is missing or damaged"));
            return;
        }
        m_original = stamp->original;
        m_cutout = stamp->cutout;
        m_imageRatio = stamp->style.imageAspectRatio;
        notify({});
        applyInputs(stamp->style, stamp->useCutout);
    }

    QString askName(const QString& current = {}) {
        bool confirmed = false;
        const auto name = QInputDialog::getText(dialogParent(), tr("Save stamp"), tr("Stamp name"),
                                                QLineEdit::Normal, current, &confirmed);
        return confirmed ? name.trimmed().left(120) : QString();
    }

    void savePreset(bool create) {
        const auto style = currentStyle();
        if (!style.isValid()) {
            notify(tr("Enter text or choose a stamp image first"));
            return;
        }
        auto stamp = create ? StampTemplate{} : selectedPreset().value_or(StampTemplate{});
        if (create)
            stamp.name = askName();
        if (stamp.name.isEmpty())
            return;
        stamp.style = style;
        stamp.original = style.imageKey.isEmpty() ? QByteArray{} : m_original;
        stamp.cutout = style.imageKey.isEmpty() ? QByteArray{} : m_cutout;
        stamp.useCutout = style.imageKey == m_cutout && !m_cutout.isEmpty();
        if (!StampTemplateRepository().save(stamp)) {
            notify(tr("Could not save the stamp"));
            return;
        }
        notify({});
        reloadPresets(stamp.id);
    }

    void renamePreset() {
        auto stamp = selectedPreset();
        if (!stamp)
            return;
        const auto name = askName(stamp->name);
        if (name.isEmpty())
            return;
        stamp->name = name;
        if (StampTemplateRepository().save(*stamp))
            reloadPresets(stamp->id);
        else
            notify(tr("Could not save the stamp"));
    }

    void deletePreset() {
        const auto stamp = selectedPreset();
        if (!stamp || QMessageBox::question(dialogParent(), tr("Delete stamp"),
                                            tr("Delete saved stamp “%1”?").arg(stamp->name)) !=
                          QMessageBox::Yes)
            return;
        if (StampTemplateRepository().remove(stamp->id))
            reloadPresets();
        else
            notify(tr("Could not delete the stamp"));
    }

    QPointer<QWidget> m_dialogParent;
    std::function<void(const SnowCanvasStampStyle&)> m_onStyle;
    std::function<void()> m_onSize;
    std::function<void(bool)> m_onWatermark;
    std::function<std::optional<SnowCanvasStampStyle>()> m_committed;
    QComboBox *m_presets = nullptr, *m_mode = nullptr, *m_kind = nullptr;
    QLineEdit* m_text = nullptr;
    QFontComboBox* m_font = nullptr;
    QPushButton *m_textColor = nullptr, *m_borderColor = nullptr, *m_import = nullptr,
                *m_apply = nullptr, *m_remove = nullptr;
    QAction *m_update = nullptr, *m_rename = nullptr, *m_delete = nullptr;
    QCheckBox *m_cutoutCheck = nullptr, *m_border = nullptr;
    QSpinBox *m_size = nullptr, *m_opacity = nullptr, *m_angle = nullptr, *m_gap = nullptr;
    QLabel *m_thumbnail = nullptr, *m_gapLabel = nullptr, *m_status = nullptr;
    QTimer m_persist;
    QByteArray m_original;
    QByteArray m_cutout;
    QColor m_color{185, 25, 35};
    QColor m_outlineColor{185, 25, 35};
    double m_imageRatio = 1.0;
    bool m_sync = false;
};

} // namespace

QWidget*
makeScreenshotStampControls(QWidget* parent, QWidget* dialogParent,
                            std::function<void(const SnowCanvasStampStyle&)> styleChanged,
                            std::function<void()> sizeChanged,
                            std::function<void(bool)> watermarkRequested,
                            std::function<std::optional<SnowCanvasStampStyle>()> committed) {
    return new ScreenshotStampControls(parent, dialogParent, std::move(styleChanged),
                                       std::move(sizeChanged), std::move(watermarkRequested),
                                       std::move(committed));
}

void refreshScreenshotStampWatermarkActions(QWidget* controls) {
    if (controls)
        static_cast<ScreenshotStampControls*>(controls)->refreshWatermarkActions();
}
