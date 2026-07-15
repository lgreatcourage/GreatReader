#include "settingspage.h"
#include "ui_settingspage.h"
#include "../../readingtypographyutils.h"
#include "../../iconutils.h"
#include "../../hotkeymanager.h"

#include <QAbstractSpinBox>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDir>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFontComboBox>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeySequenceEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

namespace {
QString rgbaString(const QColor &color)
{
    return QStringLiteral("rgba(%1, %2, %3, %4)")
        .arg(color.red())
        .arg(color.green())
        .arg(color.blue())
        .arg(color.alpha());
}

QColor withOpacity(const QColor &color, int opacityPercent)
{
    QColor result = color;
    result.setAlpha(opacityPercent * 255 / 100);
    return result;
}

struct ShortcutValidationResult {
    bool canSave = true;
    bool hasConflict = false;
    QString message;
};

ShortcutValidationResult validateShortcuts(const ShortcutSettings &shortcuts)
{
    const HotkeyValidationResult validation = HotkeyManager::instance().validateAll(shortcuts);
    ShortcutValidationResult result;
    result.canSave = validation.ok;
    result.hasConflict = !validation.ok;
    if (validation.ok) {
        result.message = QObject::tr("提示：当前快捷键无冲突");
    } else {
        QStringList lines;
        for (const HotkeyConflict &conflict : validation.conflicts) {
            lines.append(conflict.message);
        }
        result.message = lines.join(QLatin1Char('\n'));
    }
    return result;
}
} // namespace

SettingsPage::SettingsPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::SettingsPage)
    , contentScrollArea(nullptr)
    , readingPreviewBrowser(nullptr)
    , shortcutPreviewLabel(nullptr)
    , dualLineOptionsWidget(nullptr)
    , multiLineOptionsWidget(nullptr)
    , dualLineLayoutCombo(nullptr)
    , multiLineCountSpin(nullptr)
{
    ui->setupUi(this);
    ui->navMenu->setCurrentRow(0);
    ui->opacitySlider->setTracking(true);
    ui->fontSizeSlider->setTracking(true);
    ui->lineSpaceSlider->setTracking(true);

    setupLayout();
    setupDisplayModeOptions();
    setupPreviewWidgets();
    setupAboutPage();
    setupWheelGuards();
    setupConnections();
    reloadSettings();
}

SettingsPage::~SettingsPage()
{
    delete ui;
}

void SettingsPage::applyTheme(int themeMode)
{
    Q_UNUSED(themeMode);
    setStyleSheet(QString());
    ui->bottomActionArea->setStyleSheet(QString());
}

void SettingsPage::setupLayout()
{
    ui->mainLayout->setStretch(0, 1);
    ui->mainLayout->setStretch(1, 0);
    ui->bottomActionArea->setFixedHeight(68);

    ui->horizontalLayout->removeWidget(ui->contentStack);
    contentScrollArea = new QScrollArea(ui->bodyWidget);
    contentScrollArea->setWidgetResizable(true);
    contentScrollArea->setFrameShape(QFrame::NoFrame);
    contentScrollArea->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    contentScrollArea->setWidget(ui->contentStack);
    ui->horizontalLayout->addWidget(contentScrollArea, 1);

    ui->saveApplyBtn->setMinimumSize(108, 38);
    ui->cancelBtn->setMinimumSize(108, 38);
    ui->resetBtn->setMinimumHeight(38);
    ui->bottomActionArea->raise();
}

