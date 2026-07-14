#include "homepage.h"
#include "ui_homepage.h"
#include "../../apptheme.h"
#include "../../booklibraryutils.h"
#include "../../iconutils.h"
#include <QAction>
#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPalette>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollBar>
#include <QTimer>
#include <QVBoxLayout>
#include <functional>

static QString displayNameFromInternalPath(const QString &internalPath)
{
    return displayNameFromLibraryPath(internalPath);
}

static QPixmap loadHomeHeaderLogoPixmap()
{
    const QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList candidates = {
        QStringLiteral(":/logo/app_logo.png"),
        appDir.filePath(QStringLiteral("logo/app_logo.png")),
        appDir.filePath(QStringLiteral("../resources/logo/app_logo.png")),
        appDir.filePath(QStringLiteral("../../resources/logo/app_logo.png")),
        QStringLiteral("resources/logo/app_logo.png"),
    };

    QPixmap pixmap;
    for (const QString &path : candidates) {
        if (pixmap.load(path)) {
            break;
        }
    }
    if (pixmap.isNull()) {
        return {};
    }

    constexpr int kMaxLogoHeight = 44;
    if (pixmap.height() > kMaxLogoHeight) {
        pixmap = pixmap.scaledToHeight(kMaxLogoHeight, Qt::SmoothTransformation);
    }
    return pixmap;
}

static QImage loadCoverImage(const QString &resourcePath, const QString &fileName)
{
    QImage image(resourcePath);
    if (!image.isNull()) {
        return image;
    }

    image.load(resourcePath);
    if (!image.isNull()) {
        return image;
    }

    const QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList candidates = {
        appDir.filePath(QStringLiteral("covers/") + fileName),
        appDir.filePath(QStringLiteral("../resources/covers/") + fileName),
        appDir.filePath(QStringLiteral("../../resources/covers/") + fileName),
        appDir.filePath(QStringLiteral("../../../resources/covers/") + fileName),
        QStringLiteral("resources/covers/") + fileName,
    };
    for (const QString &path : candidates) {
        if (image.load(path)) {
            return image;
        }
    }
    return {};
}

static QPixmap defaultBookCoverPixmap(bool folderCover)
{
    static QPixmap singleCached;
    static QPixmap folderCached;
    QPixmap &cached = folderCover ? folderCached : singleCached;
    if (!cached.isNull()) {
        return cached;
    }

    const QImage image = folderCover
        ? loadCoverImage(QStringLiteral(":/covers/default_books_cover.png"),
                         QStringLiteral("default_books_cover.png"))
        : loadCoverImage(QStringLiteral(":/covers/default_book_cover.png"),
                         QStringLiteral("default_book_cover.png"));
    if (!image.isNull()) {
        cached = QPixmap::fromImage(image.scaledToWidth(148, Qt::SmoothTransformation));
    }
    return cached;
}

class BookCoverLabel : public QWidget
{
public:
    explicit BookCoverLabel(bool folderCover = false, QWidget *parent = nullptr)
        : QWidget(parent)
        , m_folderCover(folderCover)
    {
        setFixedSize(148, 190);
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_TranslucentBackground);
        setAutoFillBackground(false);
    }

    void setThemeMode(int themeMode)
    {
        m_themeMode = themeMode;
        update();
    }

protected:
    void paintEvent(QPaintEvent *event) override
    {
        Q_UNUSED(event);
        QPainter painter(this);
        painter.fillRect(rect(), Qt::transparent);

        const QPixmap pixmap = defaultBookCoverPixmap(m_folderCover);
        if (pixmap.isNull()) {
            const AppShellColors colors = AppTheme::appShellColors(m_themeMode);
            painter.setPen(QColor(colors.textMuted));
            painter.drawText(rect(), Qt::AlignCenter,
                             m_folderCover ? QStringLiteral("Books") : QStringLiteral("Great"));
            return;
        }

        const QSize targetSize = pixmap.size().scaled(size(), Qt::KeepAspectRatio);
        const QRect targetRect(
            (width() - targetSize.width()) / 2,
            (height() - targetSize.height()) / 2,
            targetSize.width(),
            targetSize.height());
        painter.drawPixmap(targetRect, pixmap);
    }

