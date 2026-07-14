#ifndef ICONUTILS_H
#define ICONUTILS_H

#include <QIcon>
#include <QPixmap>
#include <QString>

QIcon loadSvgIcon(const QString &resourcePath,
                  const QString &fileName,
                  int size = 16,
                  const QString &fillColor = QString());
QIcon loadAppLogoIcon();
QPixmap loadAppLogoPixmap(int maxHeight = 28);

#endif // ICONUTILS_H
