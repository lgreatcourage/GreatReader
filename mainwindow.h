#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include <QPoint>
#include <QRect>
#include <QStringList>
#include "appsettings.h"

class HomePage;
class AddBookPage;
class FolderBookPage;
class MyReader;
class SettingsPage;
class QSystemTrayIcon;
class QMenu;
class QAction;

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);
    ~MainWindow() override;

    /** 从托盘/第二实例启动时前置主窗口 */
    void showMainWindowFromTray();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void changeEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;
    void closeEvent(QCloseEvent *event) override;
#ifdef Q_OS_WIN
    bool nativeEvent(const QByteArray &eventType, void *message, qintptr *result) override;
#endif

private slots:
    void showAddBookPage();
    void showHomePage();
    void showReaderPage(const QString &internalBookPath);
    void showFolderPage(const QString &folderPath);
    void showSettingsPage();
    void importSelectedBooks(const QStringList &filePaths);
    void importMultiFileBooks(const QStringList &filePaths);
    void deleteBook(const QString &internalBookPath);
    void renameBook(const QString &internalBookPath);
    void moveBookToCollection(const QString &internalBookPath);
    void addBooksToFolder(const QString &folderPath);
    void quitApplication();

private:
    void loadLibraryFromDisk();
    void refreshHomePage();
    void refreshCurrentViews();
    void applyAppSettings(const AppSettings &settings);
    void setupWindowChrome();
    void setupSystemTray();
    void hideToTray();
    void updateMaximizeButton();
    void toggleMaximizeRestore();
    bool windowLooksMaximized() const;
    void maximizeToCurrentScreen();
    void restoreFromMaximized();
    void checkStartupHotkeys();
    QString importOneBookFile(const QString &sourcePath, const QString &targetDirPath);
    bool rewriteHtmlAssetFolderName(const QString &htmlFilePath,
                                    const QString &oldBaseName,
                                    const QString &newBaseName);

    Ui::MainWindow *ui;
    HomePage *homePage;
    AddBookPage *addBookPage;
    FolderBookPage *folderBookPage;
    MyReader *myReader;
    SettingsPage *settingsPage;
    QSystemTrayIcon *m_trayIcon = nullptr;
    QMenu *m_trayMenu = nullptr;
    QStringList selectedBookPaths;
    bool m_titleDragging = false;
    QPoint m_titleDragOffset;
    bool m_geometryMaximized = false;
    QRect m_normalGeometry;
    bool m_forceQuit = false;
    bool m_trayHintShown = false;
};
#endif // MAINWINDOW_H
