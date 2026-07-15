#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "apptheme.h"
#include "booklibraryutils.h"
#include "hotkeymanager.h"
#include "iconutils.h"
#include "./page/HomePage/homepage.h"
#include "./page/AddBookPage/addbookpage.h"
#include "./page/FolderBookPage/folderbookpage.h"
#include "./page/MyReader/myreader.h"
#include "./page/SettingsPage/settingspage.h"
#include "booktextloader.h"
#include <QCloseEvent>
#include <QCoreApplication>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScreen>
#include <QSettings>
#include <QStandardPaths>
#include <QStyle>
#include <QSystemTrayIcon>
#include <QTimer>
#include <QUuid>
#include <QVBoxLayout>

#ifdef Q_OS_WIN
#include <windows.h>
#include <windowsx.h>
#endif

namespace {
constexpr int kMaxRecentBooksStored = 200;

class HotkeyConflictDialog : public QDialog
{
public:
    HotkeyConflictDialog(const QStringList &conflictLines, int themeMode, QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setModal(true);
        setAttribute(Qt::WA_TranslucentBackground, false);
        setFixedWidth(360);

        const AppShellColors colors = AppTheme::appShellColors(themeMode);
        setStyleSheet(QStringLiteral(
            "QDialog {"
            "  background-color: %1;"
            "  border: 1px solid %2;"
            "  border-radius: 10px;"
            "}"
            "QLabel#conflictTitle {"
            "  color: %3;"
            "  font-size: 15px;"
            "  font-weight: bold;"
            "  font-family: 'Microsoft YaHei', 'Segoe UI', sans-serif;"
            "}"
            "QLabel#conflictSubtitle {"
            "  color: %4;"
            "  font-size: 12px;"
            "  font-family: 'Microsoft YaHei', 'Segoe UI', sans-serif;"
            "}"
            "QLabel#conflictBody {"
            "  color: %5;"
            "  font-size: 12px;"
            "  font-family: 'Microsoft YaHei', 'Segoe UI', sans-serif;"
            "  background-color: %6;"
            "  border: 1px solid %2;"
            "  border-radius: 6px;"
            "  padding: 8px 10px;"
            "}"
            "QPushButton#laterButton {"
            "  background-color: %6;"
            "  color: %4;"
            "  border: 1px solid %2;"
            "  border-radius: 6px;"
            "  padding: 4px 14px;"
            "  font-size: 12px;"
            "  min-width: 68px;"
            "  min-height: 28px;"
            "  max-height: 28px;"
            "}"
            "QPushButton#laterButton:hover {"
            "  color: %3;"
            "  border-color: %3;"
            "  background-color: %7;"
            "}"
            "QPushButton#goSettingsButton {"
            "  background-color: %3;"
            "  color: %8;"
            "  border: none;"
            "  border-radius: 6px;"
            "  padding: 4px 14px;"
            "  font-size: 12px;"
            "  font-weight: bold;"
            "  min-width: 68px;"
            "  min-height: 28px;"
            "  max-height: 28px;"
            "}"
            "QPushButton#goSettingsButton:hover { background-color: %9; }"
            "QPushButton#goSettingsButton:pressed { background-color: %10; }"
        ).arg(colors.card,
              colors.border,
              colors.accent,
              colors.textSecondary,
              colors.text,
              colors.window,
              colors.cardHover,
              colors.onAccent,
              colors.accentHover,
              colors.accentPressed));

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(16, 16, 16, 14);
        root->setSpacing(10);

        auto *title = new QLabel(tr("快捷键冲突"), this);
        title->setObjectName(QStringLiteral("conflictTitle"));

        auto *subtitle = new QLabel(
            tr("检测到部分快捷键不可用，建议前往设置更换组合键。"), this);
        subtitle->setObjectName(QStringLiteral("conflictSubtitle"));
        subtitle->setWordWrap(true);

        auto *body = new QLabel(conflictLines.join(QLatin1Char('\n')), this);
        body->setObjectName(QStringLiteral("conflictBody"));
        body->setWordWrap(true);
        body->setTextInteractionFlags(Qt::TextSelectableByMouse);

        auto *actions = new QHBoxLayout;
        actions->setSpacing(8);
        actions->addStretch();

        auto *laterButton = new QPushButton(tr("稍后"), this);
        laterButton->setObjectName(QStringLiteral("laterButton"));
        laterButton->setCursor(Qt::PointingHandCursor);

        auto *goSettingsButton = new QPushButton(tr("去设置"), this);
        goSettingsButton->setObjectName(QStringLiteral("goSettingsButton"));
        goSettingsButton->setCursor(Qt::PointingHandCursor);
        goSettingsButton->setDefault(true);

        actions->addWidget(laterButton);
        actions->addWidget(goSettingsButton);

        root->addWidget(title);
        root->addWidget(subtitle);
        root->addWidget(body);
        root->addLayout(actions);

        connect(laterButton, &QPushButton::clicked, this, &QDialog::reject);
        connect(goSettingsButton, &QPushButton::clicked, this, &QDialog::accept);
    }
};

class NameInputDialog : public QDialog
{
public:
    NameInputDialog(const QString &titleText,
                    const QString &hintText,
                    const QString &defaultName,
                    int themeMode,
                    QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowFlags(Qt::Dialog | Qt::FramelessWindowHint);
        setModal(true);
        setAttribute(Qt::WA_TranslucentBackground, false);
        setFixedWidth(380);

        const AppShellColors colors = AppTheme::appShellColors(themeMode);
        setStyleSheet(QStringLiteral(
            "QDialog {"
            "  background-color: %1;"
            "  border: 1px solid %2;"
            "  border-radius: 10px;"
            "}"
            "QLabel#collectionTitle {"
            "  color: %3;"
            "  font-size: 15px;"
            "  font-weight: bold;"
            "}"
            "QLabel#collectionHint {"
            "  color: %4;"
            "  font-size: 12px;"
            "}"
            "QLineEdit#collectionEdit {"
            "  border: 1px solid %2;"
            "  border-radius: 6px;"
            "  padding: 8px 10px;"
            "  font-size: 13px;"
            "  background-color: %5;"
            "  color: %6;"
            "  selection-background-color: %3;"
            "  selection-color: %7;"
            "}"
            "QLineEdit#collectionEdit:focus { border-color: %3; }"
            "QPushButton#cancelCollectionButton {"
            "  background-color: %1;"
            "  color: %4;"
            "  border: 1px solid %2;"
            "  border-radius: 6px;"
            "  padding: 6px 16px;"
            "  font-size: 12px;"
            "  min-width: 72px;"
            "}"
            "QPushButton#cancelCollectionButton:hover {"
            "  color: %3;"
            "  border-color: %3;"
            "  background-color: %8;"
            "}"
            "QPushButton#confirmCollectionButton {"
            "  background-color: %3;"
            "  color: %7;"
            "  border: none;"
            "  border-radius: 6px;"
            "  padding: 6px 16px;"
            "  font-size: 12px;"
            "  font-weight: bold;"
            "  min-width: 72px;"
            "}"
            "QPushButton#confirmCollectionButton:hover { background-color: %9; }"
            "QPushButton#confirmCollectionButton:pressed { background-color: %10; }"
        ).arg(colors.card,
              colors.border,
              colors.accent,
              colors.textSecondary,
              colors.window,
              colors.text,
              colors.onAccent,
              colors.cardHover,
              colors.accentHover,
              colors.accentPressed));

        auto *root = new QVBoxLayout(this);
        root->setContentsMargins(18, 18, 18, 16);
        root->setSpacing(12);

        auto *title = new QLabel(titleText, this);
        title->setObjectName(QStringLiteral("collectionTitle"));

        auto *hint = new QLabel(hintText, this);
        hint->setObjectName(QStringLiteral("collectionHint"));
        hint->setWordWrap(true);

        m_edit = new QLineEdit(defaultName, this);
        m_edit->setObjectName(QStringLiteral("collectionEdit"));
        m_edit->setClearButtonEnabled(true);
        m_edit->selectAll();

        auto *actions = new QHBoxLayout;
        actions->setSpacing(8);
        actions->addStretch();

        auto *cancelButton = new QPushButton(tr("取消"), this);
        cancelButton->setObjectName(QStringLiteral("cancelCollectionButton"));
        cancelButton->setCursor(Qt::PointingHandCursor);

        auto *confirmButton = new QPushButton(tr("确定"), this);
        confirmButton->setObjectName(QStringLiteral("confirmCollectionButton"));
        confirmButton->setCursor(Qt::PointingHandCursor);
        confirmButton->setDefault(true);

        actions->addWidget(cancelButton);
        actions->addWidget(confirmButton);

        root->addWidget(title);
        root->addWidget(hint);
        root->addWidget(m_edit);
        root->addLayout(actions);

        connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
        connect(confirmButton, &QPushButton::clicked, this, [this]() {
            if (m_edit->text().trimmed().isEmpty()) {
                return;
            }
            accept();
        });
        connect(m_edit, &QLineEdit::returnPressed, confirmButton, &QPushButton::click);
    }

