#include "myreader.h"
#include "ui_myreader.h"
#include "../../readingtypographyutils.h"
#include "../../booktextloader.h"
#include "../../apptheme.h"
#include "../../hotkeymanager.h"
#include "../../iconutils.h"

#include <QApplication>
#include <QAction>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QCoreApplication>
#include <QCursor>
#include <QDir>
#include <QGraphicsDropShadowEffect>
#include <QHBoxLayout>
#include <QIcon>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMetaType>
#include <QMouseEvent>
#include <QPixmap>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QGuiApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <QSettings>
#include <QSize>
#include <QSizePolicy>
#include <QScreen>
#include <QSlider>
#include <QSpinBox>
#include <QTextBlockFormat>
#include <QTextBrowser>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextImageFormat>
#include <QTextLayout>
#include <QTextLine>
#include <QTextOption>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>
#include <QWheelEvent>
#include <QtConcurrent>
#include <QtMath>
#include <algorithm>
#include <climits>
#include <utility>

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

static QString normalizeBookNewlines(QString text)
{
    text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    return text;
}

/** 文档光标位置 → 与 toPlainText()/bookPlainText 一致的字符偏移（本页内）。 */
static int plainOffsetFromDocumentPos(QTextDocument *doc, int docPos)
{
    if (doc == nullptr || docPos <= 0) {
        return 0;
    }
    QTextCursor cursor(doc);
    const int endPos = qMin(docPos, qMax(0, doc->characterCount() - 1));
    cursor.setPosition(0);
    cursor.setPosition(endPos, QTextCursor::KeepAnchor);
    QString text = cursor.selectedText();
    text.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
    text.replace(QChar::LineSeparator, QLatin1Char('\n'));
    return normalizeBookNewlines(text).size();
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
    , desktopLyricCloseWindow(nullptr)
    , desktopLyricPanel(new QWidget(desktopLyricWindow))
    , desktopLyricChrome(new QWidget(desktopLyricPanel))
    , desktopLyricLabel(new QLabel(desktopLyricPanel))
    , desktopLyricLockButton(new QPushButton(desktopLyricChrome))
    , desktopLyricCloseButton(new QPushButton(desktopLyricChrome))
    , desktopLyricSyncButton(new QPushButton(desktopLyricChrome))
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
    jumpProgressButton = new QPushButton(tr("跳转进度"), ui->topBar);
    jumpProgressButton->setObjectName(QStringLiteral("jumpProgressButton"));
    jumpProgressButton->setCursor(Qt::PointingHandCursor);
    jumpProgressButton->setToolTip(tr("按百分比、页码或搜索内容，选择桌面歌词起始位置"));
    if (auto *topLayout = qobject_cast<QHBoxLayout *>(ui->topBar->layout())) {
        // 插在「桌面歌词」按钮前面
        const int lyricIndex = topLayout->indexOf(ui->desktopLyricButton);
        topLayout->insertWidget(qMax(0, lyricIndex), jumpProgressButton);
    }
    connect(jumpProgressButton, &QPushButton::clicked, this, &MyReader::showJumpProgressDialog);

    prevPageButton = new QPushButton(tr("上一页"), ui->bottomBar);
    nextPageButton = new QPushButton(tr("下一页"), ui->bottomBar);
    prevPageButton->setObjectName(QStringLiteral("prevPageButton"));
    nextPageButton->setObjectName(QStringLiteral("nextPageButton"));
    prevPageButton->setCursor(Qt::PointingHandCursor);
    nextPageButton->setCursor(Qt::PointingHandCursor);
    if (auto *bottomLayout = qobject_cast<QHBoxLayout *>(ui->bottomBar->layout())) {
        const int chapterIndex = bottomLayout->indexOf(ui->chapterLabel);
        bottomLayout->insertWidget(chapterIndex + 1, prevPageButton);
        bottomLayout->insertWidget(chapterIndex + 2, nextPageButton);
    }
    connect(prevPageButton, &QPushButton::clicked, this, &MyReader::showPreviousReadingPage);
    connect(nextPageButton, &QPushButton::clicked, this, &MyReader::showNextReadingPage);

    highlightClearTimer = new QTimer(this);
    highlightClearTimer->setSingleShot(true);
    connect(highlightClearTimer, &QTimer::timeout, this, &MyReader::clearSearchHighlight);

    pageBreakRebuildTimer = new QTimer(this);
    pageBreakRebuildTimer->setSingleShot(true);
    connect(pageBreakRebuildTimer, &QTimer::timeout, this, [this]() {
        if (bookIsRichHtml || bookPlainText.isEmpty()) {
            return;
        }
        openReadingAtOffset(readingPageStart);
    });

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
        }
    });
    connect(ui->textBrowser, &QTextBrowser::textChanged, this, [this]() {
        if (suppressLyricRebuild || bookIsRichHtml) {
            return;
        }
        // 阅读区由我们自己灌入文本；大文件分窗刷新时不要连环重建。
        if (!bookPlainText.isEmpty()) {
            return;
        }
        const int previousIndex = currentLyricSliceIndex;
        scheduleLyricIndexRebuild();
        currentLyricSliceIndex = previousIndex;
        setCurrentLyricSlice(previousIndex);
    });
    ui->textBrowser->setOpenLinks(false);
    ui->textBrowser->setReadOnly(true);
    ui->textBrowser->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->textBrowser->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->textBrowser->setFocusPolicy(Qt::StrongFocus);
    ui->textBrowser->viewport()->setMouseTracking(true);
    ui->textBrowser->viewport()->installEventFilter(this);
    ui->textBrowser->installEventFilter(this);
    if (QScrollBar *bar = ui->textBrowser->verticalScrollBar()) {
        connect(bar, &QScrollBar::valueChanged, this, [this](int value) {
            if (bookIsRichHtml || value == 0) {
                return;
            }
            lockReadingScrollToTop();
        });
    }
    ui->textBrowser->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(ui->textBrowser, &QTextBrowser::customContextMenuRequested, this, [this](const QPoint &pos) {
        QMenu menu(ui->textBrowser);
        const QTextCursor selection = ui->textBrowser->textCursor();
        const bool hasSelection = selection.hasSelection();
        QAction *fromHere = menu.addAction(
            hasSelection ? tr("从选中文字开始桌面歌词") : tr("从本页开头开始桌面歌词"));
        QAction *jumpAction = menu.addAction(tr("跳转进度…"));
        QAction *chosen = menu.exec(ui->textBrowser->viewport()->mapToGlobal(pos));
        if (chosen == jumpAction) {
            showJumpProgressDialog();
            return;
        }
        if (chosen != fromHere || bookPlainText.isEmpty()) {
            return;
        }

        int absOffset = readingPageStart;
        if (hasSelection) {
            QString selected = selection.selectedText();
            selected.replace(QChar::ParagraphSeparator, QLatin1Char('\n'));
            selected.replace(QChar::LineSeparator, QLatin1Char('\n'));
            selected = normalizeBookNewlines(selected);

            // 用选区起点映射到本页纯文本偏移，避免 indexOf 命中同页/全书首次出现
            const int docStart = qMin(selection.selectionStart(), selection.selectionEnd());
            int local = plainOffsetFromDocumentPos(ui->textBrowser->document(), docStart);
            const QString pagePlain = normalizeBookNewlines(ui->textBrowser->toPlainText());
            local = qBound(0, local, pagePlain.size());

            if (!selected.isEmpty()
                && pagePlain.mid(local, selected.size()) != selected) {
                // 文档坐标偶有偏差时，只在本页内靠近选区位置查找
                int found = pagePlain.indexOf(selected, local);
                if (found < 0 && local > 0) {
                    found = pagePlain.lastIndexOf(selected, local);
                }
                if (found < 0) {
                    found = pagePlain.indexOf(selected);
                }
                if (found >= 0) {
                    local = found;
                }
            }
            absOffset = readingPageStart + local;
        }

        startDesktopLyricAtOffset(absOffset);
        if (hasSelection) {
            const QString selected = normalizeBookNewlines(
                QString(selection.selectedText())
                    .replace(QChar::ParagraphSeparator, QLatin1Char('\n'))
                    .replace(QChar::LineSeparator, QLatin1Char('\n')));
            if (!selected.isEmpty()) {
                flashHighlightAt(absOffset, selected.size());
            }
        }
    });

    ui->readingProgressBar->setCursor(Qt::PointingHandCursor);
    ui->readingProgressBar->setToolTip(tr("点击选择阅读进度"));
    ui->readingProgressBar->installEventFilter(this);
    ui->progressLabel->setCursor(Qt::PointingHandCursor);
    ui->progressLabel->setToolTip(tr("点击选择阅读进度"));
    ui->progressLabel->installEventFilter(this);

    desktopLyricUnlockWindow->setAttribute(Qt::WA_TranslucentBackground);
    desktopLyricUnlockWindow->setAttribute(Qt::WA_ShowWithoutActivating);
    desktopLyricUnlockWindow->setFixedSize(24, 24);
    desktopLyricUnlockWindow->hide();

    auto *unlockLayout = new QVBoxLayout(desktopLyricUnlockWindow);
    unlockLayout->setContentsMargins(0, 0, 0, 0);
    unlockLayout->setSpacing(0);

    desktopLyricWindow->setWindowFlags(Qt::Tool | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint);
    desktopLyricWindow->setAttribute(Qt::WA_TranslucentBackground);
    desktopLyricWindow->setAttribute(Qt::WA_ShowWithoutActivating);
    desktopLyricWindow->setMouseTracking(true);

    auto *windowLayout = new QVBoxLayout(desktopLyricWindow);
    windowLayout->setContentsMargins(0, 0, 0, 0);
    windowLayout->setSpacing(0);
    windowLayout->addWidget(desktopLyricPanel);

    // 顶栏固定高度：按钮显隐只改透明度/可见性，不改变歌词垂直位置
    constexpr int kChromeHeight = 28;
    desktopLyricChrome->setObjectName(QStringLiteral("desktopLyricChrome"));
    desktopLyricChrome->setFixedHeight(kChromeHeight);
    desktopLyricChrome->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);

    auto *chromeLayout = new QHBoxLayout(desktopLyricChrome);
    chromeLayout->setContentsMargins(6, 2, 6, 2);
    chromeLayout->setSpacing(8);
    chromeLayout->addStretch(1);
    // 靠右：同步阅读、锁、关闭
    chromeLayout->addWidget(desktopLyricSyncButton);
    chromeLayout->addWidget(desktopLyricLockButton);
    chromeLayout->addWidget(desktopLyricCloseButton);

    auto *panelLayout = new QVBoxLayout(desktopLyricPanel);
    panelLayout->setContentsMargins(16, 4, 16, 12);
    panelLayout->setSpacing(0);
    panelLayout->addWidget(desktopLyricChrome);
    panelLayout->addWidget(desktopLyricLabel, 1);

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
    {
        QSizePolicy policy = desktopLyricLockButton->sizePolicy();
        policy.setRetainSizeWhenHidden(true);
        desktopLyricLockButton->setSizePolicy(policy);
        desktopLyricCloseButton->setSizePolicy(policy);
        desktopLyricSyncButton->setSizePolicy(policy);
    }
    desktopLyricLockButton->setVisible(false);

    desktopLyricCloseButton->setCursor(Qt::PointingHandCursor);
    desktopLyricCloseButton->setFixedSize(24, 24);
    desktopLyricCloseButton->setFocusPolicy(Qt::NoFocus);
    desktopLyricCloseButton->setIconSize(QSize(12, 12));
    desktopLyricCloseButton->setToolTip(tr("关闭桌面歌词"));
    desktopLyricCloseButton->setVisible(false);

    desktopLyricSyncButton->setCursor(Qt::PointingHandCursor);
    desktopLyricSyncButton->setFixedHeight(24);
    desktopLyricSyncButton->setFocusPolicy(Qt::NoFocus);
    desktopLyricSyncButton->setText(tr("同步阅读"));
    desktopLyricSyncButton->setToolTip(tr("打开阅读器并跳到当前歌词所在页，高亮约 3 秒"));
    desktopLyricSyncButton->setVisible(false);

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
    connect(desktopLyricSyncButton, &QPushButton::clicked, this, &MyReader::syncDesktopLyricFromReader);

    desktopLyricWindow->installEventFilter(this);
    desktopLyricPanel->installEventFilter(this);
    desktopLyricChrome->installEventFilter(this);
    desktopLyricLabel->installEventFilter(this);
    desktopLyricLockButton->installEventFilter(this);
    desktopLyricCloseButton->installEventFilter(this);
    desktopLyricSyncButton->installEventFilter(this);

    setDesktopLyricLocked(false);
    setDesktopLyricHovered(false);
    applyAppSettings(AppSettings::load());
}