void SettingsPage::setupDisplayModeOptions()
{
    if (ui->displayModeCombo->count() < 3) {
        ui->displayModeCombo->addItem(tr("多行显示"));
    }

    dualLineOptionsWidget = new QWidget(ui->pageLyric);
    auto *dualLineLayout = new QHBoxLayout(dualLineOptionsWidget);
    dualLineLayout->setContentsMargins(0, 0, 0, 0);
    auto *dualLineLabel = new QLabel(tr("双行对齐"), dualLineOptionsWidget);
    dualLineLayoutCombo = new QComboBox(dualLineOptionsWidget);
    dualLineLayoutCombo->addItem(tr("两行都居中"));
    dualLineLayoutCombo->addItem(tr("上行靠左，下行靠右"));
    dualLineLayout->addWidget(dualLineLabel);
    dualLineLayout->addWidget(dualLineLayoutCombo);
    dualLineLayout->addStretch();

    multiLineOptionsWidget = new QWidget(ui->pageLyric);
    auto *multiLineLayout = new QHBoxLayout(multiLineOptionsWidget);
    multiLineLayout->setContentsMargins(0, 0, 0, 0);
    auto *multiLineLabel = new QLabel(tr("显示行数"), multiLineOptionsWidget);
    multiLineCountSpin = new QSpinBox(multiLineOptionsWidget);
    multiLineCountSpin->setRange(3, 5);
    multiLineCountSpin->setSuffix(tr(" 行"));
    multiLineLayout->addWidget(multiLineLabel);
    multiLineLayout->addWidget(multiLineCountSpin);
    multiLineLayout->addStretch();

    const int previewIndex = ui->verticalLayout->indexOf(ui->previewFrame);
    ui->verticalLayout->insertWidget(previewIndex, dualLineOptionsWidget);
    ui->verticalLayout->insertWidget(previewIndex + 1, multiLineOptionsWidget);
}

void SettingsPage::setupPreviewWidgets()
{
    auto *readingPreviewFrame = new QFrame(ui->pageTypo);
    readingPreviewFrame->setObjectName(QStringLiteral("previewFrame"));
    readingPreviewFrame->setFrameShape(QFrame::StyledPanel);
    auto *readingPreviewLayout = new QVBoxLayout(readingPreviewFrame);
    auto *readingPreviewTitle = new QLabel(tr("阅读预览"), readingPreviewFrame);
    readingPreviewTitle->setProperty("class", QStringLiteral("descLabel"));
    readingPreviewBrowser = new QTextBrowser(readingPreviewFrame);
    readingPreviewBrowser->setMinimumHeight(180);
    readingPreviewBrowser->setFrameShape(QFrame::NoFrame);
    readingPreviewBrowser->installEventFilter(this);
    readingPreviewLayout->setContentsMargins(40, 0, 40, 0);
    readingPreviewLayout->addWidget(readingPreviewTitle);
    readingPreviewLayout->addWidget(readingPreviewBrowser);
    ui->verticalLayout_3->insertWidget(ui->verticalLayout_3->count() - 1, readingPreviewFrame);

    auto *shortcutPreviewFrame = new QFrame(ui->pageShortcut);
    shortcutPreviewFrame->setObjectName(QStringLiteral("previewFrame"));
    shortcutPreviewFrame->setFrameShape(QFrame::StyledPanel);
    auto *shortcutPreviewLayout = new QVBoxLayout(shortcutPreviewFrame);
    auto *shortcutPreviewTitle = new QLabel(tr("快捷键预览"), shortcutPreviewFrame);
    shortcutPreviewTitle->setProperty("class", QStringLiteral("descLabel"));
    shortcutPreviewLabel = new QLabel(shortcutPreviewFrame);
    shortcutPreviewLabel->setWordWrap(true);
    shortcutPreviewLabel->setMinimumHeight(120);
    shortcutPreviewLayout->addWidget(shortcutPreviewTitle);
    shortcutPreviewLayout->addWidget(shortcutPreviewLabel);
    ui->verticalLayout_4->insertWidget(ui->verticalLayout_4->count() - 1, shortcutPreviewFrame);
}

