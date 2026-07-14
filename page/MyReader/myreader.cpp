#include "myreader.h"
#include "ui_myreader.h"
#include "../../readingtypographyutils.h"
#include "../../booktextloader.h"
#include "../../apptheme.h"
#include "../../hotkeymanager.h"
#include "../../iconutils.h"

#include <QApplication>
#include <QColor>
#include <QDialog>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFile>
#include <QFileInfo>
#include <QCoreApplication>
#include <QCursor>
#include <QDir>
#include <QGraphicsDropShadowEffect>
#include <QIcon>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QMetaType>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QGuiApplication>
#include <QScrollArea>
#include <QSettings>
#include <QScreen>
#include <QSize>
#include <QTextBrowser>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextImageFormat>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

static QString displayNameFromInternalPath(const QString &internalPath)
{
    const QString storedName = QFileInfo(internalPath).fileName();
    static const QRegularExpression pattern(
        "^[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}_(.+)$");
    const QRegularExpressionMatch match = pattern.match(storedName);
    return match.hasMatch() ? match.captured(1) : storedName;
}

static QIcon loadDesktopLyricIcon(const QString &resourcePath, const QString &fileName)
{
    const QIcon resourceIcon(resourcePath);
    if (!resourceIcon.pixmap(22, 22).isNull()) {
        return resourceIcon;
    }

    const QStringList candidates = {
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("resources/icon/") + fileName),
        QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("../resources/icon/") + fileName),
        QStringLiteral("resources/icon/") + fileName,
    };
    for (const QString &path : candidates) {
        const QIcon fileIcon(path);
        if (!fileIcon.pixmap(22, 22).isNull()) {
            return fileIcon;
        }
    }
    return resourceIcon;
}

static QIcon desktopLyricLockIcon()
{
    return loadDesktopLyricIcon(QStringLiteral(":/icon/rock_white.svg"),
                                QStringLiteral("rock_white.svg"));
}

static QIcon desktopLyricUnlockIcon()
{
    return loadDesktopLyricIcon(QStringLiteral(":/icon/unrock_white.svg"),
                                QStringLiteral("unrock_white.svg"));
}

class ImagePreviewDialog : public QDialog
{
public:
    explicit ImagePreviewDialog(const QPixmap &pixmap, QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setModal(true);
        setAttribute(Qt::WA_DeleteOnClose, true);
        setStyleSheet(QStringLiteral(
            "QDialog { background-color: rgba(12, 14, 18, 230); }"
            "QLabel#hintLabel { color: #B8BDC8; font-size: 12px; }"
            "QScrollArea { background: transparent; border: none; }"
            "QLabel#previewImage { background: transparent; }"));

        QScreen *screen = nullptr;
        if (parent != nullptr) {
            screen = parent->screen();
        }
        if (screen == nullptr) {
            screen = QGuiApplication::primaryScreen();
        }
        const QRect avail = screen != nullptr ? screen->availableGeometry() : QRect(0, 0, 1280, 800);
        const int maxW = qMax(320, int(avail.width() * 0.92));
        const int maxH = qMax(240, int(avail.height() * 0.90));
        resize(maxW, maxH);
        move(avail.center() - QPoint(width() / 2, height() / 2));

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(16, 16, 16, 12);
        root->setSpacing(10);

        auto *hint = new QLabel(tr("点击空白处或按 Esc 关闭 · 滚轮缩放"), this);
        hint->setObjectName(QStringLiteral("hintLabel"));
        hint->setAlignment(Qt::AlignCenter);

        auto *scroll = new QScrollArea(this);
        scroll->setWidgetResizable(true);
        scroll->setAlignment(Qt::AlignCenter);

        m_imageLabel = new QLabel(scroll);
        m_imageLabel->setObjectName(QStringLiteral("previewImage"));
        m_imageLabel->setAlignment(Qt::AlignCenter);
        m_imageLabel->setScaledContents(false);
        scroll->setWidget(m_imageLabel);

        root->addWidget(hint);
        root->addWidget(scroll, 1);

        m_source = pixmap;
        m_scale = 1.0;
        const QSize fitSize = m_source.size().scaled(maxW - 48, maxH - 64, Qt::KeepAspectRatio);
        if (m_source.width() > 0) {
            m_scale = qreal(fitSize.width()) / qreal(m_source.width());
        }
        refreshPixmap();
    }

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton) {
            accept();
            return;
        }
        QDialog::mousePressEvent(event);
    }

    void keyPressEvent(QKeyEvent *event) override
    {
        if (event->key() == Qt::Key_Escape) {
            accept();
            return;
        }
        QDialog::keyPressEvent(event);
    }

    void wheelEvent(QWheelEvent *event) override
    {
        const qreal factor = event->angleDelta().y() > 0 ? 1.15 : (1.0 / 1.15);
        m_scale = qBound(0.2, m_scale * factor, 6.0);
        refreshPixmap();
        event->accept();
    }