MyReader::~MyReader()
{
    saveDesktopLyricPosition();
    saveReadingProgress();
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
        bookPlainText = loaded.errorMessage.isEmpty()
            ? tr("无法读取文件：%1").arg(bookPath)
            : loaded.errorMessage;
        bookIsRichHtml = false;
        applyReadingTypographyToBrowser(ui->textBrowser,
                                        appSettings.reading,
                                        false,
                                        bookPlainText);
        scheduleLyricIndexRebuild();
        return;
    }

    currentBookPath = bookPath;
    currentLyricSliceIndex = 0;
    ui->bookTitleLabel->setText(displayNameFromInternalPath(bookPath));

    bookIsRichHtml = !loaded.html.isEmpty();
    bookPlainText = bookIsRichHtml ? QString() : normalizeBookNewlines(loaded.text);

    if (bookIsRichHtml) {
        suppressLyricRebuild = true;
        applyReadingHtmlToBrowser(ui->textBrowser,
                                  appSettings.reading,
                                  loaded.html,
                                  QFileInfo(bookPath).absolutePath(),
                                  false);
        suppressLyricRebuild = false;
        bookPlainText = normalizeBookNewlines(ui->textBrowser->toPlainText());
    }

    const int savedLyricIndex = loadReadingProgress(bookPath);
    const int savedPageOffset = loadReadingPageOffset(bookPath);
    if (savedPageOffset >= 0) {
        readingPageStart = qBound(0, savedPageOffset, bookPlainText.size());
    } else if (savedLyricIndex > 0) {
        // 旧进度只有歌词索引：先估个偏移，歌词索引重建后再校正
        readingPageStart = 0;
    } else {
        readingPageStart = 0;
    }
    readingPageEnd = readingPageStart;
    currentReadingPageIndex = 0;
    currentLyricSliceIndex = qMax(0, savedLyricIndex);
    lyricSeekCharOffset = readingPageStart;

    if (!bookIsRichHtml) {
        // 先只量当前一页并立刻显示；歌词索引放到后台
        openReadingAtOffset(readingPageStart);
        scheduleLyricIndexRebuild();
        // 歌词索引就绪后用精确偏移/索引校正
        if (savedLyricIndex > 0) {
            // 暂存，rebuild 完成后会 clamp
        }
        updateDesktopLyricText();
        updateProgressDisplay();
    } else {
        ui->textBrowser->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        scheduleLyricIndexRebuild();
        updateDesktopLyricText();
        updateProgressDisplay();
    }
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
    if (lyricSliceCount() <= 0) {
        lines.append(tr("暂无文本内容"));
        return lines;
    }

    const int lineCount = appSettings.desktopLyric.visibleLineCount();
    for (int i = 0; i < lineCount; ++i) {
        const int index = currentLyricSliceIndex + i;
        if (index >= lyricSliceCount()) {
            break;
        }
        lines.append(lyricSliceAt(index));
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
    updateDesktopLyricWindowSize();

    applyDesktopLyricStyle();
    applyDesktopLyricChromeButtonStyle();
    applyBackButtonIcon();
    applyReadingTypography();
    applyMousePassThrough();
    if (!bookPlainText.isEmpty()) {
        const int previousIndex = currentLyricSliceIndex;
        scheduleLyricIndexRebuild();
        if (lyricSeekCharOffset >= 0) {
            applyLyricSeekFromCharOffset();
        } else {
            currentLyricSliceIndex = previousIndex;
        }
        if (!bookIsRichHtml) {
            openReadingAtOffset(readingPageStart);
        }
        updateDesktopLyricText();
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
        "  color: %4;"
        "  font-size: 11px;"
        "  padding: 0 8px;"
        "}"
        "QPushButton:hover {"
        "  background-color: %3;"
        "  border-color: %4;"
        "}"
    ).arg(shell.lockButtonBg, shell.lockButtonBorder, shell.cardHover, shell.accent);

    desktopLyricLockButton->setStyleSheet(buttonStyle);
    desktopLyricCloseButton->setStyleSheet(buttonStyle);
    desktopLyricSyncButton->setStyleSheet(buttonStyle);
    desktopLyricCloseButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/close.svg"), QStringLiteral("close.svg"), 12, shell.accent));
}

