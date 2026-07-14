#ifndef APPTHEME_H
#define APPTHEME_H

#include <QApplication>
#include <QString>

struct AppShellColors {
    QString window;
    QString card;
    QString cardHover;
    QString border;
    QString text;
    QString textSecondary;
    QString textMuted;
    QString accent;
    QString accentHover;
    QString accentPressed;
    QString onAccent;
    QString scrollbarTrack;
    QString navHover;
    QString lockButtonBg;
    QString lockButtonBorder;
};

namespace AppTheme {

AppShellColors appShellColors(int themeMode);
QString buildGlobalStylesheet(int themeMode);
QString bookCardStylesheet(int themeMode);
QString bookCardNameStylesheet(int themeMode);
QString bookCardDeleteStylesheet(int themeMode);
QString readerShellBarStylesheet(int themeMode);
QString settingsPageStylesheet(int themeMode);

void applyApplicationTheme(QApplication &app, int themeMode);

} // namespace AppTheme

#endif // APPTHEME_H