void SettingsPage::setupAboutPage()
{
    const QPixmap logo = loadAppLogoPixmap(96);
    if (!logo.isNull()) {
        ui->aboutLogoLabel->setPixmap(logo);
        ui->aboutLogoLabel->setFixedSize(logo.size());
    }

    const QString version = QCoreApplication::applicationVersion();
    ui->aboutVersionLabel->setText(version.isEmpty()
                                       ? tr("版本 1.0.0")
                                       : tr("版本 %1").arg(version));

    ui->aboutDescLabel->setTextFormat(Qt::RichText);
    ui->aboutDescLabel->setOpenExternalLinks(true);
    ui->aboutDescLabel->setText(tr(
        "<p style=\"margin:0 0 14px 0; line-height:1.6;\">"
        "GreatReader 不走普通阅读器堆功能的路，更在意「看得轻、读得静」。"
        "</p>"
        "<p style=\"margin:0 0 8px 0; line-height:1.7;\"><b>亮点</b></p>"
        "<p style=\"margin:0 0 6px 0; line-height:1.7;\">· 桌面歌词：把阅读进度悬浮在桌面，像听歌一样翻看文字</p>"
        "<p style=\"margin:0 0 14px 0; line-height:1.7;\">· 隐藏式阅读：主窗口可藏到托盘，只留一缕歌词，专注不被打扰</p>"
        "<p style=\"margin:0 0 6px 0; line-height:1.7;\"><b>开发者</b>　LGreatCourage</p>"
        "<p style=\"margin:0 0 6px 0; line-height:1.7;\"><b>开发环境</b>　C++17 · Qt 6 · CMake · Windows</p>"
        "<p style=\"margin:0; line-height:1.7;\"><b>联系邮箱</b>　"
        "<a href=\"mailto:lgreatcourage@163.com\">lgreatcourage@163.com</a></p>"));
}

void SettingsPage::reloadSettings()
{
    savedSettings = AppSettings::load();
    draftSettings = savedSettings;
    loadDraftToUi();
    QTimer::singleShot(0, this, [this]() {
        readShortcutsFromUi();
        updateShortcutValidation();
    });
}

void SettingsPage::openShortcutSection()
{
    ui->navMenu->setCurrentRow(2);
    reloadSettings();
}