void MyReader::updateDesktopLyricWindowSize()
{
    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    const int lines = lyric.visibleLineCount();
    const int lineHeight = lyric.fontSize + lyric.lineSpacing;
    constexpr int kChromeHeight = 28;
    desktopLyricWindow->setFixedSize(600, kChromeHeight + 16 + lines * lineHeight);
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

    if (bookIsRichHtml && !currentBookPath.isEmpty()) {
        const BookTextLoadResult loaded = loadBookText(currentBookPath);
        if (loaded.ok && !loaded.html.isEmpty()) {
            suppressLyricRebuild = true;
            applyReadingHtmlToBrowser(ui->textBrowser,
                                      appSettings.reading,
                                      loaded.html,
                                      QFileInfo(currentBookPath).absolutePath(),
                                      false);
            suppressLyricRebuild = false;
            return;
        }
    }

    if (!bookPlainText.isEmpty()) {
        scheduleRebuildReadingPages();
        return;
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
    if (!bookIsRichHtml && !bookPlainText.isEmpty()) {
        scheduleRebuildReadingPages();
    }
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
    if (!desktopLyricUnlockWindow || !desktopLyricWindow
        || !desktopLyricLockButton || !desktopLyricCloseButton || !desktopLyricSyncButton) {
        return;
    }

    if (!desktopLyricWindow->isVisible()) {
        desktopLyricLockButton->setVisible(false);
        desktopLyricCloseButton->setVisible(false);
        desktopLyricSyncButton->setVisible(false);
        desktopLyricUnlockWindow->hide();
        return;
    }

    const bool passThroughActive =
        appSettings.desktopLyric.mousePassThrough && desktopLyricLocked;
    // 悬停或穿透锁定时显示按钮；顶栏高度始终占位，歌词不会上下跳
    const bool showChromeButtons = desktopLyricHovered && !passThroughActive;
    const bool showFloatingUnlock = passThroughActive;

    if (showFloatingUnlock) {
        if (desktopLyricLockButton->parentWidget() != desktopLyricUnlockWindow) {
            desktopLyricLockButton->setParent(desktopLyricUnlockWindow);
            desktopLyricLockButton->move(0, 0);
        }
        desktopLyricCloseButton->setVisible(false);
        desktopLyricSyncButton->setVisible(false);
        desktopLyricLockButton->setVisible(true);
        desktopLyricUnlockWindow->show();
        desktopLyricUnlockWindow->raise();
        repositionDesktopLyricChromeButtons();
        return;
    }

    if (desktopLyricLockButton->parentWidget() != desktopLyricChrome) {
        desktopLyricLockButton->setParent(desktopLyricChrome);
        if (auto *chromeLayout = qobject_cast<QHBoxLayout *>(desktopLyricChrome->layout())) {
            // 靠右顺序：同步阅读、锁、关闭
            const int syncIndex = chromeLayout->indexOf(desktopLyricSyncButton);
            chromeLayout->insertWidget(syncIndex + 1, desktopLyricLockButton);
        }
    }

    desktopLyricUnlockWindow->hide();
    desktopLyricSyncButton->setVisible(showChromeButtons);
    desktopLyricLockButton->setVisible(showChromeButtons);
    desktopLyricCloseButton->setVisible(showChromeButtons);
}

void MyReader::repositionDesktopLyricChromeButtons()
{
    if (!desktopLyricLockButton || !desktopLyricUnlockWindow || !desktopLyricWindow) {
        return;
    }

    const bool passThroughActive =
        appSettings.desktopLyric.mousePassThrough && desktopLyricLocked;
    if (!passThroughActive || !desktopLyricUnlockWindow->isVisible()) {
        return;
    }

    constexpr int floatMargin = 4;
    const QRect frame = desktopLyricWindow->frameGeometry();
    desktopLyricLockButton->move(0, 0);
    desktopLyricUnlockWindow->move(
        frame.right() - desktopLyricUnlockWindow->width() - floatMargin,
        frame.top() + floatMargin);
    desktopLyricUnlockWindow->raise();
}

void MyReader::syncDesktopLyricFromReader()
{
    if (bookPlainText.isEmpty() || lyricSliceCount() <= 0) {
        return;
    }

    // 先拉起主窗口并切到阅读器
    emit requestActivateReader();

    const int sliceStart = currentLyricSliceIndex;
    const int visibleLines = qMax(1, appSettings.desktopLyric.visibleLineCount());
    int lastSlice = sliceStart;
    for (int i = 0; i < visibleLines; ++i) {
        const int idx = sliceStart + i;
        if (idx >= lyricSliceCount()) {
            break;
        }
        lastSlice = idx;
    }

    const int lyricStart = charOffsetForSlice(sliceStart);
    int lyricEnd = charOffsetForSlice(lastSlice);
    const QString lastText = lyricSliceAt(lastSlice);
    lyricEnd += lastText.size();
    if (lastSlice + 1 < lyricSliceCount()) {
        // 下一句起点更准确（避免长度与切片不完全一致）
        lyricEnd = qMax(lyricEnd, charOffsetForSlice(lastSlice + 1));
    }
    lyricEnd = qBound(lyricStart, lyricEnd, bookPlainText.size());

    if (bookIsRichHtml) {
        readingPageStart = 0;
        readingPageEnd = bookPlainText.size();
        QTextCursor cursor(ui->textBrowser->document());
        cursor.setPosition(qMin(lyricStart, qMax(0, ui->textBrowser->document()->characterCount() - 1)));
        ui->textBrowser->setTextCursor(cursor);
        ui->textBrowser->ensureCursorVisible();
        updateProgressDisplay();
        saveReadingProgress();
        if (lyricEnd > lyricStart) {
            flashHighlightAt(lyricStart, lyricEnd - lyricStart);
        }
        return;
    }

    // 跨页时定位到包含歌词起点的前一页（自然翻页页首）
    const int pageStart = readingPageStartForOffset(lyricStart);
    readingPageStart = pageStart;
    readingPageEnd = measurePageEnd(pageStart);
    currentReadingPageIndex = pageIndexForOffset(readingPageStart);
    readingPageBreaks.clear();
    readingPageBreaks.append(readingPageStart);
    clearSearchHighlight();
    refreshReadingDisplay();
    saveReadingProgress();

    const int hlStart = qMax(lyricStart, readingPageStart);
    const int hlEnd = qMin(lyricEnd, readingPageEnd);
    if (hlEnd > hlStart) {
        flashHighlightAt(hlStart, hlEnd - hlStart);
    }
}

int MyReader::readingPageStartForOffset(int charOffset) const
{
    if (bookPlainText.isEmpty()) {
        return 0;
    }
    charOffset = qBound(0, charOffset, bookPlainText.size());
    if (charOffset <= 0) {
        return 0;
    }

    // 已在当前页内则保持，避免无谓重分页跳动
    if (charOffset >= readingPageStart && charOffset < readingPageEnd) {
        return readingPageStart;
    }

    const int start = findPreviousPageStart(charOffset);
    const int end = measurePageEnd(start);
    // 刚好落在下一页页首时，应开到下一页（含该起点的第一页）
    if (end <= charOffset && end < bookPlainText.size()) {
        return end;
    }
    return start;
}

void MyReader::startDesktopLyricAtOffset(int absOffset)
{
    if (bookPlainText.isEmpty()) {
        return;
    }

    absOffset = qBound(0, absOffset, bookPlainText.size());
    lyricSeekCharOffset = absOffset;

    // 先显示窗口：首次 show 会触发 Resize/按实际宽度重建索引；若先定位再 show，
    // 重建后只保留旧 slice 序号会导致第一次定位错位、第二次才对。
    if (appSettings.desktopLyric.enabled) {
        if (!ui->desktopLyricButton->isChecked()) {
            ui->desktopLyricButton->setChecked(true);
        }
    }

    const int availableWidth = lyricLineAvailableWidth();
    if (!lyricIndexReady || lyricSourceLines.isEmpty()
        || lyricWidthCache < 0
        || qAbs(availableWidth - lyricWidthCache) >= 12) {
        scheduleLyricIndexRebuild();
    }

    applyLyricSeekFromCharOffset();
    saveReadingProgress();
}

void MyReader::applyLyricSeekFromCharOffset()
{
    if (bookPlainText.isEmpty() || lyricSeekCharOffset < 0 || lyricSliceCount() <= 0) {
        return;
    }

    const int exact = sliceIndexForCharOffset(lyricSeekCharOffset);
    currentLyricSliceIndex = qBound(0, exact, qMax(0, lyricSliceCount() - 1));
    updateDesktopLyricText();

    const QStringList lines = visibleLyricLines();
    if (!lines.isEmpty()) {
        const QString preview = lines.first().left(20)
            + (lines.first().size() > 20 ? QStringLiteral("…") : QString());
        ui->chapterLabel->setText(preview);
    }
}

void MyReader::updateProgressDisplay()
{
    int currentPage = 1;
    int totalPages = 1;
    int percent = 0;

    if (!bookIsRichHtml && !bookPlainText.isEmpty()) {
        totalPages = readingPageCount();
        currentPage = qBound(1, currentReadingPageIndex + 1, totalPages);
        percent = totalPages > 1
            ? qBound(0, currentReadingPageIndex * 100 / (totalPages - 1), 100)
            : (readingPageEnd >= bookPlainText.size() ? 100 : 0);
    } else {
        const int total = lyricSliceCount();
        const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
        currentPage = total > 0 ? (currentLyricSliceIndex / step) + 1 : 0;
        totalPages = total > 0 ? (total + step - 1) / step : 0;
        percent = totalPages > 0 ? (currentPage * 100 / totalPages) : 0;
    }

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
    settings.setValue(QStringLiteral("reading/progress/") + currentBookPath, currentLyricSliceIndex);
    settings.setValue(QStringLiteral("reading/pageOffset/") + currentBookPath, readingPageStart);
}

int MyReader::loadReadingProgress(const QString &bookPath) const
{
    QSettings settings;
    return settings.value(QStringLiteral("reading/progress/") + bookPath, 0).toInt();
}

int MyReader::loadReadingPageOffset(const QString &bookPath) const
{
    QSettings settings;
    const QVariant value = settings.value(QStringLiteral("reading/pageOffset/") + bookPath);
    if (!value.isValid()) {
        return -1;
    }
    return value.toInt();
}

bool MyReader::eventFilter(QObject *watched, QEvent *event)
{
    if ((watched == ui->readingProgressBar || watched == ui->progressLabel)
        && event->type() == QEvent::MouseButtonRelease) {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() == Qt::LeftButton) {
            showJumpProgressDialog();
            return true;
        }
    }

    if (!bookIsRichHtml && !bookPlainText.isEmpty()) {
        if ((watched == ui->textBrowser || watched == ui->textBrowser->viewport())
            && event->type() == QEvent::Wheel) {
            auto *wheel = static_cast<QWheelEvent *>(event);
            if (wheel->angleDelta().y() < 0) {
                showNextReadingPage();
            } else if (wheel->angleDelta().y() > 0) {
                showPreviousReadingPage();
            }
            return true;
        }

        if (watched == ui->textBrowser && event->type() == QEvent::KeyPress) {
            // 仅阅读区聚焦 + 无修饰键：与桌面歌词全局热键互不干扰
            if (!ui->textBrowser->hasFocus()) {
                return false;
            }
            auto *key = static_cast<QKeyEvent *>(event);
            if (key->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
                return false;
            }
            switch (key->key()) {
            case Qt::Key_PageDown:
            case Qt::Key_Right:
            case Qt::Key_Space:
            case Qt::Key_Down:
                showNextReadingPage();
                return true;
            case Qt::Key_PageUp:
            case Qt::Key_Left:
            case Qt::Key_Up:
                showPreviousReadingPage();
                return true;
            default:
                break;
            }
        }

        if (watched == ui->textBrowser->viewport()
            && event->type() == QEvent::MouseButtonRelease) {
            auto *mouseEvent = static_cast<QMouseEvent *>(event);
            if (mouseEvent->button() == Qt::LeftButton
                && !tryHandleReadingImageClick(mouseEvent->pos())) {
                const QTextCursor sel = ui->textBrowser->textCursor();
                if (!sel.hasSelection()) {
                    const int x = mouseEvent->pos().x();
                    const int w = ui->textBrowser->viewport()->width();
                    if (x < w / 3) {
                        showPreviousReadingPage();
                        return true;
                    }
                    if (x > w * 2 / 3) {
                        showNextReadingPage();
                        return true;
                    }
                }
            }
        }
    }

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

    if (watched == desktopLyricLockButton
        || watched == desktopLyricCloseButton
        || watched == desktopLyricSyncButton
        || watched == desktopLyricChrome) {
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
        || watched == desktopLyricChrome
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
        setDesktopLyricHovered(false);
        return false;
    }

    if (event->type() == QEvent::Resize && watched == desktopLyricPanel) {
        repositionDesktopLyricChromeButtons();
        const int availableWidth = lyricLineAvailableWidth();
        if (!bookPlainText.isEmpty()
            && (lyricWidthCache < 0 || qAbs(availableWidth - lyricWidthCache) >= 12)) {
            const int previousIndex = currentLyricSliceIndex;
            scheduleLyricIndexRebuild();
            if (lyricSeekCharOffset >= 0) {
                applyLyricSeekFromCharOffset();
            } else {
                currentLyricSliceIndex = previousIndex;
            }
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
    lyricSourceLines.clear();
    lyricSliceStarts.clear();
    lyricSliceTotal = 0;
    lyricWidthCache = lyricLineAvailableWidth();

    if (bookPlainText.isEmpty()) {
        lyricSliceStarts.append(0);
        lyricSliceStarts.append(1);
        lyricSliceTotal = 1;
        return;
    }

    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    QFont font(QStringLiteral("Microsoft YaHei"), lyric.fontSize);
    font.setWeight(QFont::DemiBold);
    const QFontMetrics metrics(font);
    const int maxWidth = lyricWidthCache;
    const int cjkWidth = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
    const int asciiWidth = qMax(1, metrics.averageCharWidth());
    const int tabWidth = asciiWidth * 4;

    lyricSliceStarts.append(0);
    int position = 0;
    while (position < bookPlainText.size()) {
        int end = bookPlainText.indexOf(QLatin1Char('\n'), position);
        if (end < 0) {
            end = bookPlainText.size();
        }

        int lineStart = position;
        int lineEnd = end;
        while (lineStart < lineEnd && bookPlainText.at(lineStart).isSpace()) {
            ++lineStart;
        }
        while (lineEnd > lineStart && bookPlainText.at(lineEnd - 1).isSpace()) {
            --lineEnd;
        }

        if (lineStart < lineEnd) {
            LyricSourceLine source;
            source.offset = lineStart;
            source.length = lineEnd - lineStart;
            source.sliceCount = 0;

            int localStart = 0;
            while (localStart < source.length) {
                int width = 0;
                int count = 0;
                while (localStart + count < source.length) {
                    const QChar ch = bookPlainText.at(source.offset + localStart + count);
                    const ushort u = ch.unicode();
                    const int charWidth = (u < 0x80)
                        ? (ch == QLatin1Char('\t') ? tabWidth : asciiWidth)
                        : ((u >= 0xFF61 && u <= 0xFF9F) ? asciiWidth : cjkWidth);
                    if (width + charWidth > maxWidth && count > 0) {
                        break;
                    }
                    width += charWidth;
                    ++count;
                }
                count = qMax(1, count);
                ++source.sliceCount;
                localStart += count;
            }

            lyricSourceLines.append(source);
            lyricSliceTotal += source.sliceCount;
            lyricSliceStarts.append(lyricSliceTotal);
        }

        position = end < bookPlainText.size() ? end + 1 : end;
    }

    if (lyricSliceTotal <= 0) {
        lyricSourceLines.clear();
        lyricSliceStarts = {0, 1};
        lyricSliceTotal = 1;
    }
}

void MyReader::scheduleLyricIndexRebuild()
{
    const int gen = ++lyricBuildGeneration;
    lyricIndexReady = false;
    lyricSourceLines.clear();
    lyricSliceStarts.clear();
    lyricWidthCache = lyricLineAvailableWidth();

    if (bookPlainText.isEmpty()) {
        lyricSliceStarts = {0, 1};
        lyricSliceTotal = 1;
        lyricIndexReady = true;
        return;
    }

    // 先给个粗估，保证进度条/翻页立即可用，精细索引后台算
    {
        QFont font(QStringLiteral("Microsoft YaHei"), appSettings.desktopLyric.fontSize);
        font.setWeight(QFont::DemiBold);
        const QFontMetrics metrics(font);
        const int cjk = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
        const int perLine = qMax(8, lyricWidthCache / cjk);
        lyricSliceTotal = qMax(1, (bookPlainText.size() + perLine - 1) / perLine);
    }

    if (bookPlainText.size() < 60000) {
        rebuildLyricSlices();
        lyricIndexReady = true;
        applyLyricSeekFromCharOffset();
        if (lyricSeekCharOffset < 0 && currentLyricSliceIndex >= lyricSliceTotal) {
            currentLyricSliceIndex = qMax(0, lyricSliceTotal - 1);
        }
        return;
    }

    const QString text = bookPlainText;
    const int maxWidth = lyricWidthCache;
    const int fontSize = appSettings.desktopLyric.fontSize;

    using LyricLine = LyricSourceLine;
    struct BuildResult {
        QVector<LyricLine> lines;
        QVector<int> starts;
        int total = 0;
    };

    auto future = QtConcurrent::run([text, maxWidth, fontSize]() {
        BuildResult result;
        QFont font(QStringLiteral("Microsoft YaHei"), fontSize);
        font.setWeight(QFont::DemiBold);
        const QFontMetrics metrics(font);
        const int cjkWidth = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
        const int asciiWidth = qMax(1, metrics.averageCharWidth());
        const int tabWidth = asciiWidth * 4;

        result.starts.append(0);
        int position = 0;
        while (position < text.size()) {
            int end = text.indexOf(QLatin1Char('\n'), position);
            if (end < 0) {
                end = text.size();
            }

            int lineStart = position;
            int lineEnd = end;
            while (lineStart < lineEnd && text.at(lineStart).isSpace()) {
                ++lineStart;
            }
            while (lineEnd > lineStart && text.at(lineEnd - 1).isSpace()) {
                --lineEnd;
            }

            if (lineStart < lineEnd) {
                LyricLine source;
                source.offset = lineStart;
                source.length = lineEnd - lineStart;
                source.sliceCount = 0;

                int localStart = 0;
                while (localStart < source.length) {
                    int width = 0;
                    int count = 0;
                    while (localStart + count < source.length) {
                        const QChar ch = text.at(source.offset + localStart + count);
                        const ushort u = ch.unicode();
                        const int charWidth = (u < 0x80)
                            ? (ch == QLatin1Char('\t') ? tabWidth : asciiWidth)
                            : ((u >= 0xFF61 && u <= 0xFF9F) ? asciiWidth : cjkWidth);
                        if (width + charWidth > maxWidth && count > 0) {
                            break;
                        }
                        width += charWidth;
                        ++count;
                    }
                    count = qMax(1, count);
                    ++source.sliceCount;
                    localStart += count;
                }

                result.lines.append(source);
                result.total += source.sliceCount;
                result.starts.append(result.total);
            }

            position = end < text.size() ? end + 1 : end;
        }

        if (result.total <= 0) {
            result.lines.clear();
            result.starts = {0, 1};
            result.total = 1;
        }
        return result;
    });

    future.then(this, [this, gen](BuildResult result) {
        if (gen != lyricBuildGeneration) {
            return;
        }
        lyricSourceLines = std::move(result.lines);
        lyricSliceStarts = std::move(result.starts);
        lyricSliceTotal = result.total;
        lyricIndexReady = true;
        // 按字符偏移重定位（首次打开歌词窗宽度变化时尤为重要）
        if (lyricSeekCharOffset >= 0) {
            applyLyricSeekFromCharOffset();
        } else {
            currentLyricSliceIndex = qBound(0, currentLyricSliceIndex, qMax(0, lyricSliceTotal - 1));
            updateDesktopLyricText();
        }
        updateProgressDisplay();
    });
}

void MyReader::scheduleRebuildReadingPages()
{
    if (pageBreakRebuildTimer == nullptr) {
        return;
    }
    pageBreakRebuildTimer->start(60);
}

int MyReader::measurePageEnd(int startOffset) const
{
    if (bookPlainText.isEmpty()) {
        return 0;
    }
    startOffset = qBound(0, startOffset, bookPlainText.size());
    if (startOffset >= bookPlainText.size()) {
        return bookPlainText.size();
    }

    QFont font(appSettings.reading.fontFamily);
    font.setPixelSize(appSettings.reading.fontSize);
    const int contentWidth = qMax(80, readingContentWidth() - 8);
    const int linesPerPage = readingLinesPerPage();

    int linesOnPage = 0;
    int pos = startOffset;
    const int total = bookPlainText.size();

    while (pos < total) {
        int end = bookPlainText.indexOf(QLatin1Char('\n'), pos);
        if (end < 0) {
            end = total;
        }

        const int paraLen = end - pos;
        if (paraLen <= 0) {
            if (linesOnPage >= linesPerPage) {
                return pos;
            }
            ++linesOnPage;
            pos = end < total ? end + 1 : end;
            continue;
        }

        // 避免对超长段落整段 QString::mid 拷贝；用视图喂给 QTextLayout
        const QString para = bookPlainText.mid(pos, paraLen);
        QTextLayout layout(para, font);
        QTextOption option;
        option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
        layout.setTextOption(option);
        layout.beginLayout();
        while (true) {
            QTextLine line = layout.createLine();
            if (!line.isValid()) {
                break;
            }
            line.setLineWidth(contentWidth);
            if (linesOnPage >= linesPerPage) {
                layout.endLayout();
                return pos + line.textStart();
            }
            ++linesOnPage;
        }
        layout.endLayout();

        pos = end < total ? end + 1 : end;
        if (linesOnPage >= linesPerPage) {
            return pos;
        }
    }

    return total;
}

int MyReader::estimateCharsPerPage() const
{
    QFont font(appSettings.reading.fontFamily);
    font.setPixelSize(appSettings.reading.fontSize);
    const QFontMetrics metrics(font);
    const int cjk = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
    const int perLine = qMax(8, readingContentWidth() / cjk);
    return qMax(80, readingLinesPerPage() * perLine);
}

int MyReader::estimatedReadingPageCount() const
{
    if (bookPlainText.isEmpty()) {
        return 1;
    }
    const int cpp = estimateCharsPerPage();
    return qMax(1, (bookPlainText.size() + cpp - 1) / cpp);
}

int MyReader::findPreviousPageStart(int currentStart) const
{
    if (currentStart <= 0) {
        return 0;
    }

    const int cpp = estimateCharsPerPage();
    int probe = qMax(0, currentStart - cpp * 2);
    int guard = 0;
    while (guard++ < 24) {
        int walk = probe;
        int last = probe;
        int steps = 0;
        while (walk < currentStart && steps++ < 40) {
            const int end = measurePageEnd(walk);
            if (end >= currentStart) {
                return walk;
            }
            if (end <= walk) {
                break;
            }
            last = walk;
            walk = end;
        }
        if (walk >= currentStart) {
            return last;
        }
        if (probe <= 0) {
            return 0;
        }
        probe = qMax(0, probe - cpp);
    }
    return qMax(0, currentStart - cpp);
}

void MyReader::openReadingAtOffset(int offset)
{
    if (bookIsRichHtml || bookPlainText.isEmpty()) {
        return;
    }

    offset = qBound(0, offset, bookPlainText.size());
    // 尽量落在行首，避免半句
    if (offset > 0) {
        const int lineBreak = bookPlainText.lastIndexOf(QLatin1Char('\n'), offset - 1);
        if (lineBreak >= 0 && offset - lineBreak < 240) {
            offset = lineBreak + 1;
        }
    }

    readingPageStart = offset;
    readingPageEnd = measurePageEnd(readingPageStart);
    currentReadingPageIndex = pageIndexForOffset(readingPageStart);
    readingPageBreaks.clear();
    readingPageBreaks.append(readingPageStart);
    refreshReadingDisplay();
    saveReadingProgress();
}

void MyReader::rebuildReadingPageBreaks()
{
    // 保留接口：大文件不再整书预分页，只重算当前页
    openReadingAtOffset(readingPageStart);
}

void MyReader::refreshReadingDisplay()
{
    if (bookIsRichHtml || bookPlainText.isEmpty()) {
        readingPageStart = 0;
        readingPageEnd = 0;
        return;
    }

    if (readingPageEnd <= readingPageStart) {
        readingPageEnd = measurePageEnd(readingPageStart);
    }

    ui->textBrowser->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    ui->textBrowser->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

    const QString pageText = bookPlainText.mid(readingPageStart, readingPageEnd - readingPageStart);
    const int lineH = readingLineHeightPx();

    suppressLyricRebuild = true;
    applyReadingTypographyToBrowser(ui->textBrowser, appSettings.reading, false, pageText);

    if (QTextDocument *doc = ui->textBrowser->document()) {
        QTextCursor cursor(doc);
        cursor.beginEditBlock();
        cursor.select(QTextCursor::Document);
        QTextBlockFormat blockFormat;
        blockFormat.setLineHeight(lineH, QTextBlockFormat::FixedHeight);
        blockFormat.setBottomMargin(0);
        blockFormat.setTopMargin(0);
        cursor.mergeBlockFormat(blockFormat);
        cursor.endEditBlock();
    }
    suppressLyricRebuild = false;
    applyReadingPageWidth();
    lockReadingScrollToTop();

    if (highlightAbsOffset >= 0 && highlightLength > 0
        && highlightAbsOffset >= readingPageStart
        && highlightAbsOffset < readingPageEnd) {
        flashHighlightAt(highlightAbsOffset, highlightLength);
    } else if (highlightAbsOffset < 0) {
        ui->textBrowser->setExtraSelections({});
    }

    updateProgressDisplay();
}

void MyReader::setReadingPageIndex(int pageIndex)
{
    if (bookIsRichHtml || bookPlainText.isEmpty()) {
        return;
    }
    const int total = estimatedReadingPageCount();
    pageIndex = qBound(0, pageIndex, total - 1);
    const int offset = qMin(bookPlainText.size(), pageIndex * estimateCharsPerPage());
    currentReadingPageIndex = pageIndex;
    openReadingAtOffset(offset);
}

void MyReader::showNextReadingPage()
{
    if (bookIsRichHtml || bookPlainText.isEmpty()) {
        return;
    }
    if (readingPageEnd >= bookPlainText.size()) {
        return;
    }
    readingPageStart = readingPageEnd;
    readingPageEnd = measurePageEnd(readingPageStart);
    ++currentReadingPageIndex;
    refreshReadingDisplay();
    saveReadingProgress();
}

void MyReader::showPreviousReadingPage()
{
    if (bookIsRichHtml || bookPlainText.isEmpty()) {
        return;
    }
    if (readingPageStart <= 0) {
        return;
    }
    readingPageStart = findPreviousPageStart(readingPageStart);
    readingPageEnd = measurePageEnd(readingPageStart);
    currentReadingPageIndex = qMax(0, currentReadingPageIndex - 1);
    refreshReadingDisplay();
    saveReadingProgress();
}

int MyReader::readingContentWidth() const
{
    if (ui->textBrowser->viewport() == nullptr) {
        return 600;
    }
    const int viewportWidth = qMax(200, ui->textBrowser->viewport()->width());
    switch (appSettings.reading.pageWidthMode) {
    case 0:
        return qMin(640, viewportWidth);
    case 1:
        return qMin(720, viewportWidth);
    default:
        return viewportWidth;
    }
}

int MyReader::readingLineHeightPx() const
{
    return qMax(appSettings.reading.fontSize,
                qRound(appSettings.reading.fontSize * appSettings.reading.lineHeight));
}

int MyReader::readingLinesPerPage() const
{
    const int viewH = ui->textBrowser->viewport() != nullptr
        ? ui->textBrowser->viewport()->height()
        : 480;
    const int usable = qMax(readingLineHeightPx(), viewH - 36);
    return qMax(1, usable / readingLineHeightPx());
}

int MyReader::pageIndexForOffset(int offset) const
{
    offset = qBound(0, offset, bookPlainText.size());
    const int cpp = qMax(1, estimateCharsPerPage());
    return qBound(0, offset / cpp, estimatedReadingPageCount() - 1);
}

int MyReader::readingPageCount() const
{
    return estimatedReadingPageCount();
}

void MyReader::syncLyricFromReadingOffset()
{
    if (bookPlainText.isEmpty() || lyricSliceTotal <= 0) {
        return;
    }
    currentLyricSliceIndex = sliceIndexForCharOffset(readingPageStart);
}

void MyReader::lockReadingScrollToTop()
{
    if (ui->textBrowser == nullptr) {
        return;
    }
    if (QScrollBar *bar = ui->textBrowser->verticalScrollBar()) {
        bar->blockSignals(true);
        bar->setValue(0);
        bar->blockSignals(false);
    }
    if (QScrollBar *bar = ui->textBrowser->horizontalScrollBar()) {
        bar->setValue(0);
    }
}

void MyReader::flashHighlightAt(int absOffset, int length)
{
    highlightAbsOffset = absOffset;
    highlightLength = length;
    QTextDocument *doc = ui->textBrowser->document();
    if (doc == nullptr || length <= 0) {
        return;
    }
    if (!bookIsRichHtml
        && (absOffset < readingPageStart || absOffset >= readingPageEnd)) {
        return;
    }

    const QString needle = normalizeBookNewlines(bookPlainText.mid(absOffset, length));
    if (needle.isEmpty()) {
        return;
    }

    // 用文档实际纯文本定位，避免 \r\n / 段落分隔符导致 setPosition 偏移
    const QString pagePlain = ui->textBrowser->toPlainText();
    const int expectedLocal = absOffset - readingPageStart;
    int local = -1;
    if (expectedLocal >= 0 && expectedLocal + needle.size() <= pagePlain.size()
        && pagePlain.mid(expectedLocal, needle.size()).compare(needle, Qt::CaseInsensitive) == 0) {
        local = expectedLocal;
    } else {
        local = pagePlain.indexOf(needle, 0, Qt::CaseInsensitive);
        // 同页多处时，取离期望位置最近的一次
        int next = local;
        int best = local;
        int bestDist = local >= 0 ? qAbs(local - expectedLocal) : INT_MAX;
        while (next >= 0) {
            const int dist = qAbs(next - expectedLocal);
            if (dist < bestDist) {
                bestDist = dist;
                best = next;
            }
            next = pagePlain.indexOf(needle, next + qMax(1, needle.size()), Qt::CaseInsensitive);
        }
        local = best;
    }

    if (local < 0) {
        return;
    }

    QTextCursor cursor = doc->find(needle, 0, QTextDocument::FindFlags());
    QTextCursor bestCursor;
    int bestDist = INT_MAX;
    while (!cursor.isNull()) {
        const int dist = qAbs(cursor.selectionStart() - local);
        if (dist < bestDist) {
            bestDist = dist;
            bestCursor = cursor;
            if (dist == 0) {
                break;
            }
        }
        cursor = doc->find(needle, cursor, QTextDocument::FindFlags());
    }

    if (bestCursor.isNull()) {
        // 回退：按 toPlainText 偏移推算（已统一换行后通常可用）
        bestCursor = QTextCursor(doc);
        bestCursor.setPosition(local);
        bestCursor.setPosition(local + needle.size(), QTextCursor::KeepAnchor);
    }

    QTextEdit::ExtraSelection selection;
    selection.cursor = bestCursor;
    selection.format.setBackground(QColor(255, 214, 102, 210));
    selection.format.setForeground(QColor(40, 32, 16));
    ui->textBrowser->setExtraSelections({selection});

    if (highlightClearTimer != nullptr) {
        highlightClearTimer->start(3000);
    }
}

void MyReader::clearSearchHighlight()
{
    highlightAbsOffset = -1;
    highlightLength = 0;
    if (ui->textBrowser != nullptr) {
        ui->textBrowser->setExtraSelections({});
    }
}

int MyReader::charOffsetForSlice(int sliceIndex) const
{
    if (bookPlainText.isEmpty() || lyricSliceTotal <= 0) {
        return 0;
    }
    sliceIndex = qBound(0, sliceIndex, lyricSliceTotal - 1);

    if (!lyricIndexReady || lyricSourceLines.isEmpty()) {
        const int per = qMax(1, estimateCharsPerPage() / qMax(1, readingLinesPerPage()));
        return qBound(0, sliceIndex * per, bookPlainText.size());
    }

    int lineIndex = 0;
    for (; lineIndex + 1 < lyricSliceStarts.size(); ++lineIndex) {
        if (sliceIndex < lyricSliceStarts.at(lineIndex + 1)) {
            break;
        }
    }
    if (lineIndex < 0 || lineIndex >= lyricSourceLines.size()) {
        return 0;
    }

    const LyricSourceLine &line = lyricSourceLines.at(lineIndex);
    const int localSlice = sliceIndex - lyricSliceStarts.at(lineIndex);

    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    QFont font(QStringLiteral("Microsoft YaHei"), lyric.fontSize);
    font.setWeight(QFont::DemiBold);
    const QFontMetrics metrics(font);
    const int maxWidth = lyricWidthCache > 0 ? lyricWidthCache : lyricLineAvailableWidth();
    const int cjkWidth = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
    const int asciiWidth = qMax(1, metrics.averageCharWidth());
    const int tabWidth = asciiWidth * 4;

    int localStart = 0;
    int sliceNo = 0;
    while (localStart < line.length) {
        int width = 0;
        int count = 0;
        while (localStart + count < line.length) {
            const QChar ch = bookPlainText.at(line.offset + localStart + count);
            const ushort u = ch.unicode();
            const int charWidth = (u < 0x80)
                ? (ch == QLatin1Char('\t') ? tabWidth : asciiWidth)
                : ((u >= 0xFF61 && u <= 0xFF9F) ? asciiWidth : cjkWidth);
            if (width + charWidth > maxWidth && count > 0) {
                break;
            }
            width += charWidth;
            ++count;
        }
        count = qMax(1, count);
        if (sliceNo == localSlice) {
            return line.offset + localStart;
        }
        ++sliceNo;
        localStart += count;
    }
    return line.offset;
}

int MyReader::alignedLyricSliceIndex(int index) const
{
    if (lyricSliceCount() <= 0) {
        return 0;
    }
    const int count = lyricSliceCount();
    const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
    const int maxStart = qMax(0, ((count - 1) / step) * step);
    index = qBound(0, index, maxStart);
    return (index / step) * step;
}

int MyReader::sliceIndexForCharOffset(int charOffset) const
{
    if (bookPlainText.isEmpty() || lyricSliceTotal <= 0) {
        return 0;
    }

    charOffset = qBound(0, charOffset, bookPlainText.size());

    if (!lyricIndexReady || lyricSourceLines.isEmpty()) {
        const int per = qMax(1, estimateCharsPerPage() / qMax(1, readingLinesPerPage()));
        return qBound(0, charOffset / per, lyricSliceTotal - 1);
    }

    int lineIndex = 0;
    for (; lineIndex < lyricSourceLines.size(); ++lineIndex) {
        const LyricSourceLine &line = lyricSourceLines.at(lineIndex);
        if (charOffset < line.offset + line.length) {
            if (charOffset < line.offset) {
                return lyricSliceStarts.value(lineIndex, 0);
            }
            break;
        }
    }
    if (lineIndex >= lyricSourceLines.size()) {
        return qMax(0, lyricSliceTotal - 1);
    }

    const LyricSourceLine &line = lyricSourceLines.at(lineIndex);
    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    QFont font(QStringLiteral("Microsoft YaHei"), lyric.fontSize);
    font.setWeight(QFont::DemiBold);
    const QFontMetrics metrics(font);
    const int maxWidth = lyricWidthCache > 0 ? lyricWidthCache : lyricLineAvailableWidth();
    const int cjkWidth = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
    const int asciiWidth = qMax(1, metrics.averageCharWidth());
    const int tabWidth = asciiWidth * 4;

    int localStart = 0;
    int sliceNo = 0;
    const int targetLocal = charOffset - line.offset;
    while (localStart < line.length) {
        int width = 0;
        int count = 0;
        while (localStart + count < line.length) {
            const QChar ch = bookPlainText.at(line.offset + localStart + count);
            const ushort u = ch.unicode();
            const int charWidth = (u < 0x80)
                ? (ch == QLatin1Char('\t') ? tabWidth : asciiWidth)
                : ((u >= 0xFF61 && u <= 0xFF9F) ? asciiWidth : cjkWidth);
            if (width + charWidth > maxWidth && count > 0) {
                break;
            }
            width += charWidth;
            ++count;
        }
        count = qMax(1, count);
        if (targetLocal < localStart + count) {
            return lyricSliceStarts.at(lineIndex) + sliceNo;
        }
        ++sliceNo;
        localStart += count;
    }
    return lyricSliceStarts.at(lineIndex) + qMax(0, line.sliceCount - 1);
}

QString MyReader::lyricSliceAt(int index) const
{
    if (lyricSliceTotal <= 0) {
        return tr("暂无文本内容");
    }
    if (index < 0 || index >= lyricSliceTotal) {
        return {};
    }
    if (!lyricIndexReady || lyricSourceLines.isEmpty()) {
        const int offset = charOffsetForSlice(index);
        const int len = qMax(12, lyricWidthCache > 0 ? lyricWidthCache / 14 : 24);
        return bookPlainText.mid(offset, len).simplified();
    }

    int lineIndex = 0;
    for (; lineIndex + 1 < lyricSliceStarts.size(); ++lineIndex) {
        if (index < lyricSliceStarts.at(lineIndex + 1)) {
            break;
        }
    }
    if (lineIndex < 0 || lineIndex >= lyricSourceLines.size()) {
        return {};
    }

    const LyricSourceLine &line = lyricSourceLines.at(lineIndex);
    int localSlice = index - lyricSliceStarts.at(lineIndex);

    const DesktopLyricSettings &lyric = appSettings.desktopLyric;
    QFont font(QStringLiteral("Microsoft YaHei"), lyric.fontSize);
    font.setWeight(QFont::DemiBold);
    const QFontMetrics metrics(font);

    int localStart = 0;
    int sliceNo = 0;
    while (localStart < line.length) {
        int width = 0;
        int count = 0;
        const int maxWidth = lyricWidthCache > 0 ? lyricWidthCache : lyricLineAvailableWidth();
        while (localStart + count < line.length) {
            const QChar ch = bookPlainText.at(line.offset + localStart + count);
            const ushort u = ch.unicode();
            int charWidth = 0;
            if (u < 0x80) {
                charWidth = ch == QLatin1Char('\t')
                    ? metrics.horizontalAdvance(QLatin1Char(' ')) * 4
                    : qMax(1, metrics.averageCharWidth());
            } else if (u >= 0xFF61 && u <= 0xFF9F) {
                charWidth = qMax(1, metrics.averageCharWidth());
            } else {
                charWidth = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
            }
            if (width + charWidth > maxWidth && count > 0) {
                break;
            }
            width += charWidth;
            ++count;
        }
        count = qMax(1, count);
        if (sliceNo == localSlice) {
            return bookPlainText.mid(line.offset + localStart, count);
        }
        ++sliceNo;
        localStart += count;
    }
    return bookPlainText.mid(line.offset, line.length);
}

int MyReader::lyricSliceCount() const
{
    return lyricSliceTotal;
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
    const int cjkWidth = qMax(1, metrics.horizontalAdvance(QChar(0x4E00)));
    const int asciiWidth = qMax(1, metrics.averageCharWidth());

    while (start + count < text.size()) {
        const QChar ch = text.at(start + count);
        const ushort u = ch.unicode();
        const int charWidth = (u < 0x80 || (u >= 0xFF61 && u <= 0xFF9F))
            ? asciiWidth
            : cjkWidth;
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
    if (lyricSliceCount() <= 0) {
        return;
    }

    const int count = lyricSliceCount();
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
    if (lyricSliceCount() <= 0) {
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
    if (lyricSliceCount() <= 0) {
        return;
    }

    const int count = lyricSliceCount();
    const int step = qMax(1, appSettings.desktopLyric.visibleLineCount());
    const int maxStart = qMax(0, ((count - 1) / step) * step);
    index = qBound(0, index, maxStart);

    if (currentLyricSliceIndex == index) {
        updateDesktopLyricText();
        return;
    }

    currentLyricSliceIndex = index;
    // 用户翻歌词后，宽度重建时仍对齐到当前句对应字符
    if (lyricIndexReady) {
        lyricSeekCharOffset = charOffsetForSlice(currentLyricSliceIndex);
    }
    updateDesktopLyricText();
    // 桌面歌词翻页不联动阅读器；点「同步阅读」会反过来定位并高亮阅读页
    const QStringList lines = visibleLyricLines();
    if (!lines.isEmpty()) {
        const QString preview = lines.first().left(20)
            + (lines.first().size() > 20 ? QStringLiteral("…") : QString());
        ui->chapterLabel->setText(preview);
    }
    saveReadingProgress();
}

void MyReader::jumpToCharOffset(int charOffset, bool enableDesktopLyric)
{
    if (bookPlainText.isEmpty()) {
        return;
    }

    charOffset = qBound(0, charOffset, bookPlainText.size());

    if (!bookIsRichHtml) {
        if (readingPageBreaks.isEmpty()) {
            rebuildReadingPageBreaks();
        }
        setReadingPageIndex(pageIndexForOffset(charOffset));
    } else {
        readingPageStart = charOffset;
        QTextCursor cursor(ui->textBrowser->document());
        cursor.setPosition(qMin(charOffset, ui->textBrowser->document()->characterCount() - 1));
        ui->textBrowser->setTextCursor(cursor);
        ui->textBrowser->ensureCursorVisible();
        updateProgressDisplay();
        saveReadingProgress();
    }

    if (enableDesktopLyric) {
        syncLyricFromReadingOffset();
        updateDesktopLyricText();
        if (appSettings.desktopLyric.enabled && !ui->desktopLyricButton->isChecked()) {
            ui->desktopLyricButton->setChecked(true);
        } else {
            updateDesktopLyricText();
        }
    }
}

void MyReader::showJumpProgressDialog()
{
    if (bookPlainText.isEmpty()) {
        return;
    }

    if (readingPageBreaks.isEmpty()) {
        rebuildReadingPageBreaks();
    }

    const int totalChars = bookPlainText.size();
    const int totalPages = readingPageCount();
    const int currentPage = qBound(1, currentReadingPageIndex + 1, totalPages);
    const int currentPercent = totalPages > 1
        ? qBound(0, currentReadingPageIndex * 100 / (totalPages - 1), 100)
        : 0;

    QDialog dialog(this);
    dialog.setWindowTitle(tr("跳转到阅读位置"));
    dialog.setModal(true);
    dialog.resize(480, 380);

    auto *root = new QVBoxLayout(&dialog);
    root->setContentsMargins(20, 18, 20, 16);
    root->setSpacing(12);

    auto *hint = new QLabel(tr("按进度或页码跳转；搜索可精确定位，命中处会高亮约 3 秒。"), &dialog);
    hint->setWordWrap(true);
    root->addWidget(hint);

    auto *percentLayout = new QHBoxLayout;
    auto *percentLabel = new QLabel(tr("进度"), &dialog);
    auto *percentSlider = new QSlider(Qt::Horizontal, &dialog);
    percentSlider->setRange(0, 100);
    percentSlider->setValue(currentPercent);
    auto *percentSpin = new QSpinBox(&dialog);
    percentSpin->setRange(0, 100);
    percentSpin->setSuffix(QStringLiteral("%"));
    percentSpin->setValue(currentPercent);
    percentLayout->addWidget(percentLabel);
    percentLayout->addWidget(percentSlider, 1);
    percentLayout->addWidget(percentSpin);
    root->addLayout(percentLayout);

    auto *pageLayout = new QHBoxLayout;
    auto *pageLabel = new QLabel(tr("页码"), &dialog);
    auto *pageSpin = new QSpinBox(&dialog);
    pageSpin->setRange(1, totalPages);
    pageSpin->setValue(currentPage);
    auto *pageTotal = new QLabel(tr("/ %1 页").arg(totalPages), &dialog);
    pageLayout->addWidget(pageLabel);
    pageLayout->addWidget(pageSpin);
    pageLayout->addWidget(pageTotal);
    pageLayout->addStretch();
    root->addLayout(pageLayout);

    auto *previewTitle = new QLabel(tr("当前位置预览"), &dialog);
    root->addWidget(previewTitle);
    auto *preview = new QLabel(&dialog);
    preview->setWordWrap(true);
    preview->setMinimumHeight(72);
    preview->setStyleSheet(QStringLiteral("padding: 8px; border: 1px solid rgba(128,128,128,60); border-radius: 6px;"));
    root->addWidget(preview);

    auto *searchLayout = new QHBoxLayout;
    auto *searchEdit = new QLineEdit(&dialog);
    searchEdit->setPlaceholderText(tr("输入记得的句子或关键词…"));
    auto *searchButton = new QPushButton(tr("查找"), &dialog);
    searchLayout->addWidget(searchEdit, 1);
    searchLayout->addWidget(searchButton);
    root->addLayout(searchLayout);
    auto *searchStatus = new QLabel(&dialog);
    root->addWidget(searchStatus);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    buttons->button(QDialogButtonBox::Ok)->setText(tr("跳到这里"));
    buttons->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
    root->addWidget(buttons);

    int pendingPage = currentReadingPageIndex;
    int pendingOffset = readingPageStart;
    QString pendingQuery;

    auto offsetOfPage = [this](int pageIndex) {
        pageIndex = qBound(0, pageIndex, readingPageCount() - 1);
        return qMin(bookPlainText.size(), pageIndex * estimateCharsPerPage());
    };
    auto updatePreview = [this, preview, offsetOfPage](int pageIndex) {
        const int offset = offsetOfPage(pageIndex);
        const QString text = bookPlainText.mid(offset, 160).simplified();
        preview->setText(text.isEmpty() ? tr("（无预览）") : text);
    };

    bool syncing = false;
    auto syncFromPercent = [&](int percent) {
        if (syncing) {
            return;
        }
        syncing = true;
        pendingPage = totalPages <= 1
            ? 0
            : qBound(0, percent * (totalPages - 1) / 100, totalPages - 1);
        pendingOffset = offsetOfPage(pendingPage);
        pendingQuery.clear();
        percentSlider->setValue(percent);
        percentSpin->setValue(percent);
        pageSpin->setValue(pendingPage + 1);
        updatePreview(pendingPage);
        searchStatus->clear();
        syncing = false;
    };
    auto syncFromPage = [&](int page) {
        if (syncing) {
            return;
        }
        syncing = true;
        pendingPage = qBound(0, page - 1, totalPages - 1);
        pendingOffset = offsetOfPage(pendingPage);
        pendingQuery.clear();
        const int percent = totalPages > 1
            ? qBound(0, pendingPage * 100 / (totalPages - 1), 100)
            : 0;
        pageSpin->setValue(pendingPage + 1);
        percentSlider->setValue(percent);
        percentSpin->setValue(percent);
        updatePreview(pendingPage);
        searchStatus->clear();
        syncing = false;
    };

    connect(percentSlider, &QSlider::valueChanged, &dialog, syncFromPercent);
    connect(percentSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, syncFromPercent);
    connect(pageSpin, qOverload<int>(&QSpinBox::valueChanged), &dialog, syncFromPage);

    auto findInBook = [&]() {
        const QString query = searchEdit->text().trimmed();
        if (query.isEmpty()) {
            searchStatus->setText(tr("请输入要查找的内容"));
            return;
        }
        const int from = qMax(0, pendingOffset);
        int found = bookPlainText.indexOf(query, from, Qt::CaseInsensitive);
        if (found < 0 && from > 0) {
            found = bookPlainText.indexOf(query, 0, Qt::CaseInsensitive);
        }
        if (found < 0) {
            searchStatus->setText(tr("未找到匹配内容"));
            return;
        }
        pendingOffset = found;
        pendingPage = pageIndexForOffset(found);
        pendingQuery = query;
        syncing = true;
        const int percent = totalPages > 1
            ? qBound(0, pendingPage * 100 / (totalPages - 1), 100)
            : 0;
        percentSlider->setValue(percent);
        percentSpin->setValue(percent);
        pageSpin->setValue(pendingPage + 1);
        updatePreview(pendingPage);
        syncing = false;
        const QString around = bookPlainText.mid(qMax(0, found - 12), query.size() + 24).simplified();
        searchStatus->setText(tr("已精确定位：…%1…").arg(around));
        Q_UNUSED(totalChars);
    };
    connect(searchButton, &QPushButton::clicked, &dialog, findInBook);
    connect(searchEdit, &QLineEdit::returnPressed, &dialog, findInBook);

    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);

    updatePreview(pendingPage);

    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    if (!pendingQuery.isEmpty()) {
        jumpToCharOffset(pendingOffset, false);
        flashHighlightAt(pendingOffset, pendingQuery.size());
    } else {
        setReadingPageIndex(pendingPage);
        const int tipLen = qMin(24, readingPageEnd - readingPageStart);
        if (tipLen > 0) {
            flashHighlightAt(readingPageStart, tipLen);
        }
    }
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
