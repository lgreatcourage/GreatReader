#ifndef BOOKLIBRARYUTILS_H
#define BOOKLIBRARYUTILS_H

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

inline bool isBookAssetDirectoryName(const QString &name)
{
    return name.endsWith(QStringLiteral("_files"), Qt::CaseInsensitive);
}

inline QString displayNameFromLibraryPath(const QString &path)
{
    const QFileInfo info(path);
    const QString storedName = info.isDir() ? info.fileName() : info.completeBaseName();
    static const QRegularExpression pattern(
        QStringLiteral("^[0-9a-fA-F]{8}(?:-[0-9a-fA-F]{4}){3}-[0-9a-fA-F]{12}_(.+)$"));
    const QRegularExpressionMatch match = pattern.match(storedName);
    return match.hasMatch() ? match.captured(1) : storedName;
}

inline bool isMultiBookFolder(const QString &path)
{
    const QFileInfo info(path);
    if (!info.isDir() || isBookAssetDirectoryName(info.fileName())) {
        return false;
    }
    return true;
}

inline QString multiBookFolderForFile(const QString &filePath, const QString &booksRoot)
{
    const QFileInfo info(filePath);
    const QDir booksDir(booksRoot);
    const QString parentPath = QDir::cleanPath(info.absolutePath());
    const QString rootPath = QDir::cleanPath(booksDir.absolutePath());
    if (QString::compare(parentPath, rootPath, Qt::CaseInsensitive) == 0) {
        return {};
    }

    const QString relative = QDir::cleanPath(booksDir.relativeFilePath(parentPath));
    if (relative.isEmpty() || relative == QLatin1String(".")
        || relative.startsWith(QLatin1String(".."))
        || QDir::isAbsolutePath(relative)) {
        return {};
    }
    // 仅识别 books 下一级合集目录（跳过 *_files 及更深嵌套）
    if (relative.contains(QLatin1Char('/')) || relative.contains(QLatin1Char('\\'))) {
        return {};
    }
    if (isBookAssetDirectoryName(relative)) {
        return {};
    }
    return parentPath;
}

inline QString booksRootPath()
{
    return QDir(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation))
        .filePath(QStringLiteral("books"));
}

inline QStringList listChapterFiles(const QString &folderPath)
{
    QDir dir(folderPath);
    const QFileInfoList files = dir.entryInfoList(
        QStringList{QStringLiteral("*.txt"), QStringLiteral("*.html"), QStringLiteral("*.md")},
        QDir::Files | QDir::Readable | QDir::NoSymLinks,
        QDir::Name);
    QStringList paths;
    for (const QFileInfo &info : files) {
        paths.append(info.absoluteFilePath());
    }
    return paths;
}

#endif // BOOKLIBRARYUTILS_H
