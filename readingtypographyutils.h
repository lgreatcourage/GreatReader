#ifndef READINGTYPOGRAPHYUTILS_H
#define READINGTYPOGRAPHYUTILS_H

#include "appsettings.h"

#include <QString>

class QTextBrowser;
class QTextDocument;

struct ReadingThemeColors {
    QString text;
    QString background;
    QString muted;
};

ReadingThemeColors readingThemeColors(const ReadingTypographySettings &settings);
QString readingPreviewSampleText();
QString buildReadingHtmlFromPlainText(const QString &plainText,
                                      const ReadingTypographySettings &settings);
void applyReadingPageWidth(QTextDocument *doc, const ReadingTypographySettings &settings, int viewportWidth, int viewportHeight = 0);
void applyReadingTypographyToBrowser(QTextBrowser *browser,
                                     const ReadingTypographySettings &settings,
                                     bool transparentBackground = false,
                                     const QString &plainTextOverride = QString());
void applyReadingHtmlToBrowser(QTextBrowser *browser,
                               const ReadingTypographySettings &settings,
                               const QString &html,
                               const QString &baseDir,
                               bool transparentBackground = false);

#endif // READINGTYPOGRAPHYUTILS_H
