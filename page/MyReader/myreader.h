#ifndef MYREADER_H
#define MYREADER_H

#include <QWidget>
#include <QResizeEvent>
#include <QRect>
#include <QVector>
#include <QString>
#include "../../appsettings.h"
#include "../../hotkeymanager.h"
#include "../../lyricdisplayutils.h"
#include "../../readingtypographyutils.h"

class QLabel;
class QPushButton;
class QTextImageFormat;
class QTimer;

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
    /** 从桌面歌词「同步阅读」：切回阅读器页并前置主窗口 */
    void requestActivateReader();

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
    void syncDesktopLyricFromReader();
    void startDesktopLyricAtOffset(int absOffset);
    void applyLyricSeekFromCharOffset();
    /** 自然翻页下，包含指定字符偏移的页起点（跨页文字取所在第一页） */
    int readingPageStartForOffset(int charOffset) const;
    void updateDesktopLyricWindowSize();
    void rebuildLyricSlices();
    void scheduleLyricIndexRebuild();
    void rebuildReadingPageBreaks();
    void scheduleRebuildReadingPages();
    void openReadingAtOffset(int offset);
    int measurePageEnd(int startOffset) const;
    int estimateCharsPerPage() const;
    int estimatedReadingPageCount() const;
    int findPreviousPageStart(int currentStart) const;
    void refreshReadingDisplay();
    void showNextReadingPage();
    void showPreviousReadingPage();
    void setReadingPageIndex(int pageIndex);
    int readingContentWidth() const;
    int readingLineHeightPx() const;
    int readingLinesPerPage() const;
    int pageIndexForOffset(int offset) const;
    int readingPageCount() const;
    void syncLyricFromReadingOffset();
    void flashHighlightAt(int absOffset, int length);
    void clearSearchHighlight();
    void lockReadingScrollToTop();
    int charOffsetForSlice(int sliceIndex) const;
    QString lyricSliceAt(int index) const;
    int lyricSliceCount() const;
    int lyricLineAvailableWidth() const;
    int fitCharsForWidth(const QFontMetrics &metrics, const QString &text, int start) const;
    void showNextLyricSlice();
    void showPreviousLyricSlice();
    void setCurrentLyricSlice(int index);
    void showJumpProgressDialog();
    void jumpToCharOffset(int charOffset, bool enableDesktopLyric = false);
    int sliceIndexForCharOffset(int charOffset) const;
    int alignedLyricSliceIndex(int index) const;
    void updateProgressDisplay();
    void saveReadingProgress();
    int loadReadingProgress(const QString &bookPath) const;
    int loadReadingPageOffset(const QString &bookPath) const;
    void handleGlobalHotkey(HotkeyAction action);
    void toggleAutoScroll();

    struct LyricSourceLine {
        int offset = 0;
        int length = 0;
        int sliceCount = 0;
    };

    Ui::MyReader *ui;
    DesktopLyricWindow *desktopLyricWindow;
    QWidget *desktopLyricUnlockWindow;
    QWidget *desktopLyricCloseWindow = nullptr; // 保留兼容，关闭按钮已改到顶栏
    QWidget *desktopLyricPanel;
    QWidget *desktopLyricChrome = nullptr;
    QLabel *desktopLyricLabel;
    QPushButton *desktopLyricLockButton;
    QPushButton *desktopLyricCloseButton;
    QPushButton *desktopLyricSyncButton = nullptr;
    QPushButton *jumpProgressButton = nullptr;
    QPushButton *prevPageButton = nullptr;
    QPushButton *nextPageButton = nullptr;
    bool desktopLyricLocked;
    bool desktopLyricHovered;
    bool desktopLyricDragging;
    QPoint desktopLyricDragOffset;
    QString bookPlainText;
    bool bookIsRichHtml = false;
    bool suppressLyricRebuild = false;
    QVector<LyricSourceLine> lyricSourceLines;
    QVector<int> lyricSliceStarts;
    int lyricSliceTotal = 0;
    int lyricWidthCache = -1;
    QVector<int> readingPageBreaks;
    int currentReadingPageIndex = 0;
    int readingPageStart = 0;
    int readingPageEnd = 0;
    bool lyricIndexReady = false;
    int lyricBuildGeneration = 0;
    /** 期望歌词对齐到的全书字符偏移；索引因宽度重建后据此重定位 */
    int lyricSeekCharOffset = -1;
    int highlightAbsOffset = -1;
    int highlightLength = 0;
    QTimer *highlightClearTimer = nullptr;
    QTimer *pageBreakRebuildTimer = nullptr;
    int currentLyricSliceIndex;
    QString currentBookPath;
    AppSettings appSettings;
    bool autoScrollEnabled;
};

#endif // MYREADER_H
