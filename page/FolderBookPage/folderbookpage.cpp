#include "folderbookpage.h"
#include "ui_folderbookpage.h"
#include "../../apptheme.h"
#include "../../booklibraryutils.h"
#include "../../iconutils.h"

#include <QColor>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QFrame>
#include <QGridLayout>
#include <QImage>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QPixmap>
#include <QPushButton>
#include <QVBoxLayout>
#include <functional>

namespace {

static QPixmap chapterCoverPixmap()
{
    static QPixmap cached;
    if (!cached.isNull()) {
        return cached;
    }

    QImage image(QStringLiteral(":/covers/default_book_cover.png"));
    if (image.isNull()) {
        const QDir appDir(QCoreApplication::applicationDirPath());
        const QStringList candidates = {
            appDir.filePath(QStringLiteral("covers/default_book_cover.png")),
            appDir.filePath(QStringLiteral("../resources/covers/default_book_cover.png")),
            appDir.filePath(QStringLiteral("../../resources/covers/default_book_cover.png")),
            QStringLiteral("resources/covers/default_book_cover.png"),
        };
        for (const QString &path : candidates) {
            if (image.load(path)) {
                break;
            }
        }
    }
    if (!image.isNull()) {
        cached = QPixmap::fromImage(image.scaledToWidth(148, Qt::SmoothTransformation));
    }
    return cached;
}

class ChapterCoverLabel : public QWidget
{
public:
    explicit ChapterCoverLabel(QWidget *parent = nullptr)
        : QWidget(parent)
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

        const QPixmap pixmap = chapterCoverPixmap();
        if (pixmap.isNull()) {
            const AppShellColors colors = AppTheme::appShellColors(m_themeMode);
            painter.setPen(QColor(colors.textMuted));
            painter.drawText(rect(), Qt::AlignCenter, QStringLiteral("Great"));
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
};

class ChapterCard : public QFrame
{
public:
    explicit ChapterCard(int themeMode, QWidget *parent = nullptr)
        : QFrame(parent)
    {
        setObjectName(QStringLiteral("ChapterCard"));
        setCursor(Qt::PointingHandCursor);
        setMinimumSize(148, 230);
        setMaximumSize(148, 230);
        setStyleSheet(AppTheme::bookCardStylesheet(themeMode)
                          .replace(QStringLiteral("BookCard"), QStringLiteral("ChapterCard")));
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
};

} // namespace

FolderBookPage::FolderBookPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::FolderBookPage)
{
    ui->setupUi(this);
    connect(ui->returnHomePageButton, &QPushButton::clicked, this, &FolderBookPage::requestHomePage);
    connect(ui->addBooksButton, &QPushButton::clicked, this, [this]() {
        if (!m_folderPath.isEmpty()) {
            emit requestAddBooksToFolder(m_folderPath);
        }
    });
    applyTheme(1);
}

FolderBookPage::~FolderBookPage()
{
    delete ui;
}

void FolderBookPage::applyTheme(int themeMode)
{
    m_themeMode = themeMode;
    setStyleSheet(QString());
    const AppShellColors colors = AppTheme::appShellColors(themeMode);
    ui->returnHomePageButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/return.svg"), QStringLiteral("return.svg"), 16, colors.accent));
    ui->returnHomePageButton->setIconSize(QSize(16, 16));
    ui->folderTitleLabel->setStyleSheet(
        QStringLiteral("font-size: 18px; font-weight: bold; color: %1;").arg(colors.text));
    ui->chapterCountLabel->setStyleSheet(
        QStringLiteral("font-size: 13px; color: %1;").arg(colors.textMuted));
    ui->emptyLabel->setStyleSheet(
        QStringLiteral("font-size: 14px; color: %1;").arg(colors.textMuted));
    rebuildChapterList();
}

void FolderBookPage::setFolder(const QString &folderPath, const QString &title)
{
    m_folderPath = folderPath;
    ui->folderTitleLabel->setText(title);
    rebuildChapterList();
}

void FolderBookPage::reload()
{
    ui->folderTitleLabel->setText(displayNameFromLibraryPath(m_folderPath));
    rebuildChapterList();
}

void FolderBookPage::clearChapterList()
{
    QLayout *layout = ui->chapterGridLayout;
    while (QLayoutItem *item = layout->takeAt(0)) {
        if (QWidget *widget = item->widget()) {
            widget->deleteLater();
        }
        delete item;
    }
}

void FolderBookPage::showChapterContextMenu(QWidget *card, const QPoint &globalPos, const QString &chapterPath)
{
    Q_UNUSED(card);
    QMenu menu(this);
    menu.addAction(tr("重命名"), this, [this, chapterPath]() {
        emit requestRenameBook(chapterPath);
    });
    menu.addAction(tr("移动到合集"), this, [this, chapterPath]() {
        emit requestMoveBookToCollection(chapterPath);
    });
    menu.addSeparator();
    menu.addAction(tr("删除"), this, [this, chapterPath]() {
        emit requestDeleteBook(chapterPath);
    });
    menu.exec(globalPos);
}

void FolderBookPage::rebuildChapterList()
{
    clearChapterList();
    const QStringList chapters = listChapterFiles(m_folderPath);
    ui->chapterCountLabel->setText(tr("%1 个章节").arg(chapters.size()));
    ui->emptyLabel->setVisible(chapters.isEmpty());
    ui->chapterGridHost->setVisible(!chapters.isEmpty());

    const int availableWidth = qMax(200, width() - 80);
    constexpr int cardWidth = 148;
    constexpr int spacing = 20;
    const int columns = qMax(1, (availableWidth + spacing) / (cardWidth + spacing));
    int index = 0;
    for (const QString &chapterPath : chapters) {
        const QString title = displayNameFromLibraryPath(chapterPath);
        auto *card = new ChapterCard(m_themeMode, ui->chapterGridHost);
        card->setContextMenuPolicy(Qt::CustomContextMenu);
        auto *layout = new QVBoxLayout(card);
        layout->setContentsMargins(0, 0, 0, 8);
        layout->setSpacing(8);

        auto *cover = new ChapterCoverLabel(card);
        cover->setThemeMode(m_themeMode);

        auto *nameLabel = new QLabel(title, card);
        nameLabel->setAlignment(Qt::AlignCenter);
        nameLabel->setWordWrap(true);
        nameLabel->setMaximumHeight(36);
        nameLabel->setAttribute(Qt::WA_TransparentForMouseEvents);
        nameLabel->setStyleSheet(AppTheme::bookCardNameStylesheet(m_themeMode));

        layout->addWidget(cover);
        layout->addWidget(nameLabel);

        card->onClicked = [this, chapterPath]() {
            emit requestOpenBook(chapterPath);
        };
        connect(card, &QWidget::customContextMenuRequested, this,
                [this, card, chapterPath](const QPoint &pos) {
                    showChapterContextMenu(card, card->mapToGlobal(pos), chapterPath);
                });

        ui->chapterGridLayout->addWidget(card, index / columns, index % columns, Qt::AlignLeft | Qt::AlignTop);
        ++index;
    }
}
