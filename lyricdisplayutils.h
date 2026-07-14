#ifndef LYRICDISPLAYUTILS_H
#define LYRICDISPLAYUTILS_H

#include "appsettings.h"

#include <QString>
#include <QStringList>

inline QString escapeHtml(const QString &text)
{
    QString escaped = text;
    escaped.replace(QLatin1Char('&'), QStringLiteral("&amp;"));
    escaped.replace(QLatin1Char('<'), QStringLiteral("&lt;"));
    escaped.replace(QLatin1Char('>'), QStringLiteral("&gt;"));
    return escaped;
}

inline QString buildLyricDisplayHtml(const DesktopLyricSettings &settings, const QStringList &lines)
{
    if (lines.isEmpty()) {
        return QString();
    }

    const int lineHeight = settings.fontSize + settings.lineSpacing;
    const QString lineStyle = QStringLiteral(
        "margin:0;padding:0;line-height:%1px;font-size:%2px;"
        "overflow:hidden;white-space:nowrap;")
        .arg(lineHeight)
        .arg(settings.fontSize);

    if (settings.displayMode == 1 && lines.size() >= 2 && settings.dualLineLayout == 1) {
        return QStringLiteral(
            "<div style=\"%1\" align=\"left\">%2</div>"
            "<div style=\"%1\" align=\"right\">%3</div>")
            .arg(lineStyle,
                 escapeHtml(lines.at(0)),
                 escapeHtml(lines.at(1)));
    }

    QString html;
    for (const QString &line : lines) {
        html += QStringLiteral("<div style=\"%1\" align=\"center\">%2</div>")
                    .arg(lineStyle, escapeHtml(line));
    }
    return html;
}

inline QStringList sampleLyricPreviewLines()
{
    return {
        QStringLiteral("滚滚长江东逝水，浪花淘尽英雄。"),
        QStringLiteral("是非成败转头空。"),
        QStringLiteral("青山依旧在，几度夕阳红。"),
        QStringLiteral("白发渔樵江渚上，惯看秋月春风。"),
        QStringLiteral("一壶浊酒喜相逢，古今多少事，都付笑谈中。")
    };
}

#endif // LYRICDISPLAYUTILS_H