    QString value() const
    {
        return m_edit->text().trimmed();
    }

private:
    QLineEdit *m_edit = nullptr;
};

using CollectionNameDialog = NameInputDialog;

QStringList loadRecentBooks()
{
    QSettings settings;
    return settings.value("library/recentBooks").toStringList();
}

void saveRecentBooks(const QStringList &paths)
{
    QSettings settings;
    settings.setValue("library/recentBooks", paths);
}

void addToRecentBooks(const QString &bookPath)
{
    QStringList recent = loadRecentBooks();
    const QString booksRoot = booksRootPath();
    const QString folder = multiBookFolderForFile(bookPath, booksRoot);
    if (!folder.isEmpty()) {
        for (int i = recent.size() - 1; i >= 0; --i) {
            if (QString::compare(multiBookFolderForFile(recent.at(i), booksRoot),
                                 folder,
                                 Qt::CaseInsensitive) == 0) {
                recent.removeAt(i);
            }
        }
    } else {
        recent.removeAll(bookPath);
    }
    recent.prepend(bookPath);
    // 首页只显示前几本；这里保留更长列表，阅读进度本身另存在 reading/progress/
    while (recent.size() > kMaxRecentBooksStored) {
        recent.removeLast();
    }
    saveRecentBooks(recent);
}

void removeFromRecentBooks(const QString &bookPath)
{
    QStringList recent = loadRecentBooks();
    recent.removeAll(bookPath);
    saveRecentBooks(recent);
}

void removeFolderFromRecentBooks(const QString &folderPath)
{
    const QString cleanedFolder = QDir::cleanPath(folderPath);
    const QString booksRoot = booksRootPath();
    QStringList recent = loadRecentBooks();
    for (int i = recent.size() - 1; i >= 0; --i) {
        if (QString::compare(multiBookFolderForFile(recent.at(i), booksRoot),
                             cleanedFolder,
                             Qt::CaseInsensitive) == 0) {
            recent.removeAt(i);
        }
    }
    saveRecentBooks(recent);
}

void migrateReadingProgressKey(const QString &oldPath, const QString &newPath)
{
    if (oldPath.isEmpty() || newPath.isEmpty() || oldPath == newPath) {
        return;
    }
    QSettings settings;
    const QString oldKey = QStringLiteral("reading/progress/") + oldPath;
    const QString newKey = QStringLiteral("reading/progress/") + newPath;
    if (settings.contains(oldKey)) {
        settings.setValue(newKey, settings.value(oldKey));
        settings.remove(oldKey);
    }
}

void migratePathReferences(const QString &oldPath, const QString &newPath)
{
    if (oldPath.isEmpty() || newPath.isEmpty() || oldPath == newPath) {
        return;
    }

    QStringList recent = loadRecentBooks();
    for (QString &path : recent) {
        if (QString::compare(path, oldPath, Qt::CaseInsensitive) == 0) {
            path = newPath;
        }
    }
    saveRecentBooks(recent);
    migrateReadingProgressKey(oldPath, newPath);
}

QString sanitizeLibraryName(QString name)
{
    name = name.trimmed();
    name.replace(QRegularExpression(QStringLiteral(R"([\\/:*?"<>|])")), QStringLiteral("_"));
    while (name.endsWith(QLatin1Char(' ')) || name.endsWith(QLatin1Char('.'))) {
        name.chop(1);
    }
    if (name.size() > 60) {
        name = name.left(60);
    }
    return name;
}
} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , homePage(nullptr)
    , addBookPage(nullptr)
    , folderBookPage(nullptr)
    , myReader(nullptr)
    , settingsPage(nullptr)
{
    ui->setupUi(this);
    menuBar()->hide();
    statusBar()->hide();
    setupWindowChrome();
    setupSystemTray();

    homePage = new HomePage(this);
    ui->stackedWidget -> addWidget(homePage);
    ui->stackedWidget -> setCurrentWidget(homePage);
    addBookPage = new AddBookPage(this);
    ui->stackedWidget->addWidget(addBookPage);
    folderBookPage = new FolderBookPage(this);
    ui->stackedWidget->addWidget(folderBookPage);
    myReader = new MyReader(this);
    ui->stackedWidget->addWidget(myReader);
    settingsPage = new SettingsPage(this);
    ui->stackedWidget->addWidget(settingsPage);
    connect(homePage, &HomePage::requestAddBookPage,
            this, &MainWindow::showAddBookPage);
    connect(homePage, &HomePage::requestSettingsPage,
            this, &MainWindow::showSettingsPage);
    connect(addBookPage, &AddBookPage::requestHomePage,
            this, &MainWindow::showHomePage);
    connect(addBookPage, &AddBookPage::booksSelected,
            this, &MainWindow::importSelectedBooks);
    connect(addBookPage, &AddBookPage::multiBooksSelected,
            this, &MainWindow::importMultiFileBooks);
    connect(homePage, &HomePage::requestOpenBook,
            this, &MainWindow::showReaderPage);
    connect(homePage, &HomePage::requestOpenFolder,
            this, &MainWindow::showFolderPage);
    connect(homePage, &HomePage::requestDeleteBook, this, &MainWindow::deleteBook);
    connect(homePage, &HomePage::requestRenameBook, this, &MainWindow::renameBook);
    connect(homePage, &HomePage::requestMoveBookToCollection,
            this, &MainWindow::moveBookToCollection);
    connect(folderBookPage, &FolderBookPage::requestHomePage,
            this, &MainWindow::showHomePage);
    connect(folderBookPage, &FolderBookPage::requestOpenBook,
            this, &MainWindow::showReaderPage);
    connect(folderBookPage, &FolderBookPage::requestDeleteBook,
            this, &MainWindow::deleteBook);
    connect(folderBookPage, &FolderBookPage::requestRenameBook,
            this, &MainWindow::renameBook);
    connect(folderBookPage, &FolderBookPage::requestMoveBookToCollection,
            this, &MainWindow::moveBookToCollection);
    connect(folderBookPage, &FolderBookPage::requestAddBooksToFolder,
            this, &MainWindow::addBooksToFolder);
    connect(myReader, &MyReader::requestHomePage,
            this, &MainWindow::showHomePage);
    connect(myReader, &MyReader::requestActivateReader, this, [this]() {
        ui->stackedWidget->setCurrentWidget(myReader);
        showMainWindowFromTray();
    });
    connect(settingsPage, &SettingsPage::requestHomePage,
            this, &MainWindow::showHomePage);
    connect(settingsPage, &SettingsPage::settingsApplied,
            this, &MainWindow::applyAppSettings);

    applyAppSettings(AppSettings::load());
    loadLibraryFromDisk();
    QTimer::singleShot(0, this, &MainWindow::checkStartupHotkeys);
}

void MainWindow::checkStartupHotkeys()
{
    const AppSettings settings = AppSettings::load();
    HotkeyManager::instance().ensureNativeWindow();
    const QVector<HotkeyConflict> conflicts =
        HotkeyManager::instance().checkStartupConflicts(settings.shortcuts);

    if (conflicts.isEmpty()) {
        return;
    }

    QStringList lines;
    for (const HotkeyConflict &conflict : conflicts) {
        QString text = conflict.message;
        if (text.startsWith(QStringLiteral("提示："))) {
            text = text.mid(QStringLiteral("提示：").size());
        }
        lines.append(QStringLiteral("• %1").arg(text));
    }

    const int themeMode = AppSettings::load().reading.themeMode;
    HotkeyConflictDialog dialog(lines, themeMode, this);
    if (dialog.exec() == QDialog::Accepted) {
        settingsPage->openShortcutSection();
        ui->stackedWidget->setCurrentWidget(settingsPage);
    }
}

void MainWindow::applyAppSettings(const AppSettings &settings)
{
    AppTheme::applyApplicationTheme(*qApp, settings.reading.themeMode);
    homePage->applyTheme(settings.reading.themeMode);
    addBookPage->applyTheme(settings.reading.themeMode);
    folderBookPage->applyTheme(settings.reading.themeMode);
    settingsPage->applyTheme(settings.reading.themeMode);
    HotkeyManager::instance().setShortcuts(settings.shortcuts);
    myReader->applyAppSettings(settings);
}

void MainWindow::setupWindowChrome()
{
    setWindowFlags(windowFlags() | Qt::FramelessWindowHint | Qt::Window);
    setAttribute(Qt::WA_TranslucentBackground, false);

    ui->titleDragArea->setCursor(Qt::ArrowCursor);
    ui->titleDragArea->installEventFilter(this);

    const QIcon appLogoIcon = loadAppLogoIcon();
    if (!appLogoIcon.isNull()) {
        setWindowIcon(appLogoIcon);
        if (QApplication *application = qApp) {
            application->setWindowIcon(appLogoIcon);
        }
    }

    ui->minimizeButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/minimize.svg"), QStringLiteral("minimize.svg"), 14));
    ui->maximizeButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/maximize.svg"), QStringLiteral("maximize.svg"), 14));
    ui->closeButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/close.svg"), QStringLiteral("close.svg"), 14));
    ui->minimizeButton->setIconSize(QSize(14, 14));
    ui->maximizeButton->setIconSize(QSize(14, 14));
    ui->closeButton->setIconSize(QSize(14, 14));

    connect(ui->minimizeButton, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(ui->maximizeButton, &QPushButton::clicked, this, &MainWindow::toggleMaximizeRestore);
    connect(ui->closeButton, &QPushButton::clicked, this, &QWidget::close);

    updateMaximizeButton();
}

void MainWindow::setupSystemTray()
{
    if (!QSystemTrayIcon::isSystemTrayAvailable()) {
        return;
    }

    m_trayMenu = new QMenu(this);
    auto *showAction = m_trayMenu->addAction(tr("显示主窗口"));
    m_trayMenu->addSeparator();
    auto *quitAction = m_trayMenu->addAction(tr("退出 GreatReader"));

    connect(showAction, &QAction::triggered, this, &MainWindow::showMainWindowFromTray);
    connect(quitAction, &QAction::triggered, this, &MainWindow::quitApplication);

    m_trayIcon = new QSystemTrayIcon(this);
    QIcon trayIcon = windowIcon();
    if (trayIcon.isNull()) {
        trayIcon = loadAppLogoIcon();
    }
    if (trayIcon.isNull()) {
        trayIcon = style()->standardIcon(QStyle::SP_ComputerIcon);
    }
    m_trayIcon->setIcon(trayIcon);
    m_trayIcon->setToolTip(tr("GreatReader"));
    m_trayIcon->setContextMenu(m_trayMenu);
    m_trayIcon->show();

    connect(m_trayIcon, &QSystemTrayIcon::activated, this,
            [this](QSystemTrayIcon::ActivationReason reason) {
                if (reason == QSystemTrayIcon::Trigger
                    || reason == QSystemTrayIcon::DoubleClick) {
                    showMainWindowFromTray();
                }
            });
}

void MainWindow::hideToTray()
{
    hide();
    if (m_trayIcon != nullptr && m_trayIcon->isVisible() && !m_trayHintShown) {
        m_trayHintShown = true;
        m_trayIcon->showMessage(
            tr("GreatReader 仍在运行"),
            tr("主窗口已隐藏到托盘。桌面歌词可继续显示；右键托盘图标可退出。"),
            QSystemTrayIcon::Information,
            3000);
    }
}

void MainWindow::showMainWindowFromTray()
{
    showNormal();
    raise();
    activateWindow();
}

void MainWindow::quitApplication()
{
    m_forceQuit = true;
    close();
    QApplication::quit();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    if (!m_forceQuit && m_trayIcon != nullptr && m_trayIcon->isVisible()) {
        event->ignore();
        hideToTray();
        return;
    }
    QMainWindow::closeEvent(event);
}

bool MainWindow::windowLooksMaximized() const
{
    if (isMaximized() || m_geometryMaximized) {
        return true;
    }

    const QScreen *currentScreen = screen();
    if (currentScreen == nullptr) {
        currentScreen = QGuiApplication::screenAt(frameGeometry().center());
    }
    if (currentScreen == nullptr) {
        return false;
    }

    const QRect avail = currentScreen->availableGeometry();
    const QRect geo = geometry();
    return qAbs(geo.x() - avail.x()) <= 2
        && qAbs(geo.y() - avail.y()) <= 2
        && qAbs(geo.width() - avail.width()) <= 4
        && qAbs(geo.height() - avail.height()) <= 4;
}

void MainWindow::maximizeToCurrentScreen()
{
    if (!(windowState() & Qt::WindowMaximized) && !m_geometryMaximized) {
        m_normalGeometry = geometry();
    }

    QScreen *currentScreen = screen();
    if (currentScreen == nullptr) {
        currentScreen = QGuiApplication::screenAt(frameGeometry().center());
    }
    if (currentScreen == nullptr) {
        showMaximized();
        m_geometryMaximized = false;
        return;
    }

    // 无边框窗口在扩展屏上用 showMaximized 时，Qt 可能出现“视觉最大化但 isMaximized()=false”
    setWindowState(windowState() & ~Qt::WindowMaximized);
    setGeometry(currentScreen->availableGeometry());
    m_geometryMaximized = true;
}

void MainWindow::restoreFromMaximized()
{
    m_geometryMaximized = false;
    if (isMaximized()) {
        showNormal();
    }
    if (m_normalGeometry.isValid()) {
        setGeometry(m_normalGeometry);
    } else {
        showNormal();
    }
}

void MainWindow::toggleMaximizeRestore()
{
    if (windowLooksMaximized()) {
        restoreFromMaximized();
    } else {
        maximizeToCurrentScreen();
    }
    updateMaximizeButton();
}

void MainWindow::updateMaximizeButton()
{
    const bool maximized = windowLooksMaximized();
    const QString iconName = maximized ? QStringLiteral("recover.svg")
                                       : QStringLiteral("maximize.svg");
    const QString resourcePath = maximized ? QStringLiteral(":/icon/recover.svg")
                                           : QStringLiteral(":/icon/maximize.svg");
    ui->maximizeButton->setIcon(loadSvgIcon(resourcePath, iconName, 14));
    ui->maximizeButton->setToolTip(maximized ? tr("还原") : tr("最大化"));
}

void MainWindow::changeEvent(QEvent *event)
{
    if (event->type() == QEvent::WindowStateChange) {
        if (isMaximized()) {
            // 系统/快捷键最大化时，改由 Qt 窗口状态维护
            m_geometryMaximized = false;
        }
        // 扩展屏上 WindowStateChange 可能滞后，延迟刷新图标
        QTimer::singleShot(0, this, &MainWindow::updateMaximizeButton);
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::resizeEvent(QResizeEvent *event)
{
    QMainWindow::resizeEvent(event);
    if (!m_geometryMaximized || isMaximized()) {
        return;
    }

    const QScreen *currentScreen = screen();
    if (currentScreen == nullptr) {
        currentScreen = QGuiApplication::screenAt(frameGeometry().center());
    }
    if (currentScreen == nullptr) {
        return;
    }

    const QRect avail = currentScreen->availableGeometry();
    const QRect geo = geometry();
    const bool matches = qAbs(geo.x() - avail.x()) <= 2
        && qAbs(geo.y() - avail.y()) <= 2
        && qAbs(geo.width() - avail.width()) <= 4
        && qAbs(geo.height() - avail.height()) <= 4;
    if (!matches) {
        m_geometryMaximized = false;
        updateMaximizeButton();
    }
}

bool MainWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched != ui->titleDragArea) {
        return QMainWindow::eventFilter(watched, event);
    }

    switch (event->type()) {
    case QEvent::MouseButtonPress: {
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (mouseEvent->button() != Qt::LeftButton) {
            break;
        }
        if (windowLooksMaximized()) {
            const qreal widthRatio = mouseEvent->position().x() / qreal(ui->titleBar->width());
            restoreFromMaximized();
            updateMaximizeButton();
            const int newGlobalX = mouseEvent->globalPosition().toPoint().x()
                - int(width() * widthRatio);
            const int newGlobalY = mouseEvent->globalPosition().toPoint().y()
                - ui->titleBar->height() / 2;
            move(newGlobalX, newGlobalY);
            m_titleDragOffset = mouseEvent->globalPosition().toPoint() - frameGeometry().topLeft();
        } else {
            m_titleDragOffset = mouseEvent->globalPosition().toPoint() - frameGeometry().topLeft();
        }
        m_titleDragging = true;
        return true;
    }
    case QEvent::MouseMove: {
        if (!m_titleDragging) {
            break;
        }
        auto *mouseEvent = static_cast<QMouseEvent *>(event);
        if (!(mouseEvent->buttons() & Qt::LeftButton)) {
            m_titleDragging = false;
            break;
        }
        move(mouseEvent->globalPosition().toPoint() - m_titleDragOffset);
        return true;
    }
    case QEvent::MouseButtonRelease: {
        if (m_titleDragging) {
            m_titleDragging = false;
            return true;
        }
        break;
    }
    case QEvent::MouseButtonDblClick: {
        toggleMaximizeRestore();
        return true;
    }
    default:
        break;
    }

    return QMainWindow::eventFilter(watched, event);
}

#ifdef Q_OS_WIN
bool MainWindow::nativeEvent(const QByteArray &eventType, void *message, qintptr *result)
{
    if (eventType == "windows_generic_MSG") {
        auto *msg = static_cast<MSG *>(message);
        if (msg->message == WM_NCHITTEST && !windowLooksMaximized()) {
            const LONG borderWidth = 8;
            const long x = GET_X_LPARAM(msg->lParam);
            const long y = GET_Y_LPARAM(msg->lParam);

            RECT windowRect;
            GetWindowRect(reinterpret_cast<HWND>(winId()), &windowRect);

            const bool resizeWidth = minimumWidth() != maximumWidth();
            const bool resizeHeight = minimumHeight() != maximumHeight();

            if (resizeWidth) {
                if (x >= windowRect.left && x < windowRect.left + borderWidth) {
                    if (resizeHeight && y >= windowRect.top && y < windowRect.top + borderWidth) {
                        *result = HTTOPLEFT;
                        return true;
                    }
                    if (resizeHeight && y < windowRect.bottom && y >= windowRect.bottom - borderWidth) {
                        *result = HTBOTTOMLEFT;
                        return true;
                    }
                    *result = HTLEFT;
                    return true;
                }
                if (x < windowRect.right && x >= windowRect.right - borderWidth) {
                    if (resizeHeight && y >= windowRect.top && y < windowRect.top + borderWidth) {
                        *result = HTTOPRIGHT;
                        return true;
                    }
                    if (resizeHeight && y < windowRect.bottom && y >= windowRect.bottom - borderWidth) {
                        *result = HTBOTTOMRIGHT;
                        return true;
                    }
                    *result = HTRIGHT;
                    return true;
                }
            }

            if (resizeHeight) {
                if (y >= windowRect.top && y < windowRect.top + borderWidth) {
                    *result = HTTOP;
                    return true;
                }
                if (y < windowRect.bottom && y >= windowRect.bottom - borderWidth) {
                    *result = HTBOTTOM;
                    return true;
                }
            }
        }
    }

    return QMainWindow::nativeEvent(eventType, message, result);
}
#endif

void MainWindow::showHomePage()
{
    refreshHomePage();
    ui->stackedWidget->setCurrentWidget(homePage);
}

void MainWindow::showAddBookPage()
{
    ui->stackedWidget->setCurrentWidget(addBookPage);
}

void MainWindow::showReaderPage(const QString &internalBookPath)
{
    addToRecentBooks(internalBookPath);
    myReader->openBook(internalBookPath);
    ui->stackedWidget->setCurrentWidget(myReader);
}

void MainWindow::showFolderPage(const QString &folderPath)
{
    folderBookPage->setFolder(folderPath, displayNameFromLibraryPath(folderPath));
    ui->stackedWidget->setCurrentWidget(folderBookPage);
}

void MainWindow::addBooksToFolder(const QString &folderPath)
{
    if (folderPath.isEmpty() || !QFileInfo(folderPath).isDir()) {
        return;
    }

    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        tr("向合集添加书籍"),
        QString(),
        tr("书籍文件 (*.txt *.md *.doc *.docx *.rtf *.epub);;所有文件 (*.*)"));
    if (filePaths.isEmpty()) {
        return;
    }

    int importedCount = 0;
    QStringList failedNames;
    for (const QString &filePath : filePaths) {
        if (!importOneBookFile(filePath, folderPath).isEmpty()) {
            ++importedCount;
        } else {
            failedNames.append(QFileInfo(filePath).fileName());
        }
    }

    if (importedCount == 0) {
        QMessageBox::warning(
            this,
            tr("导入失败"),
            tr("没有成功导入任何文件。"));
        return;
    }

    refreshCurrentViews();
    if (!failedNames.isEmpty()) {
        QMessageBox::information(
            this,
            tr("部分导入成功"),
            tr("成功添加 %1 个文件，以下文件失败：\n%2")
                .arg(importedCount)
                .arg(failedNames.join(QLatin1Char('\n'))));
    }
}

void MainWindow::showSettingsPage()
{
    settingsPage->reloadSettings();
    ui->stackedWidget->setCurrentWidget(settingsPage);
}

QString MainWindow::importOneBookFile(const QString &sourcePath, const QString &targetDirPath)
{
    const QFileInfo fileInfo(sourcePath);
    const BookTextLoadResult loaded = loadBookText(sourcePath);
    if (!loaded.ok) {
        QMessageBox::warning(this,
                             tr("导入失败"),
                             tr("《%1》导入失败：%2")
                                 .arg(fileInfo.fileName(), loaded.errorMessage));
        return {};
    }

    const QString bookBase = QUuid::createUuid().toString(QUuid::WithoutBraces)
        + QStringLiteral("_") + fileInfo.completeBaseName();
    const bool saveAsHtml = loaded.hasImages && !loaded.html.isEmpty();
    const QString targetFileName = bookBase
        + (saveAsHtml ? QStringLiteral(".html") : QStringLiteral(".txt"));
    const QString targetFilePath = QDir(targetDirPath).filePath(targetFileName);

    if (saveAsHtml) {
        const QString assetsFolderName = bookBase + QStringLiteral("_files");
        const QString assetsDirPath = QDir(targetDirPath).filePath(assetsFolderName);
        QDir().mkpath(assetsDirPath);

        bool assetCopyFailed = false;
        for (auto it = loaded.assetSources.cbegin(); it != loaded.assetSources.cend(); ++it) {
            const QString destinationPath = QDir(assetsDirPath).filePath(QFileInfo(it.key()).fileName());
            if (QFileInfo::exists(destinationPath)) {
                QFile::remove(destinationPath);
            }
            if (!QFile::copy(it.value(), destinationPath)) {
                assetCopyFailed = true;
                break;
            }
        }
        if (assetCopyFailed) {
            QMessageBox::warning(this,
                                 tr("导入失败"),
                                 tr("无法复制《%1》中的图片资源。").arg(fileInfo.fileName()));
            QDir(assetsDirPath).removeRecursively();
            return {};
        }

        const QString finalizedHtml = finalizeImportedBookHtml(loaded.html,
                                                               loaded.assetSources,
                                                               assetsFolderName);
        QFile outFile(targetFilePath);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QMessageBox::warning(this,
                                 tr("导入失败"),
                                 tr("无法写入书籍文件：%1").arg(targetFileName));
            QDir(assetsDirPath).removeRecursively();
            return {};
        }
        outFile.write(finalizedHtml.toUtf8());
        outFile.close();
    } else {
        QFile outFile(targetFilePath);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QMessageBox::warning(this,
                                 tr("导入失败"),
                                 tr("无法写入书籍文件：%1").arg(targetFileName));
            return {};
        }
        outFile.write(loaded.text.toUtf8());
        outFile.close();
    }

    return targetFilePath;
}