private:
    void refreshPixmap()
    {
        if (m_source.isNull()) {
            return;
        }
        const QSize target(
            qMax(1, qRound(m_source.width() * m_scale)),
            qMax(1, qRound(m_source.height() * m_scale)));
        m_imageLabel->setPixmap(m_source.scaled(target, Qt::KeepAspectRatio, Qt::SmoothTransformation));
        m_imageLabel->resize(target);
    }

    QLabel *m_imageLabel = nullptr;
    QPixmap m_source;
    qreal m_scale = 1.0;
};

#ifdef Q_OS_WIN
#include <windows.h>

void DesktopLyricWindow::applyNativePassThrough(bool enabled)
{
    passThroughEnabled_ = enabled;

    if (!internalWinId()) {
        return;
    }

    HWND hwnd = reinterpret_cast<HWND>(winId());
    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    if (enabled) {
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle | WS_EX_TRANSPARENT);
    } else {
        SetWindowLong(hwnd, GWL_EXSTYLE, exStyle & ~WS_EX_TRANSPARENT);
    }
}
#else
void DesktopLyricWindow::applyNativePassThrough(bool enabled)
{
    passThroughEnabled_ = enabled;
    setAttribute(Qt::WA_TransparentForMouseEvents, enabled);
}
#endif

MyReader::MyReader(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::MyReader)
    , desktopLyricWindow(new DesktopLyricWindow(nullptr))
    , desktopLyricUnlockWindow(new QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint))
    , desktopLyricCloseWindow(new QWidget(nullptr, Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint))
    , desktopLyricPanel(new QWidget(desktopLyricWindow))
    , desktopLyricLabel(new QLabel(desktopLyricPanel))
    , desktopLyricLockButton(new QPushButton(desktopLyricPanel))
    , desktopLyricCloseButton(new QPushButton(desktopLyricPanel))
    , desktopLyricLocked(false)
    , desktopLyricHovered(false)
    , desktopLyricDragging(false)
    , currentLyricSliceIndex(0)
    , autoScrollEnabled(false)
{
    ui->setupUi(this);
    ui->topBar->setStyleSheet(AppTheme::readerShellBarStylesheet(1));
    ui->bottomBar->setStyleSheet(AppTheme::readerShellBarStylesheet(1));

    connect(&HotkeyManager::instance(), &HotkeyManager::hotkeyTriggered,
            this, &MyReader::handleGlobalHotkey);
    connect(ui->backButton, &QPushButton::clicked, this, [this]() {
        saveReadingProgress();
        emit requestHomePage();
    });
    applyBackButtonIcon();
    connect(ui->desktopLyricButton, &QPushButton::toggled, this, [this](bool checked) {
        if (checked) {
            if (!appSettings.desktopLyric.enabled) {
                ui->desktopLyricButton->setChecked(false);
                return;
            }
            updateDesktopLyricText();
            restoreDesktopLyricPosition();
            desktopLyricWindow->show();
            applyMousePassThrough();
            updateDesktopLyricChrome();
        } else {
            saveDesktopLyricPosition();
            desktopLyricWindow->hide();
            desktopLyricUnlockWindow->hide();
            desktopLyricCloseWindow->hide();
        }
    });
    connect(ui->textBrowser, &QTextBrowser::textChanged, this, [this]() {
        const int previousIndex = currentLyricSliceIndex;
        rebuildLyricSlices();
        setCurrentLyricSlice(previousIndex);
    });
    ui->textBrowser->setOpenLinks(false);
    ui->textBrowser->viewport()->setMouseTracking(true);
    ui->textBrowser->viewport()->installEventFilter(this);

    desktopLyricUnlockWindow->setAttribute(Qt::WA_TranslucentBackground);
    desktopLyricUnlockWindow->setAttribute(Qt::WA_ShowWithoutActivating);
    desktopLyricUnlockWindow->setFixedSize(24, 24);
    desktopLyricUnlockWindow->hide();

    desktopLyricCloseWindow->setAttribute(Qt::WA_TranslucentBackground);
    desktopLyricCloseWindow->setAttribute(Qt::WA_ShowWithoutActivating);
    desktopLyricCloseWindow->setFixedSize(24, 24);
    desktopLyricCloseWindow->hide();

    auto *unlockLayout = new QVBoxLayout(desktopLyricUnlockWindow);
    unlockLayout->setContentsMargins(0, 0, 0, 0);
    unlockLayout->setSpacing(0);

    auto *closeWindowLayout = new QVBoxLayout(desktopLyricCloseWindow);
    closeWindowLayout->setContentsMargins(0, 0, 0, 0);
    closeWindowLayout->setSpacing(0);

    desktopLyricWindow->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    desktopLyricWindow->setAttribute(Qt::WA_TranslucentBackground);
    desktopLyricWindow->setAttribute(Qt::WA_ShowWithoutActivating);
    desktopLyricWindow->setMouseTracking(true);
    desktopLyricWindow->setFixedSize(600, 96);

    auto *windowLayout = new QVBoxLayout(desktopLyricWindow);
    windowLayout->setContentsMargins(0, 0, 0, 0);
    windowLayout->setSpacing(0);
    windowLayout->addWidget(desktopLyricPanel);

    auto *panelLayout = new QVBoxLayout(desktopLyricPanel);
    panelLayout->setContentsMargins(24, 16, 24, 16);
    panelLayout->setSpacing(0);
    panelLayout->addStretch();
    panelLayout->addWidget(desktopLyricLabel);
    panelLayout->addStretch();

    desktopLyricLabel->setAlignment(Qt::AlignCenter);
    desktopLyricLabel->setWordWrap(false);
    desktopLyricLabel->setTextFormat(Qt::RichText);
    desktopLyricLabel->setMinimumHeight(48);
    desktopLyricLabel->setText(tr("桌面歌词"));

    auto *textShadow = new QGraphicsDropShadowEffect(desktopLyricLabel);
    textShadow->setBlurRadius(12);
    textShadow->setColor(QColor(0, 0, 0, 200));
    textShadow->setOffset(0, 2);
    desktopLyricLabel->setGraphicsEffect(textShadow);

    desktopLyricLockButton->setCursor(Qt::PointingHandCursor);
    desktopLyricLockButton->setFixedSize(24, 24);
    desktopLyricLockButton->setFocusPolicy(Qt::NoFocus);
    desktopLyricLockButton->setIconSize(QSize(16, 16));
    desktopLyricLockButton->setIcon(desktopLyricUnlockIcon());
    desktopLyricLockButton->hide();

    desktopLyricCloseButton->setCursor(Qt::PointingHandCursor);
    desktopLyricCloseButton->setFixedSize(24, 24);
    desktopLyricCloseButton->setFocusPolicy(Qt::NoFocus);
    desktopLyricCloseButton->setIconSize(QSize(12, 12));
    desktopLyricCloseButton->setToolTip(tr("关闭桌面歌词"));
    desktopLyricCloseButton->hide();

    connect(desktopLyricLockButton, &QPushButton::clicked, this, [this]() {
        if (desktopLyricLocked) {
            setDesktopLyricLocked(false);
            if (desktopLyricWindow->frameGeometry().contains(QCursor::pos())) {
                setDesktopLyricHovered(true);
            }
        } else {
            setDesktopLyricLocked(true);
        }
    });
    connect(desktopLyricCloseButton, &QPushButton::clicked, this, [this]() {
        ui->desktopLyricButton->setChecked(false);
    });

    desktopLyricWindow->installEventFilter(this);
    desktopLyricPanel->installEventFilter(this);
    desktopLyricLabel->installEventFilter(this);
    desktopLyricLockButton->installEventFilter(this);
    desktopLyricCloseButton->installEventFilter(this);

    setDesktopLyricLocked(false);
    setDesktopLyricHovered(false);
    applyAppSettings(AppSettings::load());
}

