#include "apptheme.h"

#include <QColor>
#include <QPalette>

namespace AppTheme {

AppShellColors appShellColors(int themeMode)
{
    AppShellColors colors;
    switch (themeMode) {
    case 0:
        colors.window = QStringLiteral("#F5F0E8");
        colors.card = QStringLiteral("#FFFFFF");
        colors.cardHover = QStringLiteral("#F0E6D2");
        colors.border = QStringLiteral("#E2D8C8");
        colors.text = QStringLiteral("#2C2820");
        colors.textSecondary = QStringLiteral("#5C5348");
        colors.textMuted = QStringLiteral("#9A8E7A");
        colors.accent = QStringLiteral("#B8935F");
        colors.accentHover = QStringLiteral("#C9A86C");
        colors.accentPressed = QStringLiteral("#A08050");
        colors.onAccent = QStringLiteral("#F5F0E8");
        colors.scrollbarTrack = QStringLiteral("#E8DFD0");
        colors.navHover = QStringLiteral("#EDE4D4");
        colors.lockButtonBg = QStringLiteral("rgba(245, 240, 232, 210)");
        colors.lockButtonBorder = QStringLiteral("rgba(184, 147, 95, 180)");
        break;
    case 1:
        colors.window = QStringLiteral("#1A1D24");
        colors.card = QStringLiteral("#262A33");
        colors.cardHover = QStringLiteral("#2E3340");
        colors.border = QStringLiteral("#3A4050");
        colors.text = QStringLiteral("#F5F0E8");
        colors.textSecondary = QStringLiteral("#B8BDC8");
        colors.textMuted = QStringLiteral("#9AA3B2");
        colors.accent = QStringLiteral("#D4B896");
        colors.accentHover = QStringLiteral("#E8CFAE");
        colors.accentPressed = QStringLiteral("#B8935F");
        colors.onAccent = QStringLiteral("#1A1D24");
        colors.scrollbarTrack = QStringLiteral("#262A33");
        colors.navHover = QStringLiteral("#1E2128");
        colors.lockButtonBg = QStringLiteral("rgba(26, 29, 36, 210)");
        colors.lockButtonBorder = QStringLiteral("rgba(212, 184, 150, 180)");
        break;
    default:
        colors.window = QStringLiteral("#F0E6D2");
        colors.card = QStringLiteral("#F7EDD8");
        colors.cardHover = QStringLiteral("#EFE2C8");
        colors.border = QStringLiteral("#D4C4A8");
        colors.text = QStringLiteral("#3D3428");
        colors.textSecondary = QStringLiteral("#6B5E4A");
        colors.textMuted = QStringLiteral("#A08050");
        colors.accent = QStringLiteral("#A08050");
        colors.accentHover = QStringLiteral("#B8935F");
        colors.accentPressed = QStringLiteral("#8A7045");
        colors.onAccent = QStringLiteral("#F0E6D2");
        colors.scrollbarTrack = QStringLiteral("#E6D8BE");
        colors.navHover = QStringLiteral("#E8DCC4");
        colors.lockButtonBg = QStringLiteral("rgba(240, 230, 210, 210)");
        colors.lockButtonBorder = QStringLiteral("rgba(160, 128, 80, 180)");
        break;
    }
    return colors;
}

static QString buildGlobalStylesheet(const AppShellColors &c)
{
    return QStringLiteral(
        "QMainWindow, QWidget { font-family: \"Microsoft YaHei\", \"Segoe UI\", sans-serif; color: %1; }"
        "QMainWindow { background-color: %2; }"

        "QWidget#titleBar { background-color: %2; border-bottom: 1px solid %9; }"
        "QWidget#titleDragArea { background: transparent; }"
        "QPushButton#minimizeButton, QPushButton#maximizeButton, QPushButton#closeButton {"
        "  border: none; background: transparent; border-radius: 0; padding: 0; min-width: 46px; min-height: 36px; }"
        "QPushButton#settingsButton { padding: 8px 18px; }"
        "QPushButton#minimizeButton:hover, QPushButton#maximizeButton:hover { background-color: %10; }"
        "QPushButton#closeButton:hover { background-color: #E81123; }"
        "QPushButton#closeButton:pressed { background-color: #C50F1F; }"

        "QScrollBar:vertical { border: none; background: %3; width: 8px; margin: 4px 2px; border-radius: 3px; }"
        "QScrollBar::groove:vertical { background: %3; border-radius: 3px; }"
        "QScrollBar::handle:vertical { background: %4; border-radius: 3px; min-height: 30px; }"
        "QScrollBar::handle:vertical:hover { background: %5; }"
        "QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; background: none; border: none; }"
        "QScrollBar:horizontal { border: none; background: %3; height: 8px; border-radius: 3px; }"
        "QScrollBar::groove:horizontal { background: %3; border-radius: 3px; }"
        "QScrollBar::handle:horizontal { background: %4; border-radius: 3px; min-width: 30px; }"
        "QScrollBar::handle:horizontal:hover { background: %5; }"
        "QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0; background: none; border: none; }"

        "QWidget#HomePage, QWidget#topBar, QWidget#scrollAreaWidgetContents { background-color: %2; }"
        "QScrollArea#scrollArea { border: none; background-color: transparent; }"
        "QLabel#titleLabel { border: none; padding: 0; margin: 0; }"
        "QPushButton#addBookButton { background-color: %4; color: %6; border: none; border-radius: 20px; padding: 8px 22px; font-size: 13px; font-weight: bold; }"
        "QPushButton#addBookButton:hover { background-color: %5; }"
        "QPushButton#addBookButton:pressed { background-color: %7; }"
        "QPushButton#settingsButton { background-color: %8; color: %4; border: 1px solid %9; border-radius: 20px; padding: 8px 18px; font-size: 13px; font-weight: bold; }"
        "QPushButton#settingsButton:hover { background-color: %10; color: %5; border-color: %4; }"
        "QLabel#label_2, QLabel#allBook { font-size: 16px; font-weight: bold; color: %4; }"
        "QLineEdit#searchEdit {"
        "  border: 1px solid %9;"
        "  border-radius: 18px;"
        "  padding: 0 12px 0 4px;"
        "  font-size: 13px;"
        "  background-color: %8;"
        "  color: %1;"
        "  selection-background-color: %7;"
        "  selection-color: %6;"
        "}"
        "QLineEdit#searchEdit:hover {"
        "  border-color: %4;"
        "  background-color: %10;"
        "}"
        "QLineEdit#searchEdit:focus {"
        "  border-color: %4;"
        "  background-color: %8;"
        "}"
        "QLabel#noBooksLabel { font-size: 14px; color: %11; }"

        "QWidget#AddBookPage, QWidget#contentWidget { background-color: %2; }"
        "QPushButton#returnHomePageButton { border: none; color: %4; font-size: 14px; padding: 6px 12px; border-radius: 8px; background: transparent; }"
        "QPushButton#returnHomePageButton:hover { background-color: %8; color: %5; }"
        "QPushButton#addBooksButton { background-color: %4; color: %6; border: none; border-radius: 16px; padding: 6px 16px; font-size: 13px; font-weight: bold; }"
        "QPushButton#addBooksButton:hover { background-color: %5; }"
        "QPushButton#addBooksButton:pressed { background-color: %7; }"
        "QLabel#addBookTitleLabel { font-size: 22px; font-weight: bold; color: %1; }"
        "QLabel#addBookSubtitleLabel { font-size: 14px; color: %11; }"
        "QFrame#addSingeFileBook, QFrame#addMultipleFileBook { background-color: %8; border: 2px dashed %9; border-radius: 16px; }"
        "QFrame#addSingeFileBook:hover, QFrame#addMultipleFileBook:hover { border-color: %4; background-color: %10; }"
        "QLabel#singleFileTitle, QLabel#multiFileTitle { font-size: 15px; font-weight: bold; color: %1; }"
        "QLabel#singleFileDesc, QLabel#multiFileDesc { font-size: 12px; color: %11; }"

        "QWidget#MyReader { background-color: %2; }"
        "QPushButton#backButton, QPushButton#desktopLyricButton { border: none; color: %4; font-size: 13px; padding: 6px 14px; border-radius: 8px; background: transparent; }"
        "QPushButton#backButton:hover, QPushButton#desktopLyricButton:hover { background-color: %8; color: %5; }"
        "QPushButton#desktopLyricButton:checked { background-color: %10; color: %4; font-weight: bold; }"
        "QLabel#bookTitleLabel { font-size: 14px; font-weight: bold; color: %4; }"
        "QLabel#chapterLabel, QLabel#progressLabel { font-size: 12px; color: %11; }"
        "QProgressBar#readingProgressBar { border: none; background-color: %9; border-radius: 3px; max-height: 4px; }"
        "QProgressBar#readingProgressBar::chunk { background-color: %4; border-radius: 3px; }"

        "QWidget#SettingsPage { background-color: %2; color: %1; }"
        "QStackedWidget#contentStack, QWidget.page { background-color: %2; }"
        "QLabel.groupTitle { font-size: 18px; font-weight: bold; color: %4; padding-bottom: 10px; border-bottom: 1px solid %9; }"
        "QWidget#SettingsPage QLabel { font-size: 14px; color: %1; }"
        "QWidget#SettingsPage QLabel.descLabel { font-size: 12px; color: %11; }"
        "QListWidget#navMenu { background-color: %8; border: none; border-right: 1px solid %9; font-size: 15px; color: %12; outline: none; }"
        "QListWidget#navMenu::item { padding: 16px 20px; border-left: 3px solid transparent; }"
        "QListWidget#navMenu::item:selected { background-color: %10; color: %4; border-left: 3px solid %4; font-weight: bold; }"
        "QListWidget#navMenu::item:hover:!selected { background-color: %13; }"
        "QWidget#SettingsPage QPushButton { background-color: %8; border: 1px solid %9; border-radius: 4px; padding: 6px 16px; color: %12; font-size: 14px; }"
        "QWidget#SettingsPage QPushButton:hover { color: %4; border-color: %4; background-color: %10; }"
        "QWidget#SettingsPage QLineEdit, QWidget#SettingsPage QComboBox, QWidget#SettingsPage QSpinBox,"
        "QWidget#SettingsPage QDoubleSpinBox, QWidget#SettingsPage QKeySequenceEdit {"
        "  border: 1px solid %9; border-radius: 4px; padding: 4px 8px; font-size: 14px; background-color: %8; color: %1; }"
        "QWidget#SettingsPage QLineEdit:focus, QWidget#SettingsPage QComboBox:focus, QWidget#SettingsPage QSpinBox:focus,"
        "QWidget#SettingsPage QKeySequenceEdit:focus { border-color: %4; }"
        "QWidget#SettingsPage QComboBox QAbstractItemView { background-color: %8; color: %1; selection-background-color: %10; selection-color: %4; }"
        "QWidget#SettingsPage QCheckBox { font-size: 14px; spacing: 8px; color: %1; }"
        "QWidget#SettingsPage QCheckBox::indicator { width: 18px; height: 18px; border-radius: 4px; border: 1px solid %9; background-color: %8; }"
        "QWidget#SettingsPage QCheckBox::indicator:checked { background-color: %4; border-color: %4; }"
        "QWidget#SettingsPage QSlider::groove:horizontal { border: none; height: 6px; background: %9; border-radius: 3px; }"
        "QWidget#SettingsPage QSlider::handle:horizontal { background: %1; border: 2px solid %4; width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; }"
        "QWidget#SettingsPage QSlider::sub-page:horizontal { background: %4; border-radius: 3px; }"
        "QFrame#previewFrame { background-color: %8; border: 1px solid %9; border-radius: 8px; }"
        "QWidget#bottomActionArea { background-color: %2; border-top: 1px solid %9; }"
        "QPushButton#saveApplyBtn { background-color: %4; color: %6; border: none; border-radius: 8px; padding: 8px 20px; font-size: 13px; font-weight: bold; }"
        "QPushButton#saveApplyBtn:hover { background-color: %5; }"
        "QPushButton#cancelBtn, QPushButton#resetBtn { background-color: %8; color: %12; border: 1px solid %9; border-radius: 8px; padding: 8px 20px; font-size: 13px; }"
        "QPushButton#cancelBtn:hover, QPushButton#resetBtn:hover { background-color: %10; color: %4; border-color: %4; }"

        "QDialog, QMessageBox { background-color: %8; color: %1; }"
        "QDialog QLabel, QMessageBox QLabel { color: %1; background: transparent; }"
        "QDialog QLineEdit, QInputDialog QLineEdit {"
        "  border: 1px solid %9; border-radius: 6px; padding: 6px 10px; font-size: 13px;"
        "  background-color: %2; color: %1; selection-background-color: %7; selection-color: %6; }"
        "QDialog QLineEdit:focus, QInputDialog QLineEdit:focus { border-color: %4; }"
        "QDialog QSpinBox, QDialog QDoubleSpinBox {"
        "  border: 1px solid %9; border-radius: 6px; padding: 4px 8px;"
        "  background-color: %2; color: %1; }"
        "QDialog QSlider::groove:horizontal {"
        "  height: 6px; background: %9; border-radius: 3px; }"
        "QDialog QSlider::handle:horizontal {"
        "  background: %4; width: 16px; height: 16px; margin: -5px 0; border-radius: 8px; }"
        "QDialog QSlider::sub-page:horizontal { background: %4; border-radius: 3px; }"
        "QDialog QPushButton, QMessageBox QPushButton, QInputDialog QPushButton {"
        "  background-color: %8; color: %1; border: 1px solid %9; border-radius: 6px;"
        "  padding: 6px 16px; min-width: 72px; font-size: 13px; }"
        "QDialog QPushButton:hover, QMessageBox QPushButton:hover, QInputDialog QPushButton:hover {"
        "  color: %4; border-color: %4; background-color: %10; }"
        "QDialog QPushButton:default, QMessageBox QPushButton:default, QInputDialog QPushButton:default {"
        "  background-color: %4; color: %6; border: none; font-weight: bold; }"
        "QDialog QPushButton:default:hover, QMessageBox QPushButton:default:hover,"
        "QInputDialog QPushButton:default:hover { background-color: %5; color: %6; }"

        "QMenu {"
        "  background-color: %8; color: %1; border: 1px solid %9; border-radius: 0;"
        "  padding: 4px 0; font-size: 13px; }"
        "QMenu::item {"
        "  background-color: transparent; color: %1; padding: 8px 28px 8px 16px;"
        "  border-radius: 0; margin: 0; }"
        "QMenu::item:selected { background-color: %10; color: %4; }"
        "QMenu::item:disabled { color: %11; }"
        "QMenu::separator { height: 1px; background: %9; margin: 4px 0; }"
        "QInputDialog QComboBox, QDialog QComboBox {"
        "  border: 1px solid %9; border-radius: 6px; padding: 4px 8px;"
        "  background-color: %2; color: %1; }"
        "QInputDialog QComboBox QAbstractItemView, QDialog QComboBox QAbstractItemView {"
        "  background-color: %8; color: %1; selection-background-color: %10; selection-color: %4;"
        "  border: 1px solid %9; }"
    ).arg(c.text, c.window, c.scrollbarTrack, c.accent, c.accentHover, c.onAccent, c.accentPressed,
          c.card, c.border, c.cardHover, c.textMuted, c.textSecondary, c.navHover);
}

QString buildGlobalStylesheet(int themeMode)
{
    return buildGlobalStylesheet(appShellColors(themeMode));
}

QString bookCardStylesheet(int themeMode)
{
    const AppShellColors c = appShellColors(themeMode);
    return QStringLiteral(
        "BookCard { background-color: %1; border: 1px solid %2; border-radius: 0px; }"
        "BookCard:hover { border-color: %3; }"
    ).arg(c.card, c.border, c.accent);
}

QString bookCardNameStylesheet(int themeMode)
{
    const AppShellColors c = appShellColors(themeMode);
    return QStringLiteral("font-size: 13px; font-weight: bold; color: %1; padding: 0 8px;").arg(c.text);
}

QString bookCardDeleteStylesheet(int themeMode)
{
    const AppShellColors c = appShellColors(themeMode);
    return QStringLiteral(
        "QPushButton { color: %1; background: transparent; border: none; font-size: 11px; }"
        "QPushButton:hover { color: #E07070; }"
    ).arg(c.textMuted);
}

QString readerShellBarStylesheet(int themeMode)
{
    const AppShellColors c = appShellColors(themeMode);
    return QStringLiteral(
        "background-color: %1;"
        "QPushButton#backButton, QPushButton#desktopLyricButton, QPushButton#jumpProgressButton,"
        "QPushButton#prevPageButton, QPushButton#nextPageButton {"
        "  border: none; color: %2; font-size: 13px; padding: 6px 14px; border-radius: 8px; background: transparent; }"
        "QPushButton#backButton:hover, QPushButton#desktopLyricButton:hover, QPushButton#jumpProgressButton:hover,"
        "QPushButton#prevPageButton:hover, QPushButton#nextPageButton:hover {"
        "  background-color: %3; color: %4; }"
        "QPushButton#desktopLyricButton:checked { background-color: %5; color: %2; font-weight: bold; }"
        "QLabel#bookTitleLabel { color: %2; font-weight: bold; font-size: 14px; }"
        "QLabel#chapterLabel, QLabel#progressLabel { color: %6; font-size: 12px; }"
        "QLabel#progressLabel { text-decoration: underline; }"
        "QProgressBar#readingProgressBar { border: none; background-color: %7; border-radius: 3px; max-height: 6px; }"
        "QProgressBar#readingProgressBar::chunk { background-color: %2; border-radius: 3px; }"
    ).arg(c.window, c.accent, c.card, c.accentHover, c.cardHover, c.textMuted, c.border);
}

QString settingsPageStylesheet(int themeMode)
{
    Q_UNUSED(themeMode);
    return QString();
}

void applyApplicationTheme(QApplication &app, int themeMode)
{
    const AppShellColors colors = appShellColors(themeMode);
    app.setStyleSheet(buildGlobalStylesheet(themeMode));

    QPalette palette = app.palette();
    palette.setColor(QPalette::Window, QColor(colors.window));
    palette.setColor(QPalette::WindowText, QColor(colors.text));
    palette.setColor(QPalette::Base, QColor(colors.card));
    palette.setColor(QPalette::AlternateBase, QColor(colors.cardHover));
    palette.setColor(QPalette::Text, QColor(colors.text));
    palette.setColor(QPalette::Button, QColor(colors.card));
    palette.setColor(QPalette::ButtonText, QColor(colors.accent));
    palette.setColor(QPalette::BrightText, QColor(colors.text));
    palette.setColor(QPalette::Highlight, QColor(colors.accent));
    palette.setColor(QPalette::HighlightedText, QColor(colors.onAccent));
    palette.setColor(QPalette::PlaceholderText, QColor(colors.textMuted));
    app.setPalette(palette);
}

} // namespace AppTheme