void MainWindow::importSelectedBooks(const QStringList &filePaths)
{
    const QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir appDir(appDataPath);

    if (!appDir.exists()) {
        appDir.mkpath(".");
    }
    if (!appDir.exists("books")) {
        appDir.mkdir("books");
    }
    const QString booksDirPath = appDir.filePath("books");
    QStringList importedPaths = selectedBookPaths;

    for (const QString &filePath : filePaths) {
        const QString targetFilePath = importOneBookFile(filePath, booksDirPath);
        if (!targetFilePath.isEmpty()) {
            importedPaths.append(targetFilePath);
        }
    }
    selectedBookPaths = importedPaths;
    refreshHomePage();
    showHomePage();
}

void MainWindow::importMultiFileBooks(const QStringList &filePaths)
{
    if (filePaths.isEmpty()) {
        return;
    }

    QString defaultName = QFileInfo(filePaths.first()).completeBaseName();
    if (filePaths.size() > 1) {
        defaultName = tr("%1 等%2个文件").arg(defaultName).arg(filePaths.size());
    }

    CollectionNameDialog dialog(
        tr("合集名称"),
        tr("请输入合集名称，将在书架上显示为一个合集："),
        defaultName,
        AppSettings::load().reading.themeMode,
        this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QString collectionName = sanitizeLibraryName(dialog.value());
    if (collectionName.isEmpty()) {
        QMessageBox::warning(this, tr("导入失败"), tr("合集名称不能为空。"));
        return;
    }

    const QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir appDir(appDataPath);
    if (!appDir.exists()) {
        appDir.mkpath(".");
    }
    if (!appDir.exists("books")) {
        appDir.mkdir("books");
    }
    const QString booksDirPath = appDir.filePath("books");
    const QString folderBase = QUuid::createUuid().toString(QUuid::WithoutBraces)
        + QStringLiteral("_") + collectionName;
    const QString folderPath = QDir(booksDirPath).filePath(folderBase);
    if (!QDir(booksDirPath).mkpath(folderBase)) {
        QMessageBox::warning(this, tr("导入失败"),
                             tr("无法创建合集文件夹：\n%1").arg(folderPath));
        return;
    }

    int importedCount = 0;
    QStringList failedNames;
    for (const QString &filePath : filePaths) {
        if (!importOneBookFile(filePath, folderPath).isEmpty()) {
            ++importedCount;
        } else {
            failedNames.append(QFileInfo(filePath).fileName());
        }
    }

    if (importedCount == 0) {
        QDir(folderPath).removeRecursively();
        QMessageBox::warning(
            this,
            tr("导入失败"),
            tr("没有成功导入任何文件。\n请确认所选格式受支持（txt / md / doc / docx / rtf / epub）。"));
        return;
    }

    selectedBookPaths.append(folderPath);
    refreshHomePage();
    showHomePage();

    if (!failedNames.isEmpty()) {
        QMessageBox::information(
            this,
            tr("部分导入成功"),
            tr("成功导入 %1 个文件，以下文件失败：\n%2")
                .arg(importedCount)
                .arg(failedNames.join(QLatin1Char('\n'))));
    }
}

void MainWindow::deleteBook(const QString &internalBookPath)
{
    const QString displayName = displayNameFromLibraryPath(internalBookPath);
    const QFileInfo info(internalBookPath);
    const bool isFolder = info.isDir();

    QMessageBox::StandardButton reply;
    reply = QMessageBox::question(
        this,
        tr("删除"),
        isFolder ? tr("确定删除合集 《%1》 及其全部章节吗？").arg(displayName)
                 : tr("确定删除书籍 《%1》 吗？").arg(displayName));
    if (reply == QMessageBox::No) {
        return;
    }

    if (isFolder) {
        QDir(internalBookPath).removeRecursively();
        removeFolderFromRecentBooks(internalBookPath);
    } else {
        QFile file(internalBookPath);
        if (file.exists()) {
            file.remove();
        }

        const QString assetsDirPath = QDir(info.absolutePath())
                                          .filePath(info.completeBaseName()
                                                    + QStringLiteral("_files"));
        QDir assetsDir(assetsDirPath);
        if (assetsDir.exists()) {
            assetsDir.removeRecursively();
        }
        removeFromRecentBooks(internalBookPath);
    }

    selectedBookPaths.removeAll(internalBookPath);
    refreshCurrentViews();
}

void MainWindow::loadLibraryFromDisk()
{
    const QString booksDirPath = booksRootPath();
    QDir booksDir(booksDirPath);
    if (!booksDir.exists()) {
        selectedBookPaths.clear();
        refreshHomePage();
        return;
    }

    const QFileInfoList entries = booksDir.entryInfoList(
        QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable | QDir::NoSymLinks,
        QDir::Time | QDir::Reversed);

    QStringList paths;
    for (const QFileInfo &info : entries) {
        if (info.isDir()) {
            if (isBookAssetDirectoryName(info.fileName())) {
                continue;
            }
            paths.append(info.absoluteFilePath());
        } else {
            paths.append(info.absoluteFilePath());
        }
    }

    selectedBookPaths = paths;

    // 清理已删除书籍的阅读历史（合集内章节仍可保留为最近阅读）
    QStringList recent = loadRecentBooks();
    QStringList validRecent;
    for (const QString &path : recent) {
        if (!QFileInfo::exists(path) || QFileInfo(path).isDir()) {
            continue;
        }
        if (selectedBookPaths.contains(path, Qt::CaseInsensitive)) {
            validRecent.append(path);
            continue;
        }
        const QString folder = multiBookFolderForFile(path, booksDirPath);
        if (!folder.isEmpty() && selectedBookPaths.contains(folder, Qt::CaseInsensitive)) {
            validRecent.append(path);
        }
    }
    saveRecentBooks(validRecent);

    refreshHomePage();
}

void MainWindow::refreshHomePage()
{
    const QStringList recent = loadRecentBooks();
    homePage->setRecentBooks(recent); // HomePage 内部只展示前 5 本
    homePage->setAllBooks(selectedBookPaths);
}

void MainWindow::refreshCurrentViews()
{
    refreshHomePage();
    if (ui->stackedWidget->currentWidget() == folderBookPage
        && !folderBookPage->folderPath().isEmpty()) {
        folderBookPage->reload();
    }
}

bool MainWindow::rewriteHtmlAssetFolderName(const QString &htmlFilePath,
                                           const QString &oldBaseName,
                                           const QString &newBaseName)
{
    if (oldBaseName == newBaseName || !htmlFilePath.endsWith(QStringLiteral(".html"), Qt::CaseInsensitive)) {
        return true;
    }

    QFile file(htmlFilePath);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    QByteArray data = file.readAll();
    file.close();

    const QByteArray from = (oldBaseName + QStringLiteral("_files")).toUtf8();
    const QByteArray to = (newBaseName + QStringLiteral("_files")).toUtf8();
    data.replace(from, to);

    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    file.write(data);
    file.close();
    return true;
}

void MainWindow::renameBook(const QString &internalBookPath)
{
    const QFileInfo info(internalBookPath);
    if (!info.exists()) {
        return;
    }

    const QString oldDisplay = displayNameFromLibraryPath(internalBookPath);
    NameInputDialog dialog(
        tr("重命名"),
        tr("请输入新的名称："),
        oldDisplay,
        AppSettings::load().reading.themeMode,
        this);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }

    QString newDisplay = sanitizeLibraryName(dialog.value());
    if (newDisplay.isEmpty()) {
        QMessageBox::warning(this, tr("重命名失败"), tr("名称不能为空。"));
        return;
    }
    if (newDisplay == oldDisplay) {
        return;
    }

    static const QRegularExpression uuidPrefix(
        QStringLiteral("^([0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12})_"));

    if (info.isDir()) {
        const QRegularExpressionMatch match = uuidPrefix.match(info.fileName());
        const QString prefix = match.hasMatch()
            ? match.captured(1) + QLatin1Char('_')
            : QString();
        const QString newFolderName = prefix + newDisplay;
        const QString newFolderPath = QDir(info.absolutePath()).filePath(newFolderName);
        if (QFileInfo::exists(newFolderPath)) {
            QMessageBox::warning(this, tr("重命名失败"), tr("已存在同名合集。"));
            return;
        }

        const QStringList chapters = listChapterFiles(internalBookPath);
        if (!QDir().rename(internalBookPath, newFolderPath)) {
            QMessageBox::warning(this, tr("重命名失败"), tr("无法重命名合集文件夹。"));
            return;
        }

        for (const QString &oldChapter : chapters) {
            const QString relativeName = QFileInfo(oldChapter).fileName();
            const QString newChapter = QDir(newFolderPath).filePath(relativeName);
            migratePathReferences(oldChapter, newChapter);
        }
        selectedBookPaths.replaceInStrings(internalBookPath, newFolderPath);
        if (folderBookPage->folderPath() == internalBookPath
            || QString::compare(folderBookPage->folderPath(), internalBookPath, Qt::CaseInsensitive) == 0) {
            folderBookPage->setFolder(newFolderPath, newDisplay);
        }
        refreshCurrentViews();
        return;
    }

    const QString oldBase = info.completeBaseName();
    const QRegularExpressionMatch match = uuidPrefix.match(oldBase);
    const QString prefix = match.hasMatch()
        ? match.captured(1) + QLatin1Char('_')
        : QString();
    const QString newBase = prefix + newDisplay;
    const QString newFileName = newBase + QLatin1Char('.') + info.suffix();
    const QString newFilePath = QDir(info.absolutePath()).filePath(newFileName);
    if (QFileInfo::exists(newFilePath)) {
        QMessageBox::warning(this, tr("重命名失败"), tr("已存在同名文件。"));
        return;
    }

    const QString oldAssets = QDir(info.absolutePath()).filePath(oldBase + QStringLiteral("_files"));
    const QString newAssets = QDir(info.absolutePath()).filePath(newBase + QStringLiteral("_files"));
    if (!QFile::rename(internalBookPath, newFilePath)) {
        QMessageBox::warning(this, tr("重命名失败"), tr("无法重命名书籍文件。"));
        return;
    }
    if (QDir(oldAssets).exists()) {
        if (QFileInfo::exists(newAssets)) {
            QDir(newAssets).removeRecursively();
        }
        QDir().rename(oldAssets, newAssets);
    }
    rewriteHtmlAssetFolderName(newFilePath, oldBase, newBase);
    migratePathReferences(internalBookPath, newFilePath);

    selectedBookPaths.replaceInStrings(internalBookPath, newFilePath);
    refreshCurrentViews();
}