MyReader::~MyReader()
{
    saveDesktopLyricPosition();
    saveReadingProgress();
    delete desktopLyricCloseWindow;
    delete desktopLyricUnlockWindow;
    delete desktopLyricWindow;
    delete ui;
}

void MyReader::openBook(const QString &bookPath)
{
    saveReadingProgress();

    const BookTextLoadResult loaded = loadBookText(bookPath);
    if (!loaded.ok) {
        ui->bookTitleLabel->setText(tr("打开失败"));
        applyReadingTypographyToBrowser(ui->textBrowser,
                                        appSettings.reading,
                                        false,
                                        loaded.errorMessage.isEmpty()
                                            ? tr("无法读取文件：%1").arg(bookPath)
                                            : loaded.errorMessage);
        return;
    }

    currentBookPath = bookPath;

    ui->bookTitleLabel->setText(displayNameFromInternalPath(bookPath));
    if (!loaded.html.isEmpty()) {
        applyReadingHtmlToBrowser(ui->textBrowser,
                                  appSettings.reading,
                                  loaded.html,
                                  QFileInfo(bookPath).absolutePath(),
                                  false);
    } else {
        applyReadingTypographyToBrowser(ui->textBrowser, appSettings.reading, false, loaded.text);
    }
    rebuildLyricSlices();

    const int savedIndex = loadReadingProgress(bookPath);
    if (savedIndex > 0 && savedIndex < lyricSlices.size()) {
        currentLyricSliceIndex = savedIndex;
    }

    updateDesktopLyricText();
    updateProgressDisplay();
}

void MyReader::toggleDesktopLyric()
{
    if (!appSettings.desktopLyric.enabled) {
        return;
    }
    ui->desktopLyricButton->setChecked(!ui->desktopLyricButton->isChecked());
}

void MyReader::updateDesktopLyricText()
{
    desktopLyricLabel->setText(buildLyricDisplayHtml());
}

