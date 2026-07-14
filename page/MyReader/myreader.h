#ifndef MYREADER_H
#define MYREADER_H

#include <QWidget>
#include <QResizeEvent>
#include <QRect>
#include "../../appsettings.h"
#include "../../hotkeymanager.h"
#include "../../lyricdisplayutils.h"
#include "../../readingtypographyutils.h"

class QLabel;
class QPushButton;
class QTextImageFormat;

class DesktopLyricWindow : public QWidget
{
public:
    explicit DesktopLyricWindow(QWidget *parent = nullptr)
        : QWidget(parent)
    {}

    void applyNativePassThrough(bool enabled);

private:
    bool passThroughEnabled_ = false;
};

namespace Ui {
class MyReader;
}

class MyReader : public QWidget
{
    Q_OBJECT

public:
    explicit MyReader(QWidget *parent = nullptr);
    ~MyReader();

    void openBook(const QString &bookPath);
    void applyAppSettings(const AppSettings &settings);

signals:
    void requestHomePage();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void toggleDesktopLyric();
    void updateDesktopLyricText();
    QStringList visibleLyricLines() const;
    QString buildLyricDisplayHtml() const;
    void setDesktopLyricHovered(bool hovered);
    void setDesktopLyricLocked(bool locked);
    void updateDesktopLyricChrome();
    void applyDesktopLyricStyle();
    void applyDesktopLyricChromeButtonStyle();
    void applyBackButtonIcon();
    void applyReadingTypography();
    void applyReadingFormatToDocument();
    void applyReadingPageWidth();
    void applyMousePassThrough();
    void showImagePreview(const QTextImageFormat &imageFormat);
    QPixmap loadReadingImagePixmap(const QTextImageFormat &imageFormat) const;
    bool tryHandleReadingImageClick(const QPoint &viewportPos);
    void updateReadingImageHoverCursor(const QPoint &viewportPos);
    void saveDesktopLyricPosition();
    void restoreDesktopLyricPosition();
    void repositionDesktopLyricChromeButtons();
    void syncDesktopLyricChromeButtons();
    void rebuildLyricSlices();
    int lyricLineAvailableWidth() const;
    int fitCharsForWidth(const QFontMetrics &metrics, const QString &text, int start) const;
    void showNextLyricSlice();
    void showPreviousLyricSlice();
    void setCurrentLyricSlice(int index);
    void updateProgressDisplay();
    void saveReadingProgress();
    int loadReadingProgress(const QString &bookPath) const;
    void handleGlobalHotkey(HotkeyAction action);
    void toggleAutoScroll();

    Ui::MyReader *ui;
    DesktopLyricWindow *desktopLyricWindow;
    QWidget *desktopLyricUnlockWindow;
    QWidget *desktopLyricCloseWindow;
    QWidget *desktopLyricPanel;
    QLabel *desktopLyricLabel;
    QPushButton *desktopLyricLockButton;
    QPushButton *desktopLyricCloseButton;
    bool desktopLyricLocked;
    bool desktopLyricHovered;
    bool desktopLyricDragging;
    QPoint desktopLyricDragOffset;
    QStringList lyricSlices;
    int currentLyricSliceIndex;
    QString currentBookPath;
    AppSettings appSettings;
    bool autoScrollEnabled;
};

#endif // MYREADER_H