void SettingsPage::setupConnections()
{
    connect(ui->opacitySlider, &QSlider::valueChanged, this, [this](int value) {
        ui->opacityValLabel->setText(QStringLiteral("%1%").arg(value));
        syncUiToDraft();
        updateLyricPreview();
    });
    connect(ui->fontSizeSlider, &QSlider::valueChanged, this, [this](int value) {
        ui->fontSizeValLabel->setText(QStringLiteral("%1px").arg(value));
        syncUiToDraft();
        updateLyricPreview();
    });
    connect(ui->lineSpaceSlider, &QSlider::valueChanged, this, [this](int value) {
        ui->lineSpaceValLabel->setText(QStringLiteral("%1px").arg(value));
        syncUiToDraft();
        updateLyricPreview();
    });

    connect(ui->enableLyricCheck, &QCheckBox::toggled, this, [this]() { syncUiToDraft(); updateLyricPreview(); });
    connect(ui->alwaysOnTopCheck, &QCheckBox::toggled, this, [this]() { syncUiToDraft(); });
    connect(ui->mousePassCheck, &QCheckBox::toggled, this, [this]() { syncUiToDraft(); });
    connect(ui->displayModeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        syncUiToDraft();
        updateDisplayModeOptionsVisibility();
        updateLyricPreview();
    });
    connect(dualLineLayoutCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        syncUiToDraft();
        updateLyricPreview();
    });
    connect(multiLineCountSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this]() {
        syncUiToDraft();
        updateLyricPreview();
    });

    connect(ui->fontComboBox, &QFontComboBox::currentFontChanged, this, [this](const QFont &) {
        syncUiToDraft();
        updateReadingPreview();
    });
    connect(ui->readFontSizeSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this]() {
        syncUiToDraft();
        updateReadingPreview();
    });
    connect(ui->lineHeightSpin, qOverload<double>(&QDoubleSpinBox::valueChanged), this, [this]() {
        syncUiToDraft();
        updateReadingPreview();
    });
    connect(ui->paraSpaceSpin, qOverload<int>(&QSpinBox::valueChanged), this, [this]() {
        syncUiToDraft();
        updateReadingPreview();
    });
    connect(ui->pageWidthCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        syncUiToDraft();
        updateReadingPreview();
    });
    connect(ui->themeCombo, qOverload<int>(&QComboBox::currentIndexChanged), this, [this]() {
        syncUiToDraft();
        updateReadingPreview();
    });

    connect(ui->shortcutToggleLyric, &QKeySequenceEdit::keySequenceChanged, this, [this]() {
        syncUiToDraft();
        updateShortcutPreview();
    });
    connect(ui->shortcutNext, &QKeySequenceEdit::keySequenceChanged, this, [this]() {
        syncUiToDraft();
        updateShortcutPreview();
    });
    connect(ui->shortcutPrev, &QKeySequenceEdit::keySequenceChanged, this, [this]() {
        syncUiToDraft();
        updateShortcutPreview();
    });
    connect(ui->shortcutAutoScroll, &QKeySequenceEdit::keySequenceChanged, this, [this]() {
        syncUiToDraft();
        updateShortcutPreview();
    });

    connect(ui->textColorBtn, &QPushButton::clicked, this, &SettingsPage::pickTextColor);
    connect(ui->bgColorBtn, &QPushButton::clicked, this, &SettingsPage::pickBgColor);
    connect(ui->saveApplyBtn, &QPushButton::clicked, this, &SettingsPage::confirmChanges);
    connect(ui->cancelBtn, &QPushButton::clicked, this, &SettingsPage::cancelChanges);
    connect(ui->resetBtn, &QPushButton::clicked, this, &SettingsPage::resetCurrentSection);

    connect(ui->openDirBtn, &QPushButton::clicked, this, [this]() {
        const QString path = ui->libraryPathEdit->text();
        if (!path.isEmpty()) {
            QDesktopServices::openUrl(QUrl::fromLocalFile(path));
        }
    });

    connect(ui->navMenu, &QListWidget::currentRowChanged, this, [this](int row) {
        Q_UNUSED(row);
        readShortcutsFromUi();
        updateShortcutValidation();
    });
}