QStringList MyReader::visibleLyricLines() const
{
    QStringList lines;
    if (lyricSlices.isEmpty()) {
        lines.append(tr("暂无文本内容"));
        return lines;
    }

    const int lineCount = appSettings.desktopLyric.visibleLineCount();
    for (int i = 0; i < lineCount; ++i) {
        const int index = currentLyricSliceIndex + i;
        if (index >= lyricSlices.size()) {
            break;
        }
        lines.append(lyricSlices.at(index));
    }
    return lines;
}

QString MyReader::buildLyricDisplayHtml() const
{
    return ::buildLyricDisplayHtml(appSettings.desktopLyric, visibleLyricLines());
}

void MyReader::applyAppSettings(const AppSettings &settings)
{
    appSettings = settings;

    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    Qt::WindowFlags flags = Qt::Tool | Qt::FramelessWindowHint;
    if (lyric.alwaysOnTop) {
        flags |= Qt::WindowStaysOnTopHint;
    }

    const bool wasVisible = desktopLyricWindow->isVisible();
    desktopLyricWindow->setWindowFlags(flags);
    desktopLyricUnlockWindow->setWindowFlags(flags);
    desktopLyricCloseWindow->setWindowFlags(flags);
    const int lines = lyric.visibleLineCount();
    const int lineHeight = lyric.fontSize + lyric.lineSpacing;
    desktopLyricWindow->setFixedSize(600, 32 + lines * lineHeight);

    applyDesktopLyricStyle();
    applyDesktopLyricChromeButtonStyle();
    applyBackButtonIcon();
    applyReadingTypography();
    applyMousePassThrough();
    if (!ui->textBrowser->toPlainText().isEmpty()) {
        const int previousIndex = currentLyricSliceIndex;
        rebuildLyricSlices();
        setCurrentLyricSlice(previousIndex);
    } else {
        updateDesktopLyricText();
    }
    updateDesktopLyricChrome();

    if (wasVisible) {
        restoreDesktopLyricPosition();
        desktopLyricWindow->show();
        applyMousePassThrough();
    }

    syncDesktopLyricChromeButtons();

    if (!lyric.enabled && ui->desktopLyricButton->isChecked()) {
        ui->desktopLyricButton->setChecked(false);
        saveDesktopLyricPosition();
        desktopLyricWindow->hide();
        desktopLyricUnlockWindow->hide();
        desktopLyricCloseWindow->hide();
    }
}

void MyReader::applyBackButtonIcon()
{
    const AppShellColors colors = AppTheme::appShellColors(appSettings.reading.themeMode);
    ui->backButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/return.svg"), QStringLiteral("return.svg"), 16, colors.accent));
    ui->backButton->setIconSize(QSize(16, 16));
}

void MyReader::applyDesktopLyricStyle()
{
    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    const int lineHeight = lyric.fontSize + lyric.lineSpacing;
    desktopLyricLabel->setStyleSheet(QStringLiteral(
        "color: %1;"
        "font-size: %2px;"
        "font-weight: 600;"
        "background: transparent;"
        "padding: 0 32px;"
        "font-family: 'Microsoft YaHei', 'Segoe UI', sans-serif;"
    ).arg(lyric.textColor.name(QColor::HexRgb),
          QString::number(lyric.fontSize)));
    desktopLyricLabel->setMinimumHeight(lineHeight * lyric.visibleLineCount());
}

void MyReader::applyDesktopLyricChromeButtonStyle()
{
    const AppShellColors shell = AppTheme::appShellColors(appSettings.reading.themeMode);
    const QString buttonStyle = QStringLiteral(
        "QPushButton {"
        "  background-color: %1;"
        "  border: 1px solid %2;"
        "  border-radius: 12px;"
        "}"
        "QPushButton:hover {"
        "  background-color: %3;"
        "  border-color: %4;"
        "}"
    ).arg(shell.lockButtonBg, shell.lockButtonBorder, shell.cardHover, shell.accent);

    desktopLyricLockButton->setStyleSheet(buttonStyle);
    desktopLyricCloseButton->setStyleSheet(buttonStyle);
    desktopLyricCloseButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/close.svg"), QStringLiteral("close.svg"), 12, shell.accent));
}

void MyReader::applyReadingTypography()
{
    const ReadingThemeColors colors = readingThemeColors(appSettings.reading);
    const int themeMode = appSettings.reading.themeMode;
    const AppShellColors shell = AppTheme::appShellColors(themeMode);
    const QString shellStyle = AppTheme::readerShellBarStylesheet(themeMode);

    setStyleSheet(QStringLiteral("QWidget#MyReader { background-color: %1; }").arg(shell.window));
    ui->topBar->setStyleSheet(shellStyle);
    ui->bottomBar->setStyleSheet(shellStyle);
    ui->contentArea->setStyleSheet(QStringLiteral("background-color: %1;").arg(colors.background));

    if (!currentBookPath.isEmpty()
        && currentBookPath.endsWith(QStringLiteral(".html"), Qt::CaseInsensitive)) {
        const BookTextLoadResult loaded = loadBookText(currentBookPath);
        if (loaded.ok && !loaded.html.isEmpty()) {
            applyReadingHtmlToBrowser(ui->textBrowser,
                                      appSettings.reading,
                                      loaded.html,
                                      QFileInfo(currentBookPath).absolutePath(),
                                      false);
            return;
        }
    }

    applyReadingTypographyToBrowser(ui->textBrowser, appSettings.reading, false);
}

