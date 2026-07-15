#include "readingtypographyutils.h"
#include "lyricdisplayutils.h"

#include <QColor>
#include <QDir>
#include <QImage>
#include <QPixmap>
#include <QtMath>
#include <QObject>
#include <QPalette>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextFrame>
#include <QTextFrameFormat>
#include <QTextImageFormat>
#include <QMetaType>
#include <QUrl>
#include <QTextBrowser>

ReadingThemeColors readingThemeColors(const ReadingTypographySettings &settings)
{
    ReadingThemeColors colors;
    switch (settings.themeMode) {
    case 0:
        colors.text = QStringLiteral("#2C2820");
        colors.background = QStringLiteral("#F5F0E8");
        colors.muted = QStringLiteral("#9A8E7A");
        break;
    case 1:
        colors.text = QStringLiteral("#F5F0E8");
        colors.background = QStringLiteral("#1E2128");
        colors.muted = QStringLiteral("#D4B896");
        break;
    default:
        colors.text = QStringLiteral("#3D3428");
        colors.background = QStringLiteral("#F0E6D2");
        colors.muted = QStringLiteral("#A08050");
        break;
    }
    return colors;
}

QString readingPreviewSampleText()
{
    return QObject::tr(
        "第一回 宴桃园豪杰三结义 斩黄巾英雄首立功\n\n"
        "滚滚长江东逝水，浪花淘尽英雄。是非成败转头空。\n\n"
        "青山依旧在，几度夕阳红。白发渔樵江渚上，惯看秋月春风。");
}

QString buildReadingHtmlFromPlainText(const QString &plainText,
                                      const ReadingTypographySettings &settings)
{
    const ReadingThemeColors colors = readingThemeColors(settings);
    const int lineHeightPx = qMax(settings.fontSize,
                                  qRound(settings.fontSize * settings.lineHeight));
    const QString paragraphStyle = QStringLiteral(
        "margin:0 0 %1px 0;padding:0;line-height:%2px;"
        "-qt-block-indent:0;text-indent:0;"
        "color:%3;font-size:%4px;font-family:'%5';"
    ).arg(QString::number(settings.paragraphSpacing),
          QString::number(lineHeightPx),
          colors.text,
          QString::number(settings.fontSize),
          settings.fontFamily);

    QString html = QStringLiteral("<html><head></head><body style=\"margin:0;padding:0;background-color:%1;\">")
                       .arg(colors.background);
    const QStringList lines = plainText.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString &line : lines) {
        html += QStringLiteral("<p style=\"%1\">%2</p>")
                    .arg(paragraphStyle, escapeHtml(line));
    }
    html += QStringLiteral("</body></html>");
    return html;
}

static QSizeF readingImageNaturalSize(QTextDocument *doc, const QTextImageFormat &imageFormat)
{
    // 始终从资源取真实像素尺寸，避免把「已经缩小过的格式宽高」当成原始尺寸而无法回放大
    QImage image;
    const QVariant resource = doc->resource(QTextDocument::ImageResource, QUrl(imageFormat.name()));
    if (resource.canConvert<QImage>()) {
        image = resource.value<QImage>();
    } else if (resource.canConvert<QPixmap>()) {
        image = resource.value<QPixmap>().toImage();
    } else if (resource.metaType().id() == QMetaType::QByteArray) {
        image.loadFromData(resource.toByteArray());
    }

    if (!image.isNull()) {
        return QSizeF(image.width(), image.height());
    }

    const qreal width = imageFormat.width();
    const qreal height = imageFormat.height();
    if (width > 0 && height > 0) {
        return QSizeF(width, height);
    }
    return {};
}