private:
    int m_themeMode = 1;
    bool m_folderCover = false;
};

class BookCard : public QFrame
{
public:
    explicit BookCard(int themeMode, QWidget *parent = nullptr)
        : QFrame(parent)
        , m_themeMode(themeMode)
    {
        setCursor(Qt::PointingHandCursor);
        setMinimumSize(148, 240);
        setMaximumSize(148, 240);
        applyTheme(themeMode);
    }

    void applyTheme(int themeMode)
    {
        m_themeMode = themeMode;
        setStyleSheet(AppTheme::bookCardStylesheet(themeMode));
    }

    std::function<void()> onClicked;

protected:
    void mousePressEvent(QMouseEvent *event) override
    {
        if (event->button() == Qt::LeftButton && onClicked) {
            onClicked();
        }
        QFrame::mousePressEvent(event);
    }

private:
    int m_themeMode = 1;
};

HomePage::HomePage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::HomePage)
{
    ui->setupUi(this);

    const QPixmap appLogo = loadHomeHeaderLogoPixmap();
    if (!appLogo.isNull()) {
        ui->titleLabel->clear();
        ui->titleLabel->setPixmap(appLogo);
        ui->titleLabel->setFixedSize(appLogo.size());
        ui->titleLabel->setScaledContents(false);
        ui->titleLabel->setStyleSheet(QStringLiteral(
            "QLabel#titleLabel { border: none; background: none; padding: 0; margin: 0; }"));
    } else {
        ui->titleLabel->setText(QStringLiteral("GreatReader"));
    }

    connect(ui->addBookButton, &QPushButton::clicked, this, &HomePage::requestAddBookPage);
    connect(ui->settingsButton, &QPushButton::clicked, this, &HomePage::requestSettingsPage);

    ui->settingsButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/setting.svg"), QStringLiteral("setting.svg"), 16));
    ui->settingsButton->setIconSize(QSize(16, 16));
    connect(ui->searchEdit, &QLineEdit::textChanged, this, &HomePage::onSearchTextChanged);
    ui->searchEdit->setClearButtonEnabled(true);
    refreshSearchBoxChrome();

    m_resizeTimer = new QTimer(this);
    m_resizeTimer->setSingleShot(true);
    m_resizeTimer->setInterval(50);
    connect(m_resizeTimer, &QTimer::timeout, this, [this]() {
        relayoutBooks();
    });
}

HomePage::~HomePage()
{
    delete ui;
}

void HomePage::setRecentBooks(const QStringList &internalBookPaths)
{
    for (QWidget *card : m_recentCards) {
        card->deleteLater();
    }
    m_recentCards.clear();
    clearLayout(ui->gridLayout_recent);

    // 首页最多展示 5 本；完整进度不在此裁切
    QStringList displayPaths = internalBookPaths;
    if (displayPaths.size() > 5) {
        displayPaths = displayPaths.mid(0, 5);
    }

    if (displayPaths.isEmpty()) {
        ui->recentReadingWidget->setVisible(false);
        return;
    }

    ui->recentReadingWidget->setVisible(true);

    for (const QString &path : displayPaths) {
        const QString name = displayNameFromInternalPath(path);
        QWidget *card = createBookCard(name, path, false);
        m_recentCards.append(card);
    }

    QTimer::singleShot(0, this, [this]() {
        relayoutBooks();
    });
}