void MyReader::applyReadingFormatToDocument()
{
    applyReadingTypographyToBrowser(ui->textBrowser, appSettings.reading, false);
}

void MyReader::applyReadingPageWidth()
{
    if (ui->textBrowser->viewport() == nullptr) {
        return;
    }
    ::applyReadingPageWidth(ui->textBrowser->document(),
                            appSettings.reading,
                            ui->textBrowser->viewport()->width(),
                            ui->textBrowser->viewport()->height());
    ui->textBrowser->update();
}

QPixmap MyReader::loadReadingImagePixmap(const QTextImageFormat &imageFormat) const
{
    QTextDocument *doc = ui->textBrowser->document();
    if (doc == nullptr) {
        return {};
    }

    const QUrl nameUrl(imageFormat.name());
    const QVariant resource = doc->resource(QTextDocument::ImageResource, nameUrl);
    if (resource.canConvert<QPixmap>()) {
        return resource.value<QPixmap>();
    }
    if (resource.canConvert<QImage>()) {
        return QPixmap::fromImage(resource.value<QImage>());
    }
    if (resource.metaType().id() == QMetaType::QByteArray) {
        QPixmap pixmap;
        pixmap.loadFromData(resource.toByteArray());
        if (!pixmap.isNull()) {
            return pixmap;
        }
    }

    QUrl resolved = doc->baseUrl().resolved(nameUrl);
    if (resolved.isLocalFile()) {
        QPixmap pixmap(resolved.toLocalFile());
        if (!pixmap.isNull()) {
            return pixmap;
        }
    }

    if (QFileInfo::exists(imageFormat.name())) {
        return QPixmap(imageFormat.name());
    }
    return {};
}

void MyReader::showImagePreview(const QTextImageFormat &imageFormat)
{
    const QPixmap pixmap = loadReadingImagePixmap(imageFormat);
    if (pixmap.isNull()) {
        return;
    }
    auto *dialog = new ImagePreviewDialog(pixmap, window());
    dialog->exec();
}

bool MyReader::tryHandleReadingImageClick(const QPoint &viewportPos)
{
    QTextCursor cursor = ui->textBrowser->cursorForPosition(viewportPos);
    QTextCharFormat format = cursor.charFormat();
    if (!format.isImageFormat() && cursor.position() > 0) {
        QTextCursor left = cursor;
        left.setPosition(cursor.position() - 1);
        format = left.charFormat();
    }
    if (!format.isImageFormat()) {
        return false;
    }
    showImagePreview(format.toImageFormat());
    return true;
}

void MyReader::updateReadingImageHoverCursor(const QPoint &viewportPos)
{
    QTextCursor cursor = ui->textBrowser->cursorForPosition(viewportPos);
    QTextCharFormat format = cursor.charFormat();
    if (!format.isImageFormat() && cursor.position() > 0) {
        QTextCursor left = cursor;
        left.setPosition(cursor.position() - 1);
        format = left.charFormat();
    }
    ui->textBrowser->viewport()->setCursor(
        format.isImageFormat() ? Qt::PointingHandCursor : Qt::IBeamCursor);
}

void MyReader::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    applyReadingPageWidth();
}

void MyReader::applyMousePassThrough()
{
    const bool passThrough =
        appSettings.desktopLyric.mousePassThrough && desktopLyricLocked;

    if (desktopLyricWindow->isVisible()) {
        desktopLyricWindow->winId();
    }
    desktopLyricWindow->applyNativePassThrough(passThrough);

#ifndef Q_OS_WIN
    desktopLyricPanel->setAttribute(Qt::WA_TransparentForMouseEvents, passThrough);
    desktopLyricLabel->setAttribute(Qt::WA_TransparentForMouseEvents, passThrough);
#endif

    syncDesktopLyricChromeButtons();
}