void SettingsPage::loadDraftToUi()
{
    const QSignalBlocker blockOpacity(ui->opacitySlider);
    const QSignalBlocker blockFont(ui->fontSizeSlider);
    const QSignalBlocker blockLine(ui->lineSpaceSlider);
    const QSignalBlocker blockMode(ui->displayModeCombo);
    const QSignalBlocker blockDualLayout(dualLineLayoutCombo);
    const QSignalBlocker blockMultiCount(multiLineCountSpin);
    const QSignalBlocker blockReadSize(ui->readFontSizeSpin);
    const QSignalBlocker blockLineHeight(ui->lineHeightSpin);
    const QSignalBlocker blockPara(ui->paraSpaceSpin);
    const QSignalBlocker blockPageWidth(ui->pageWidthCombo);
    const QSignalBlocker blockTheme(ui->themeCombo);
    const QSignalBlocker blockToggle(ui->shortcutToggleLyric);
    const QSignalBlocker blockNext(ui->shortcutNext);
    const QSignalBlocker blockPrev(ui->shortcutPrev);
    const QSignalBlocker blockAuto(ui->shortcutAutoScroll);

    const DesktopLyricSettings &lyric = draftSettings.desktopLyric;
    ui->enableLyricCheck->setChecked(lyric.enabled);
    ui->alwaysOnTopCheck->setChecked(lyric.alwaysOnTop);
    ui->mousePassCheck->setChecked(lyric.mousePassThrough);
    ui->opacitySlider->setValue(lyric.opacityPercent);
    ui->fontSizeSlider->setValue(qBound(lyric.fontSize, 12, 30));
    ui->lineSpaceSlider->setValue(lyric.lineSpacing);
    ui->displayModeCombo->setCurrentIndex(lyric.displayMode);
    dualLineLayoutCombo->setCurrentIndex(lyric.dualLineLayout);
    multiLineCountSpin->setValue(lyric.multiLineCount);
    ui->opacityValLabel->setText(QStringLiteral("%1%").arg(lyric.opacityPercent));
    ui->fontSizeValLabel->setText(QStringLiteral("%1px").arg(qBound(lyric.fontSize, 12, 30)));
    ui->lineSpaceValLabel->setText(QStringLiteral("%1px").arg(lyric.lineSpacing));

    const ReadingTypographySettings &reading = draftSettings.reading;
    ui->fontComboBox->setCurrentFont(QFont(reading.fontFamily));
    ui->readFontSizeSpin->setValue(qBound(reading.fontSize, 12, 30));
    ui->lineHeightSpin->setValue(reading.lineHeight);
    ui->paraSpaceSpin->setValue(reading.paragraphSpacing);
    ui->pageWidthCombo->setCurrentIndex(reading.pageWidthMode);
    ui->themeCombo->setCurrentIndex(reading.themeMode);

    const ShortcutSettings &shortcuts = draftSettings.shortcuts;
    ui->shortcutToggleLyric->setKeySequence(shortcuts.toggleLyric);
    ui->shortcutNext->setKeySequence(shortcuts.nextSlice);
    ui->shortcutPrev->setKeySequence(shortcuts.prevSlice);
    ui->shortcutAutoScroll->setKeySequence(shortcuts.autoScroll);

    const QString libraryPath = QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
                                    .filePath(QStringLiteral("books"));
    ui->libraryPathEdit->setText(libraryPath);

    updateColorButtons();
    updateDisplayModeOptionsVisibility();
    updateLyricPreview();
    updateReadingPreview();
    updateShortcutPreview();
}

void SettingsPage::readShortcutsFromUi()
{
    draftSettings.shortcuts.toggleLyric = ui->shortcutToggleLyric->keySequence();
    draftSettings.shortcuts.nextSlice = ui->shortcutNext->keySequence();
    draftSettings.shortcuts.prevSlice = ui->shortcutPrev->keySequence();
    draftSettings.shortcuts.autoScroll = ui->shortcutAutoScroll->keySequence();
}

void SettingsPage::syncUiToDraft()
{
    draftSettings.desktopLyric.enabled = ui->enableLyricCheck->isChecked();
    draftSettings.desktopLyric.alwaysOnTop = ui->alwaysOnTopCheck->isChecked();
    draftSettings.desktopLyric.mousePassThrough = ui->mousePassCheck->isChecked();
    draftSettings.desktopLyric.opacityPercent = ui->opacitySlider->value();
    draftSettings.desktopLyric.fontSize = ui->fontSizeSlider->value();
    draftSettings.desktopLyric.lineSpacing = ui->lineSpaceSlider->value();
    draftSettings.desktopLyric.displayMode = ui->displayModeCombo->currentIndex();
    draftSettings.desktopLyric.dualLineLayout = dualLineLayoutCombo->currentIndex();
    draftSettings.desktopLyric.multiLineCount = multiLineCountSpin->value();

    draftSettings.reading.fontFamily = ui->fontComboBox->currentFont().family();
    draftSettings.reading.fontSize = ui->readFontSizeSpin->value();
    draftSettings.reading.lineHeight = ui->lineHeightSpin->value();
    draftSettings.reading.paragraphSpacing = ui->paraSpaceSpin->value();
    draftSettings.reading.pageWidthMode = ui->pageWidthCombo->currentIndex();
    draftSettings.reading.themeMode = ui->themeCombo->currentIndex();

    readShortcutsFromUi();
}