void HomePage::setAllBooks(const QStringList &internalBookPaths)
{
    for (QWidget *card : m_allCards) {
        card->deleteLater();
    }
    m_allCards.clear();
    clearLayout(ui->gridLayout_all);

    if (internalBookPaths.isEmpty()) {
        ui->bookshelf_2->setVisible(false);
        ui->noBooksLabel->setVisible(true);
        return;
    }

    ui->bookshelf_2->setVisible(true);
    ui->noBooksLabel->setVisible(false);

    for (const QString &path : internalBookPaths) {
        const QString name = displayNameFromInternalPath(path);
        const bool isFolder = QFileInfo(path).isDir();
        QWidget *card = createBookCard(name, path, isFolder);
        m_allCards.append(card);
    }

    QTimer::singleShot(0, this, [this]() {
        relayoutBooks();
    });
}

void HomePage::onSearchTextChanged(const QString &text)
{
    const QString keyword = text.trimmed().toLower();

    int visibleCount = 0;
    for (QWidget *card : m_allCards) {
        const QString title = card->property("bookTitle").toString().toLower();
        const bool match = keyword.isEmpty() || title.contains(keyword);
        card->setProperty("matchSearch", match);
        if (match) {
            visibleCount++;
        }
    }

    for (QWidget *card : m_recentCards) {
        const QString title = card->property("bookTitle").toString().toLower();
        const bool match = keyword.isEmpty() || title.contains(keyword);
        card->setProperty("matchSearch", match);
    }

    ui->noBooksLabel->setVisible(visibleCount == 0);
    if (visibleCount == 0 && !keyword.isEmpty()) {
        ui->noBooksLabel->setText(tr("未找到相关书籍"));
    } else {
        ui->noBooksLabel->setText(tr("暂无书籍，点击右上角添加您的第一本书吧"));
    }
    ui->bookshelf_2->setVisible(visibleCount > 0);

    relayoutBooks();
}

void HomePage::clearLayout(QLayout *layout)
{
    if (!layout) return;

    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->hide();
        }
        delete item;
    }
}

QWidget *HomePage::createBookCard(const QString &title, const QString &internalBookPath, bool isFolder)
{
    auto *card = new BookCard(m_themeMode, this);
    card->setProperty("bookTitle", title);
    card->setProperty("matchSearch", true);
    card->setProperty("isFolder", isFolder);
    card->setContextMenuPolicy(Qt::CustomContextMenu);

    auto *layout = new QVBoxLayout(card);
    layout->setSpacing(0);
    layout->setContentsMargins(0, 0, 0, 10);

    auto *cover = new BookCoverLabel(isFolder, card);
    cover->setObjectName(QStringLiteral("bookCover"));
    cover->setThemeMode(m_themeMode);

    auto *nameLabel = new QLabel(title, card);
    nameLabel->setAlignment(Qt::AlignCenter);
    nameLabel->setWordWrap(true);
    nameLabel->setMaximumHeight(36);
    nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
    nameLabel->setStyleSheet(AppTheme::bookCardNameStylesheet(m_themeMode));

    layout->addWidget(cover);
    layout->addSpacing(8);
    layout->addWidget(nameLabel);

    card->onClicked = [this, internalBookPath, isFolder]() {
        if (isFolder) {
            emit requestOpenFolder(internalBookPath);
        } else {
            emit requestOpenBook(internalBookPath);
        }
    };

    connect(card, &QWidget::customContextMenuRequested, this,
            [this, card, internalBookPath, isFolder](const QPoint &pos) {
                showBookContextMenu(card, card->mapToGlobal(pos), internalBookPath, isFolder);
            });

    return card;
}

void HomePage::showBookContextMenu(QWidget *card, const QPoint &globalPos,
                                   const QString &internalBookPath, bool isFolder)
{
    Q_UNUSED(card);
    QMenu menu(this);
    menu.addAction(tr("重命名"), this, [this, internalBookPath]() {
        emit requestRenameBook(internalBookPath);
    });
    if (!isFolder) {
        menu.addAction(tr("移动到合集"), this, [this, internalBookPath]() {
            emit requestMoveBookToCollection(internalBookPath);
        });
    }
    menu.addSeparator();
    menu.addAction(tr("删除"), this, [this, internalBookPath]() {
        emit requestDeleteBook(internalBookPath);
    });
    menu.exec(globalPos);
}