void MyReader::syncDesktopLyricChromeButtons()
{
    if (!desktopLyricUnlockWindow || !desktopLyricCloseWindow
        || !desktopLyricWindow || !desktopLyricLockButton || !desktopLyricCloseButton) {
        return;
    }

    if (!desktopLyricWindow->isVisible()) {
        desktopLyricLockButton->hide();
        desktopLyricCloseButton->hide();
        desktopLyricUnlockWindow->hide();
        desktopLyricCloseWindow->hide();
        return;
    }

    const bool passThroughActive =
        appSettings.desktopLyric.mousePassThrough && desktopLyricLocked;
    const bool showLockButton = desktopLyricHovered || passThroughActive;
    // 锁定时只保留解锁按钮，关闭按钮隐藏
    const bool showCloseButton = desktopLyricHovered && !desktopLyricLocked;

    if (!showLockButton && !showCloseButton) {
        desktopLyricLockButton->hide();
        desktopLyricCloseButton->hide();
        desktopLyricUnlockWindow->hide();
        desktopLyricCloseWindow->hide();
        return;
    }

    const bool useSeparateWindow = passThroughActive;

    QWidget *lockParent = useSeparateWindow ? desktopLyricUnlockWindow : desktopLyricPanel;
    if (desktopLyricLockButton->parentWidget() != lockParent) {
        desktopLyricLockButton->setParent(lockParent);
    }

    if (desktopLyricCloseButton->parentWidget() != desktopLyricPanel) {
        desktopLyricCloseButton->setParent(desktopLyricPanel);
    }

    if (showLockButton) {
        desktopLyricLockButton->show();
        desktopLyricLockButton->raise();
    } else {
        desktopLyricLockButton->hide();
    }

    if (showCloseButton) {
        desktopLyricCloseButton->show();
        desktopLyricCloseButton->raise();
    } else {
        desktopLyricCloseButton->hide();
        desktopLyricCloseWindow->hide();
    }

    if (useSeparateWindow && showLockButton) {
        desktopLyricUnlockWindow->show();
        desktopLyricUnlockWindow->raise();
    } else {
        desktopLyricUnlockWindow->hide();
    }
    desktopLyricCloseWindow->hide();

    repositionDesktopLyricChromeButtons();
}

void MyReader::updateProgressDisplay()
{
    const int total = lyricSlices.size();
    const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
    const int currentPage = total > 0 ? (currentLyricSliceIndex / step) + 1 : 0;
    const int totalPages = total > 0 ? (total + step - 1) / step : 0;
    const int percent = totalPages > 0 ? (currentPage * 100 / totalPages) : 0;

    ui->progressLabel->setText(tr("%1 / %2 页 (%3%)").arg(currentPage).arg(totalPages).arg(percent));
    ui->readingProgressBar->setMaximum(qMax(1, totalPages));
    ui->readingProgressBar->setValue(currentPage);

    const QStringList lines = visibleLyricLines();
    if (!lines.isEmpty()) {
        const QString preview = lines.first().left(20)
            + (lines.first().size() > 20 ? QStringLiteral("…") : QString());
        ui->chapterLabel->setText(preview);
    }
}

void MyReader::saveReadingProgress()
{
    if (currentBookPath.isEmpty()) {
        return;
    }
    QSettings settings;
    settings.setValue("reading/progress/" + currentBookPath, currentLyricSliceIndex);
}

int MyReader::loadReadingProgress(const QString &bookPath) const
{
    QSettings settings;
    return settings.value("reading/progress/" + bookPath, 0).toInt();
}

bool MyReader::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == ui->textBrowser->viewport()) {
        if (event->type() == QEvent::MouseButtonRelease) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton
                && tryHandleReadingImageClick(mouseEvent->pos())) {
                return true;
            }
        } else if (event->type() == QEvent::MouseMove) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            updateReadingImageHoverCursor(mouseEvent->pos());
        }
        return false;
    }

    if (watched == desktopLyricLockButton || watched == desktopLyricCloseButton) {
        if (event->type() == QEvent::Enter) {
            setDesktopLyricHovered(true);
        } else if (event->type() == QEvent::Leave) {
            if (!desktopLyricWindow->frameGeometry().contains(QCursor::pos())) {
                setDesktopLyricHovered(false);
            }
        }
        return false;
    }

    const bool lyricSurface =
        watched == desktopLyricWindow
        || watched == desktopLyricPanel
        || watched == desktopLyricLabel;

    if (!lyricSurface) {
        return QWidget::eventFilter(watched, event);
    }

    if (event->type() == QEvent::WindowDeactivate) {
        setDesktopLyricHovered(false);
        return false;
    }

    if (event->type() == QEvent::Enter) {
        setDesktopLyricHovered(true);
        return false;
    }

    if (event->type() == QEvent::Leave) {
        const QPoint cursorPos = QCursor::pos();
        if (desktopLyricWindow->frameGeometry().contains(cursorPos)) {
            return false;
        }
        if (desktopLyricUnlockWindow->isVisible()
            && desktopLyricUnlockWindow->frameGeometry().contains(cursorPos)) {
            return false;
        }
        if (desktopLyricCloseWindow->isVisible()
            && desktopLyricCloseWindow->frameGeometry().contains(cursorPos)) {
            return false;
        }
        setDesktopLyricHovered(false);
        return false;
    }

    if (event->type() == QEvent::Resize && watched == desktopLyricPanel) {
        repositionDesktopLyricChromeButtons();
        if (!ui->textBrowser->toPlainText().isEmpty()) {
            const int previousIndex = currentLyricSliceIndex;
            rebuildLyricSlices();
            setCurrentLyricSlice(previousIndex);
        }
        return false;
    }

    if (event->type() == QEvent::MouseButtonPress) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (!desktopLyricLocked && mouseEvent->button() == Qt::LeftButton) {
            desktopLyricDragging = true;
            desktopLyricDragOffset =
                mouseEvent->globalPosition().toPoint() - desktopLyricWindow->frameGeometry().topLeft();
            return true;
        }
    }

    if (event->type() == QEvent::MouseMove) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (desktopLyricDragging && !desktopLyricLocked) {
            desktopLyricWindow->move(mouseEvent->globalPosition().toPoint() - desktopLyricDragOffset);
            repositionDesktopLyricChromeButtons();
            return true;
        }
    }

    if (event->type() == QEvent::MouseButtonRelease) {
        if (desktopLyricDragging) {
            desktopLyricDragging = false;
            saveDesktopLyricPosition();
            return true;
        }
    }

    return QWidget::eventFilter(watched, event);
}