void MainWindow::moveBookToCollection(const QString &internalBookPath)
{
    const QFileInfo info(internalBookPath);
    if (!info.exists() || info.isDir()) {
        return;
    }

    const QString booksRoot = booksRootPath();
    QStringList folderPaths;
    QStringList folderLabels;
    for (const QString &path : selectedBookPaths) {
        if (QFileInfo(path).isDir() && !isBookAssetDirectoryName(QFileInfo(path).fileName())) {
            folderPaths.append(path);
            folderLabels.append(displayNameFromLibraryPath(path));
        }
    }

    folderLabels.prepend(tr("＋ 新建合集…"));
    bool ok = false;
    const QString chosen = QInputDialog::getItem(
        this,
        tr("移动到合集"),
        tr("选择目标合集："),
        folderLabels,
        0,
        false,
        &ok);
    if (!ok || chosen.isEmpty()) {
        return;
    }

    QString targetFolder;
    if (chosen == folderLabels.first()) {
        NameInputDialog dialog(
            tr("新建合集"),
            tr("请输入新合集名称："),
            displayNameFromLibraryPath(internalBookPath),
            AppSettings::load().reading.themeMode,
            this);
        if (dialog.exec() != QDialog::Accepted) {
            return;
        }
        QString collectionName = sanitizeLibraryName(dialog.value());
        if (collectionName.isEmpty()) {
            collectionName = QStringLiteral("合集");
        }
        const QString folderBase = QUuid::createUuid().toString(QUuid::WithoutBraces)
            + QStringLiteral("_") + collectionName;
        targetFolder = QDir(booksRoot).filePath(folderBase);
        if (!QDir().mkpath(targetFolder)) {
            QMessageBox::warning(this, tr("移动失败"), tr("无法创建合集文件夹。"));
            return;
        }
        selectedBookPaths.append(targetFolder);
    } else {
        const int index = folderLabels.indexOf(chosen) - 1;
        if (index < 0 || index >= folderPaths.size()) {
            return;
        }
        targetFolder = folderPaths.at(index);
    }

    const QString currentFolder = multiBookFolderForFile(internalBookPath, booksRoot);
    if (!currentFolder.isEmpty()
        && QString::compare(QDir::cleanPath(currentFolder),
                            QDir::cleanPath(targetFolder),
                            Qt::CaseInsensitive) == 0) {
        QMessageBox::information(this, tr("提示"), tr("该书已在所选合集中。"));
        return;
    }

    const QString destFilePath = QDir(targetFolder).filePath(info.fileName());
    if (QFileInfo::exists(destFilePath)) {
        QMessageBox::warning(this, tr("移动失败"), tr("目标合集中已存在同名文件。"));
        return;
    }

    const QString oldAssets = QDir(info.absolutePath())
                                  .filePath(info.completeBaseName() + QStringLiteral("_files"));
    const QString newAssets = QDir(targetFolder)
                                  .filePath(info.completeBaseName() + QStringLiteral("_files"));

    if (!QFile::rename(internalBookPath, destFilePath)) {
        QMessageBox::warning(this, tr("移动失败"), tr("无法移动书籍文件。"));
        return;
    }
    if (QDir(oldAssets).exists()) {
        if (QFileInfo::exists(newAssets)) {
            QDir(newAssets).removeRecursively();
        }
        if (!QDir().rename(oldAssets, newAssets)) {
            // 尽力继续，正文仍可打开纯文本；图片可能丢失
        }
    }

    migratePathReferences(internalBookPath, destFilePath);
    selectedBookPaths.removeAll(internalBookPath);

    // 若原合集已空，是否删除空合集？保留空合集更安全，用户可自行删除
    refreshCurrentViews();
}

MainWindow::~MainWindow()
{
    delete ui;
}
