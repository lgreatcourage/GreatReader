#include "iconutils.h"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QPainter>
#include <QPixmap>
#include <QRegularExpression>
#include <QSvgRenderer>

namespace {

QString tintSvgFill(const QString &svgContent, const QString &fillColor)
{
    if (fillColor.isEmpty()) {
        return svgContent;
    }

    QString tinted = svgContent;
    static const QRegularExpression fillPattern(QStringLiteral(R"(fill="[^"]*")"));
    tinted.replace(fillPattern, QStringLiteral("fill=\"%1\"").arg(fillColor));
    return tinted;
}

bool renderSvgContentToIcon(QIcon &icon, const QByteArray &svgData, int size)
{
    QSvgRenderer renderer(svgData);
    if (!renderer.isValid()) {
        return false;
    }

    const qreal deviceRatio = qApp != nullptr ? qApp->devicePixelRatio() : 1.0;
    const int pixelSize = qMax(1, int(size * deviceRatio));
    QPixmap pixmap(pixelSize, pixelSize);
    pixmap.fill(Qt::transparent);

    QPainter painter(&pixmap);
    renderer.render(&painter, QRectF(0, 0, pixelSize, pixelSize));
    painter.end();

    pixmap.setDevicePixelRatio(deviceRatio);
    icon = QIcon(pixmap);
    return !icon.isNull();
}

bool renderSvgToIcon(QIcon &icon, const QString &path, int size, const QString &fillColor)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }

    const QByteArray svgData = tintSvgFill(QString::fromUtf8(file.readAll()), fillColor).toUtf8();
    return renderSvgContentToIcon(icon, svgData, size);
}

QStringList iconSearchPaths(const QString &fileName)
{
    const QDir appDir(QCoreApplication::applicationDirPath());
    return {
        appDir.filePath(QStringLiteral("resources/icon/") + fileName),
        appDir.filePath(QStringLiteral("../resources/icon/") + fileName),
        appDir.filePath(QStringLiteral("../../resources/icon/") + fileName),
        QStringLiteral("resources/icon/") + fileName,
    };
}

} // namespace

QIcon loadSvgIcon(const QString &resourcePath,
                  const QString &fileName,
                  int size,
                  const QString &fillColor)
{
    QIcon icon;
    if (renderSvgToIcon(icon, resourcePath, size, fillColor)) {
        return icon;
    }

    for (const QString &path : iconSearchPaths(fileName)) {
        if (renderSvgToIcon(icon, path, size, fillColor)) {
            return icon;
        }
    }

    return icon;
}

QString resolveAppLogoPath()
{
    const QString resourcePath = QStringLiteral(":/logo/logo.png");
    if (QFileInfo::exists(resourcePath)) {
        return resourcePath;
    }

    const QDir appDir(QCoreApplication::applicationDirPath());
    const QStringList candidates = {
        appDir.filePath(QStringLiteral("logo/logo.png")),
        appDir.filePath(QStringLiteral("../resources/logo/logo.png")),
        appDir.filePath(QStringLiteral("../../resources/logo/logo.png")),
        QStringLiteral("resources/logo/logo.png"),
    };
    for (const QString &path : candidates) {
        if (QFileInfo::exists(path)) {
            return path;
        }
    }

    return resourcePath;
}

QPixmap loadAppLogoPixmap(int maxHeight)
{
    QPixmap pixmap;
    if (!pixmap.load(resolveAppLogoPath())) {
        return {};
    }

    if (pixmap.height() > maxHeight) {
        pixmap = pixmap.scaledToHeight(maxHeight, Qt::SmoothTransformation);
    }
    return pixmap;
}

QIcon loadAppLogoIcon()
{
    const QString logoPath = resolveAppLogoPath();
    QIcon icon;
    const QList<int> sizes = {16, 24, 32, 48, 64, 128, 256};
    for (int size : sizes) {
        icon.addFile(logoPath, QSize(size, size));
    }
    return icon;
}