void MyReader::setDesktopLyricHovered(bool hovered)
{
    if (desktopLyricHovered == hovered) {
        return;
    }
    desktopLyricHovered = hovered;
    updateDesktopLyricChrome();
}

void MyReader::setDesktopLyricLocked(bool locked)
{
    if (desktopLyricLocked == locked) {
        return;
    }
    desktopLyricLocked = locked;
    desktopLyricDragging = false;
    applyMousePassThrough();
    updateDesktopLyricChrome();
}

void MyReader::updateDesktopLyricChrome()
{
    if (desktopLyricLocked) {
        desktopLyricPanel->setStyleSheet(QStringLiteral("background-color: transparent;"));
        desktopLyricLockButton->setIcon(desktopLyricLockIcon());
        desktopLyricLockButton->setToolTip(tr("点击解锁"));
    } else {
        desktopLyricLockButton->setIcon(desktopLyricUnlockIcon());
        desktopLyricLockButton->setToolTip(tr("点击锁定位置"));
        if (desktopLyricHovered) {
            QColor bg = appSettings.desktopLyric.bgColor;
            bg.setAlpha(appSettings.desktopLyric.opacityPercent * 255 / 100);
            desktopLyricPanel->setStyleSheet(QStringLiteral("background-color: rgba(%1, %2, %3, %4);")
                .arg(bg.red())
                .arg(bg.green())
                .arg(bg.blue())
                .arg(bg.alpha()));
        } else {
            desktopLyricPanel->setStyleSheet(QStringLiteral("background-color: transparent;"));
        }
    }

    syncDesktopLyricChromeButtons();
}

void MyReader::repositionDesktopLyricChromeButtons()
{
    if (!desktopLyricLockButton || !desktopLyricCloseButton
        || !desktopLyricUnlockWindow || !desktopLyricCloseWindow || !desktopLyricWindow) {
        return;
    }

    const int margin = 8;
    if (desktopLyricCloseButton->parentWidget() == desktopLyricPanel) {
        desktopLyricCloseButton->move(margin, margin);
        desktopLyricCloseButton->raise();
    }
    if (desktopLyricLockButton->parentWidget() == desktopLyricPanel) {
        desktopLyricLockButton->move(
            qMax(0, desktopLyricPanel->width() - desktopLyricLockButton->width() - margin),
            margin);
        desktopLyricLockButton->raise();
    }

    const QRect frame = desktopLyricWindow->frameGeometry();
    const int floatMargin = 6;
    if (desktopLyricCloseButton->parentWidget() == desktopLyricCloseWindow) {
        desktopLyricCloseButton->move(0, 0);
        desktopLyricCloseWindow->move(frame.left() + floatMargin, frame.top() + floatMargin);
        desktopLyricCloseWindow->raise();
    }
    if (desktopLyricLockButton->parentWidget() == desktopLyricUnlockWindow) {
        desktopLyricLockButton->move(0, 0);
        desktopLyricUnlockWindow->move(
            frame.right() - desktopLyricUnlockWindow->width() - floatMargin,
            frame.top() + floatMargin);
        desktopLyricUnlockWindow->raise();
    }
}

void MyReader::saveDesktopLyricPosition()
{
    if (desktopLyricWindow == nullptr) {
        return;
    }

    const QPoint pos = desktopLyricWindow->pos();
    appSettings.desktopLyric.posX = pos.x();
    appSettings.desktopLyric.posY = pos.y();

    QSettings settings;
    settings.beginGroup(QStringLiteral("desktopLyric"));
    settings.setValue(QStringLiteral("posX"), pos.x());
    settings.setValue(QStringLiteral("posY"), pos.y());
    settings.endGroup();
}