static void constrainReadingImages(QTextDocument *doc, int maxWidth, int maxHeight)
{
    if (doc == nullptr || (maxWidth <= 0 && maxHeight <= 0)) {
        return;
    }

    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (QTextBlock::iterator it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (!fragment.isValid() || !fragment.charFormat().isImageFormat()) {
                continue;
            }

            QTextImageFormat imageFormat = fragment.charFormat().toImageFormat();
            const QSizeF natural = readingImageNaturalSize(doc, imageFormat);
            if (natural.width() <= 0 || natural.height() <= 0) {
                continue;
            }

            // 以宽度优先铺满版心；仅当高度极端过大时再压高度
            qreal scale = 1.0;
            if (maxWidth > 0 && natural.width() > maxWidth) {
                scale = qMin(scale, maxWidth / natural.width());
            }
            const qreal heightAfterWidthFit = natural.height() * scale;
            if (maxHeight > 0 && heightAfterWidthFit > maxHeight) {
                scale = qMin(scale, maxHeight / natural.height());
            }

            const qreal targetWidth = natural.width() * scale;
            const qreal targetHeight = natural.height() * scale;
            if (qAbs(imageFormat.width() - targetWidth) < 0.5
                && qAbs(imageFormat.height() - targetHeight) < 0.5) {
                continue;
            }

            imageFormat.setWidth(targetWidth);
            imageFormat.setHeight(targetHeight);

            QTextCursor cursor(doc);
            cursor.setPosition(fragment.position());
            cursor.setPosition(fragment.position() + fragment.length(), QTextCursor::KeepAnchor);
            cursor.setCharFormat(imageFormat);
        }
    }
}

void applyReadingPageWidth(QTextDocument *doc, const ReadingTypographySettings &settings, int viewportWidth, int viewportHeight)
{
    if (doc == nullptr || viewportWidth <= 0) {
        return;
    }

    int columnWidth = viewportWidth;
    switch (settings.pageWidthMode) {
    case 0:
        columnWidth = qMin(640, viewportWidth);
        break;
    case 1:
        columnWidth = qMin(720, viewportWidth);
        break;
    default:
        columnWidth = viewportWidth;
        break;
    }

    const int sideMargin = qMax(0, (viewportWidth - columnWidth) / 2);
    QTextFrameFormat frameFormat = doc->rootFrame()->frameFormat();
    frameFormat.setLeftMargin(sideMargin);
    frameFormat.setRightMargin(sideMargin);
    frameFormat.setTopMargin(16);
    frameFormat.setBottomMargin(16);
    doc->rootFrame()->setFrameFormat(frameFormat);

    // 正文可按版心收窄；图片尽量贴近可视宽度，避免缩得看不清
    const int maxImageWidth = qMax(200, viewportWidth - 24);
    const int maxImageHeight = viewportHeight > 80
        ? qMax(640, viewportHeight * 3)
        : qMax(960, maxImageWidth * 4);
    constrainReadingImages(doc, maxImageWidth, maxImageHeight);
}

void applyReadingTypographyToBrowser(QTextBrowser *browser,
                                     const ReadingTypographySettings &settings,
                                     bool transparentBackground,
                                     const QString &plainTextOverride)
{
    if (browser == nullptr) {
        return;
    }

    const ReadingThemeColors colors = readingThemeColors(settings);
    const QString objectName = browser->objectName();
    const QString widgetSelector = objectName.isEmpty()
        ? QStringLiteral("QTextBrowser")
        : QStringLiteral("QTextBrowser#") + objectName;
    const QString background = transparentBackground
        ? QStringLiteral("transparent")
        : colors.background;

    browser->setStyleSheet(QStringLiteral(
        "%1 {"
        "  background-color: %2;"
        "  border: none;"
        "  color: %3;"
        "  font-family: '%4';"
        "  font-size: %5px;"
        "  selection-background-color: rgba(212, 184, 150, 120);"
        "}"
        "%1 QAbstractScrollArea::viewport {"
        "  background-color: %2;"
        "}"
    ).arg(widgetSelector,
          background,
          colors.text,
          settings.fontFamily,
          QString::number(settings.fontSize)));

    QPalette palette = browser->palette();
    palette.setColor(QPalette::Base, QColor(colors.background));
    palette.setColor(QPalette::Text, QColor(colors.text));
    browser->setPalette(palette);
    browser->setAutoFillBackground(true);
    if (browser->viewport() != nullptr) {
        browser->viewport()->setPalette(palette);
        browser->viewport()->setAutoFillBackground(true);
    }

    const QString plainText = plainTextOverride.isEmpty() ? browser->toPlainText() : plainTextOverride;
    const bool refreshingExistingContent = plainTextOverride.isEmpty();
    // 大文件不要再走「逐行带 style 的 HTML」：体积与排版成本会被放大很多倍。
    constexpr int kRichFormatCharLimit = 80000;
    const int lineHeightPx = qMax(settings.fontSize,
                                  qRound(settings.fontSize * settings.lineHeight));

    QScrollBar *scrollBar = browser->verticalScrollBar();
    const int scrollValue = scrollBar != nullptr ? scrollBar->value() : 0;

    QFont font(settings.fontFamily);
    font.setPixelSize(settings.fontSize);

    browser->blockSignals(true);
    if (browser->document() != nullptr) {
        browser->document()->setDefaultFont(font);
    }
    browser->setPlainText(plainText);

    if (plainText.size() <= kRichFormatCharLimit && browser->document() != nullptr) {
        QTextCursor cursor(browser->document());
        cursor.beginEditBlock();
        cursor.select(QTextCursor::Document);
        QTextBlockFormat blockFormat;
        blockFormat.setLineHeight(lineHeightPx, QTextBlockFormat::FixedHeight);
        blockFormat.setBottomMargin(settings.paragraphSpacing);
        QTextCharFormat charFormat;
        charFormat.setForeground(QColor(colors.text));
        charFormat.setFont(font);
        cursor.mergeBlockFormat(blockFormat);
        cursor.mergeCharFormat(charFormat);
        cursor.endEditBlock();
    }
    browser->blockSignals(false);

    if (refreshingExistingContent && scrollBar != nullptr) {
        scrollBar->setValue(qMin(scrollValue, scrollBar->maximum()));
    }

    if (browser->document() != nullptr) {
        if (browser->viewport() != nullptr && browser->viewport()->width() > 0) {
            applyReadingPageWidth(browser->document(),
                                  settings,
                                  browser->viewport()->width(),
                                  browser->viewport()->height());
        }
    }

    browser->update();
}