void SettingsPage::updateDisplayModeOptionsVisibility()
{
    const int mode = ui->displayModeCombo->currentIndex();
    dualLineOptionsWidget->setVisible(mode == 1);
    multiLineOptionsWidget->setVisible(mode == 2);
}

void SettingsPage::updateLyricPreview()
{
    const DesktopLyricSettings &lyric = draftSettings.desktopLyric;
    const QColor previewBg = withOpacity(lyric.bgColor, lyric.opacityPercent);
    const int lineHeight = lyric.fontSize + lyric.lineSpacing;
    const int visibleLines = lyric.visibleLineCount();

    ui->previewLyric->setStyleSheet(QStringLiteral(
        "color: %1; font-size: %2px; font-weight: 600; background-color: %3;"
        "padding: 8px 20px; border: none; border-radius: 0;"
    ).arg(lyric.textColor.name(QColor::HexRgb),
          QString::number(lyric.fontSize),
          rgbaString(previewBg)));
    ui->previewLyric->setWordWrap(false);
    ui->previewLyric->setTextFormat(Qt::RichText);

    const QStringList allSamples = sampleLyricPreviewLines();
    QStringList previewLines;
    for (int i = 0; i < visibleLines && i < allSamples.size(); ++i) {
        previewLines.append(allSamples.at(i));
    }
    ui->previewLyric->setText(buildLyricDisplayHtml(lyric, previewLines));
    ui->previewLyric->setMinimumHeight(lineHeight * visibleLines + 16);
}

void SettingsPage::updateReadingPreview()
{
    if (readingPreviewBrowser == nullptr) {
        return;
    }

    applyReadingTypographyToBrowser(readingPreviewBrowser,
                                    draftSettings.reading,
                                    false,
                                    readingPreviewSampleText());
}

void SettingsPage::setupWheelGuards()
{
    const QList<QWidget *> numericWidgets = {
        ui->opacitySlider,
        ui->fontSizeSlider,
        ui->lineSpaceSlider,
        ui->readFontSizeSpin,
        ui->lineHeightSpin,
        ui->paraSpaceSpin,
        ui->displayModeCombo,
        ui->pageWidthCombo,
        ui->themeCombo,
        ui->fontComboBox,
        dualLineLayoutCombo,
        multiLineCountSpin,
    };

    for (QWidget *widget : numericWidgets) {
        if (widget != nullptr) {
            widget->installEventFilter(this);
            widget->setFocusPolicy(Qt::StrongFocus);
        }
    }

    ui->fontSizeSlider->setMaximum(30);
    ui->readFontSizeSpin->setMaximum(30);
}