void MyReader::restoreDesktopLyricPosition()
{
    if (desktopLyricWindow == nullptr) {
        return;
    }

    QPoint pos(appSettings.desktopLyric.posX, appSettings.desktopLyric.posY);
    const QSize size = desktopLyricWindow->size();

    // 确保落在某块屏幕的可见区域内
    const QList<QScreen *> screens = QGuiApplication::screens();
    bool onScreen = false;
    for (QScreen *screen : screens) {
        if (screen == nullptr) {
            continue;
        }
        const QRect available = screen->availableGeometry();
        const QRect windowRect(pos, size);
        if (available.intersects(windowRect.adjusted(20, 20, -20, -20))) {
            onScreen = true;
            break;
        }
    }

    if (!onScreen) {
        QScreen *primary = QGuiApplication::primaryScreen();
        if (primary != nullptr) {
            const QRect available = primary->availableGeometry();
            pos.setX(available.x() + qMax(0, (available.width() - size.width()) / 2));
            pos.setY(available.y() + qMax(40, available.height() / 8));
        } else {
            pos = QPoint(260, 80);
        }
    }

    desktopLyricWindow->move(pos);
    appSettings.desktopLyric.posX = pos.x();
    appSettings.desktopLyric.posY = pos.y();
}

void MyReader::rebuildLyricSlices()
{
    lyricSlices.clear();

    const QString content = ui->textBrowser->toPlainText();
    const QStringList lines = content.split('\n');

    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    QFont font(QStringLiteral("Microsoft YaHei"), lyric.fontSize);
    font.setWeight(QFont::DemiBold);
    const QFontMetrics metrics(font);
    const int maxWidth = lyricLineAvailableWidth();

    for (const QString &line : lines) {
        const QString trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }

        int start = 0;
        while (start < trimmed.size()) {
            const int charCount = fitCharsForWidth(metrics, trimmed, start);
            const QString slice = trimmed.mid(start, charCount);
            if (!slice.isEmpty()) {
                lyricSlices.append(slice);
            }
            start += charCount;
        }
    }

    if (lyricSlices.isEmpty()) {
        lyricSlices.append(tr("暂无文本内容"));
    }
}

int MyReader::lyricLineAvailableWidth() const
{
    int availableWidth = desktopLyricLabel->width();
    if (availableWidth <= 0 && desktopLyricPanel != nullptr) {
        availableWidth = desktopLyricPanel->width() - 64;
    }
    if (availableWidth <= 0) {
        availableWidth = desktopLyricWindow->width() - 112;
    }
    return qMax(120, availableWidth);
}

int MyReader::fitCharsForWidth(const QFontMetrics &metrics, const QString &text, int start) const
{
    const int maxWidth = lyricLineAvailableWidth();
    int width = 0;
    int count = 0;

    while (start + count < text.size()) {
        const int charWidth = metrics.horizontalAdvance(text.at(start + count));
        if (width + charWidth > maxWidth && count > 0) {
            break;
        }
        width += charWidth;
        ++count;
    }

    return qMax(1, count);
}

void MyReader::showNextLyricSlice()
{
    if (lyricSlices.isEmpty()) {
        return;
    }

    const int count = lyricSlices.size();
    const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
    const int maxStart = qMax(0, ((count - 1) / step) * step);
    const int nextIndex = currentLyricSliceIndex + step;
    if (nextIndex > maxStart) {
        return;
    }
    setCurrentLyricSlice(nextIndex);
}

void MyReader::showPreviousLyricSlice()
{
    if (lyricSlices.isEmpty()) {
        return;
    }

    const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
    const int previousIndex = currentLyricSliceIndex - step;
    if (previousIndex < 0) {
        return;
    }
    setCurrentLyricSlice(previousIndex);
}

void MyReader::setCurrentLyricSlice(int index)
{
    if (lyricSlices.isEmpty()) {
        return;
    }

    const int count = lyricSlices.size();
    const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
    const int maxStart = qMax(0, ((count - 1) / step) * step);
    index = qBound(0, index, maxStart);

    if (currentLyricSliceIndex == index) {
        return;
    }

    currentLyricSliceIndex = index;
    updateDesktopLyricText();
    updateProgressDisplay();
    saveReadingProgress();
}

void MyReader::toggleAutoScroll()
{
    autoScrollEnabled = !autoScrollEnabled;
    if (autoScrollEnabled) {
        showNextLyricSlice();
    }
}

void MyReader::handleGlobalHotkey(HotkeyAction action)
{
    switch (action) {
    case HotkeyAction::ToggleLyric:
        toggleDesktopLyric();
        break;
    case HotkeyAction::NextSlice:
        showNextLyricSlice();
        break;
    case HotkeyAction::PrevSlice:
        showPreviousLyricSlice();
        break;
    case HotkeyAction::AutoScroll:
        toggleAutoScroll();
        break;
    default:
        break;
    }
}