void applyReadingHtmlToBrowser(QTextBrowser *browser,
                               const ReadingTypographySettings &settings,
                               const QString &html,
                               const QString &baseDir,
                               bool transparentBackground)
{
    if (browser == nullptr) {
        return;
    }

    const ReadingThemeColors colors = readingThemeColors(settings);
    const QString objectName = browser->objectName();
    const QString widgetSelector = objectName.isEmpty()
        ? QStringLiteral("QTextBrowser")
        : QStringLiteral("QTextBrowser#") + objectName;
    const QString background = transparentBackground
        ? QStringLiteral("transparent")
        : colors.background;
    const int lineHeightPx = qMax(settings.fontSize,
                                  qRound(settings.fontSize * settings.lineHeight));

    browser->setStyleSheet(QStringLiteral(
        "%1 {"
        "  background-color: %2;"
        "  border: none;"
        "  selection-background-color: rgba(212, 184, 150, 120);"
        "}"
        "%1 QAbstractScrollArea::viewport {"
        "  background-color: %2;"
        "}"
    ).arg(widgetSelector, background));

    QPalette palette = browser->palette();
    palette.setColor(QPalette::Base, QColor(colors.background));
    palette.setColor(QPalette::Text, QColor(colors.text));
    browser->setPalette(palette);
    browser->setAutoFillBackground(true);
    if (browser->viewport() != nullptr) {
        browser->viewport()->setPalette(palette);
        browser->viewport()->setAutoFillBackground(true);
    }

    QScrollBar *scrollBar = browser->verticalScrollBar();
    const int scrollValue = scrollBar != nullptr ? scrollBar->value() : 0;

    browser->blockSignals(true);
    browser->document()->setBaseUrl(QUrl::fromLocalFile(QDir(baseDir).absolutePath() + QLatin1Char('/')));
    browser->document()->setDefaultStyleSheet(QStringLiteral(
        "body { margin: 0; padding: 0; background-color: %1; color: %2; "
        "font-family: '%3'; font-size: %4px; line-height: %5px; }"
        "p { margin: 0 0 %6px 0; padding: 0; }"
        "img { max-width: 100%%; max-height: 75vh; height: auto; display: block; margin: 8px auto; }"
    ).arg(colors.background,
          colors.text,
          settings.fontFamily,
          QString::number(settings.fontSize),
          QString::number(lineHeightPx),
          QString::number(settings.paragraphSpacing)));
    browser->setHtml(html);
    browser->blockSignals(false);

    if (scrollBar != nullptr) {
        scrollBar->setValue(qMin(scrollValue, scrollBar->maximum()));
    }

    if (browser->document() != nullptr && browser->viewport() != nullptr
        && browser->viewport()->width() > 0) {
        applyReadingPageWidth(browser->document(),
                              settings,
                              browser->viewport()->width(),
                              browser->viewport()->height());
    }

    browser->update();
}
