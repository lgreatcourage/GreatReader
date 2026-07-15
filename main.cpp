#include "mainwindow.h"
#include "appsettings.h"
#include "apptheme.h"
#include "iconutils.h"

#include <QApplication>
#include <QLocalServer>
#include <QLocalSocket>
#include <QLocale>
#include <QTranslator>

namespace {

constexpr char kSingleInstanceServer[] = "GreatReader_SingleInstance_v1";

bool notifyRunningInstance()
{
    QLocalSocket socket;
    socket.connectToServer(QLatin1String(kSingleInstanceServer));
    if (!socket.waitForConnected(300)) {
        return false;
    }
    socket.write("activate\n");
    socket.flush();
    socket.waitForBytesWritten(300);
    socket.disconnectFromServer();
    return true;
}

} // namespace

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("GreatReader");
    a.setOrganizationName("GreatReader");
    a.setApplicationVersion("1.0.0");
    // 关闭主窗口后仍可保留托盘与桌面歌词
    a.setQuitOnLastWindowClosed(false);

    // 已有实例：激活窗口后退出，避免重复打开
    if (notifyRunningInstance()) {
        return 0;
    }

    QLocalServer::removeServer(QLatin1String(kSingleInstanceServer));
    QLocalServer singleInstanceServer;
    if (!singleInstanceServer.listen(QLatin1String(kSingleInstanceServer))) {
        // 启动竞态：另一进程抢先监听，转发激活后退出
        if (notifyRunningInstance()) {
            return 0;
        }
    }

    const QIcon appLogoIcon = loadAppLogoIcon();
    if (!appLogoIcon.isNull()) {
        a.setWindowIcon(appLogoIcon);
    }

    AppTheme::applyApplicationTheme(a, AppSettings::load().reading.themeMode);

    QTranslator translator;
    const QStringList uiLanguages = QLocale::system().uiLanguages();
    for (const QString &locale : uiLanguages) {
        const QString baseName = "GreatReader_" + QLocale(locale).name();
        if (translator.load(":/i18n/" + baseName) || translator.load(baseName)) {
            a.installTranslator(&translator);
            break;
        }
    }

    MainWindow w;
    QObject::connect(&singleInstanceServer, &QLocalServer::newConnection, &w, [&]() {
        while (QLocalSocket *client = singleInstanceServer.nextPendingConnection()) {
            client->deleteLater();
            w.showMainWindowFromTray();
        }
    });

    w.show();
    return QCoreApplication::exec();
}
