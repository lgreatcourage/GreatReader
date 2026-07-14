#include "mainwindow.h"
#include "appsettings.h"
#include "apptheme.h"
#include "iconutils.h"

#include <QApplication>
#include <QLocale>
#include <QTranslator>

int main(int argc, char *argv[])
{
    QApplication a(argc, argv);
    a.setApplicationName("GreatReader");
    a.setOrganizationName("GreatReader");
    a.setApplicationVersion("1.0.0");
    // 关闭主窗口后仍可保留托盘与桌面歌词
    a.setQuitOnLastWindowClosed(false);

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
    w.show();
    return QCoreApplication::exec();
}
