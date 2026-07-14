#ifndef BOOKTEXTLOADER_H
#define BOOKTEXTLOADER_H

#include <QString>
#include <QHash>
#include <memory>

class QTemporaryDir;

struct BookTextLoadResult {
    bool ok = false;
    QString text;
    QString html;
    bool hasImages = false;
    QHash<QString, QString> assetSources;
    QString errorMessage;
    std::shared_ptr<QTemporaryDir> tempStorage;
};

BookTextLoadResult loadBookText(const QString &filePath);
QString finalizeImportedBookHtml(const QString &html,
                                 const QHash<QString, QString> &assetSources,
                                 const QString &assetsFolderName);

#endif // BOOKTEXTLOADER_H