void HomePage::applyTheme(int themeMode)
{
    m_themeMode = themeMode;
    refreshSearchBoxChrome();
    for (QWidget *card : m_recentCards) {
        refreshCardTheme(static_cast<QFrame *>(card));
    }
    for (QWidget *card : m_allCards) {
        refreshCardTheme(static_cast<QFrame *>(card));
    }
}

void HomePage::refreshSearchBoxChrome()
{
    const AppShellColors colors = AppTheme::appShellColors(m_themeMode);
    const QIcon searchIcon = loadSvgIcon(
        QStringLiteral(":/icon/search.svg"),
        QStringLiteral("search.svg"),
        16,
        colors.textMuted);

    const QList<QAction *> actions = ui->searchEdit->actions();
    for (QAction *action : actions) {
        if (action->property("isSearchIcon").toBool()) {
            ui->searchEdit->removeAction(action);
            action->deleteLater();
        }
    }

    auto *searchAction = new QAction(searchIcon, QString(), ui->searchEdit);
    searchAction->setProperty("isSearchIcon", true);
    ui->searchEdit->addAction(searchAction, QLineEdit::LeadingPosition);

    QPalette palette = ui->searchEdit->palette();
    palette.setColor(QPalette::PlaceholderText, QColor(colors.textMuted));
    palette.setColor(QPalette::Text, QColor(colors.text));
    palette.setColor(QPalette::Base, QColor(colors.card));
    ui->searchEdit->setPalette(palette);
}

void HomePage::refreshCardTheme(QFrame *card)
{
    if (card == nullptr) {
        return;
    }

    static_cast<BookCard *>(card)->applyTheme(m_themeMode);

    for (QObject *child : card->children()) {
        if (child->objectName() == QLatin1String("bookCover")) {
            static_cast<BookCoverLabel *>(child)->setThemeMode(m_themeMode);
            break;
        }
    }
    for (QLabel *label : card->findChildren<QLabel *>()) {
        if (label->maximumHeight() == 36) {
            label->setStyleSheet(AppTheme::bookCardNameStylesheet(m_themeMode));
        }
    }
}

void HomePage::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    m_resizeTimer->start();
}

void HomePage::relayoutBooks()
{
    if (this->width() <= 0) return;

    int availableWidth = this->width() - 80 - 20;
    if (availableWidth <= 0) availableWidth = 148;

    const int cardWidth = 148;
    const int spacing = 20;
    // 目标：一行尽量容纳 5 本
    const int columns = qMax(1, (availableWidth + spacing) / (cardWidth + spacing));

    clearLayout(ui->gridLayout_recent);
    int currentCols = ui->gridLayout_recent->columnCount();
    for (int i = 0; i < currentCols; ++i) {
        ui->gridLayout_recent->setColumnStretch(i, 0);
    }

    int row = 0, col = 0;
    for (QWidget *card : m_recentCards) {
        if (!card->property("matchSearch").toBool()) continue;
        card->show();
        ui->gridLayout_recent->addWidget(card, row, col);
        col++;
        if (col >= columns) {
            col = 0;
            row++;
        }
    }
    ui->gridLayout_recent->setColumnStretch(columns, 1);

    clearLayout(ui->gridLayout_all);
    currentCols = ui->gridLayout_all->columnCount();
    for (int i = 0; i < currentCols; ++i) {
        ui->gridLayout_all->setColumnStretch(i, 0);
    }

    row = 0; col = 0;
    for (QWidget *card : m_allCards) {
        if (!card->property("matchSearch").toBool()) continue;
        card->show();
        ui->gridLayout_all->addWidget(card, row, col);
        col++;
        if (col >= columns) {
            col = 0;
            row++;
        }
    }
    ui->gridLayout_all->setColumnStretch(columns, 1);
}
