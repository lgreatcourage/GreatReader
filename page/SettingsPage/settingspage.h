#ifndef SETTINGSPAGE_H
#define SETTINGSPAGE_H

#include <QWidget>
#include "../../appsettings.h"
#include "../../lyricdisplayutils.h"
#include "../../readingtypographyutils.h"

class QLabel;
class QScrollArea;
class QTextBrowser;
class QComboBox;
class QSpinBox;
class QWidget;

namespace Ui {
class SettingsPage;
}

class SettingsPage : public QWidget
{
    Q_OBJECT

public:
    explicit SettingsPage(QWidget *parent = nullptr);
    ~SettingsPage();

    void reloadSettings();
    void applyTheme(int themeMode);
    void openShortcutSection();

signals:
    void requestHomePage();
    void settingsApplied(const AppSettings &settings);

private:
    void setupLayout();
    void setupDisplayModeOptions();
    void setupPreviewWidgets();
    void setupConnections();
    void loadDraftToUi();
    void readShortcutsFromUi();
    void syncUiToDraft();
    void updateLyricPreview();
    void updateReadingPreview();
    void updateShortcutPreview();
    void updateShortcutValidation();
    void setupAboutPage();
    void setupWheelGuards();
    void updateDisplayModeOptionsVisibility();
    void confirmChanges();
    void cancelChanges();
    void resetCurrentSection();
    void pickTextColor();
    void pickBgColor();
    void updateColorButtons();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void showEvent(QShowEvent *event) override;

    Ui::SettingsPage *ui;
    QScrollArea *contentScrollArea;
    QTextBrowser *readingPreviewBrowser;
    QLabel *shortcutPreviewLabel;
    QWidget *dualLineOptionsWidget;
    QWidget *multiLineOptionsWidget;
    QComboBox *dualLineLayoutCombo;
    QSpinBox *multiLineCountSpin;
    AppSettings savedSettings;
    AppSettings draftSettings;
};

#endif // SETTINGSPAGE_H