bool SettingsPage::eventFilter(QObject *watched, QEvent *event)
{
    if (event->type() == QEvent::Wheel) {
        if (qobject_cast<QAbstractSpinBox *>(watched)
            || qobject_cast<QSlider *>(watched)
            || qobject_cast<QComboBox *>(watched)) {
            // 禁止滚轮改数值，滚动交给设置内容区
            if (contentScrollArea != nullptr && contentScrollArea->verticalScrollBar() != nullptr) {
                auto *wheelEvent = static_cast<QWheelEvent *>(event);
                QScrollBar *bar = contentScrollArea->verticalScrollBar();
                bar->setValue(bar->value() - wheelEvent->angleDelta().y());
            }
            return true;
        }
    }

    if (watched == readingPreviewBrowser && event->type() == QEvent::Resize) {
        if (readingPreviewBrowser->document() != nullptr && readingPreviewBrowser->viewport() != nullptr) {
            applyReadingPageWidth(readingPreviewBrowser->document(),
                                  draftSettings.reading,
                                  readingPreviewBrowser->viewport()->width(),
                                  readingPreviewBrowser->viewport()->height());
            readingPreviewBrowser->update();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void SettingsPage::updateShortcutPreview()
{
    readShortcutsFromUi();

    if (shortcutPreviewLabel != nullptr) {
        const ShortcutSettings &shortcuts = draftSettings.shortcuts;
        shortcutPreviewLabel->setText(tr(
            "【桌面歌词 · 全局】\n"
            "显示/隐藏：%1\n"
            "下一段：%2\n"
            "上一段：%3\n"
            "自动滚动：%4\n\n"
            "【阅读器 · 仅聚焦时】\n"
            "上一页：← ↑  /  下一页：→ ↓ 空格\n"
            "（鼠标点入阅读区后生效，无需在此设置）\n\n"
            "修改后请点击右下角“确定”保存。"
        ).arg(shortcuts.toggleLyric.toString(QKeySequence::NativeText),
              shortcuts.nextSlice.toString(QKeySequence::NativeText),
              shortcuts.prevSlice.toString(QKeySequence::NativeText),
              shortcuts.autoScroll.toString(QKeySequence::NativeText)));
    }

    updateShortcutValidation();
}

void SettingsPage::updateShortcutValidation()
{
    readShortcutsFromUi();
    const ShortcutValidationResult validation = validateShortcuts(draftSettings.shortcuts);
    ui->shortcutConflictLabel->setText(validation.message);
    ui->shortcutConflictLabel->setStyleSheet(validation.hasConflict
        ? QStringLiteral("color: #E07070; font-size: 12px;")
        : QStringLiteral("color: #82C882; font-size: 12px;"));
    ui->saveApplyBtn->setEnabled(validation.canSave);
}

void SettingsPage::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    readShortcutsFromUi();
    updateShortcutValidation();
}

void SettingsPage::updateColorButtons()
{
    ui->textColorBtn->setStyleSheet(QStringLiteral(
        "color: %1; background-color: #262A33; font-weight: bold; border: 1px solid #3A4050;"
    ).arg(draftSettings.desktopLyric.textColor.name(QColor::HexRgb)));

    ui->bgColorBtn->setStyleSheet(QStringLiteral(
        "color: #F5F0E8; background-color: %1; font-weight: bold; border: 1px solid #3A4050;"
    ).arg(draftSettings.desktopLyric.bgColor.name(QColor::HexRgb)));
}

void SettingsPage::pickTextColor()
{
    const QColor picked = QColorDialog::getColor(draftSettings.desktopLyric.textColor, this, tr("选择文字颜色"));
    if (!picked.isValid()) {
        return;
    }
    draftSettings.desktopLyric.textColor = picked;
    updateColorButtons();
    updateLyricPreview();
}

void SettingsPage::pickBgColor()
{
    const QColor picked = QColorDialog::getColor(draftSettings.desktopLyric.bgColor, this, tr("选择背景颜色"));
    if (!picked.isValid()) {
        return;
    }
    draftSettings.desktopLyric.bgColor = picked;
    updateColorButtons();
    updateLyricPreview();
}

void SettingsPage::confirmChanges()
{
    syncUiToDraft();
    readShortcutsFromUi();
    updateShortcutValidation();

    const ShortcutValidationResult validation = validateShortcuts(draftSettings.shortcuts);
    if (!validation.canSave) {
        ui->navMenu->setCurrentRow(2);
        return;
    }

    savedSettings = draftSettings;
    savedSettings.save();
    emit settingsApplied(savedSettings);
    emit requestHomePage();
}

void SettingsPage::cancelChanges()
{
    draftSettings = savedSettings;
    loadDraftToUi();
    emit requestHomePage();
}

void SettingsPage::resetCurrentSection()
{
    switch (ui->navMenu->currentRow()) {
    case 0:
        draftSettings.desktopLyric = DesktopLyricSettings::defaults();
        break;
    case 1:
        draftSettings.reading = ReadingTypographySettings::defaults();
        break;
    case 2:
        draftSettings.shortcuts = ShortcutSettings::defaults();
        break;
    default:
        break;
    }
    loadDraftToUi();
}
