#include "booktextloader.h"
#include "lyricdisplayutils.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QObject>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTemporaryDir>
#include <QTextDocument>
#include <QXmlStreamReader>
#include <cstring>
#include <zlib.h>

bool buildDocxHtmlFromExtract(const QString &extractDir, BookTextLoadResult *result);

quint16 readUInt16LE(const char *data, int offset)
{
    return quint8(data[offset]) | (quint16(quint8(data[offset + 1])) << 8);
}

quint32 readUInt32LE(const char *data, int offset)
{
    return quint32(quint8(data[offset]))
        | (quint32(quint8(data[offset + 1])) << 8)
        | (quint32(quint8(data[offset + 2])) << 16)
        | (quint32(quint8(data[offset + 3])) << 24);
}

int findEndOfCentralDirectory(const QByteArray &zipData)
{
    // EOCD 位于文件末尾，注释最多 65535 字节
    const int minEocdSize = 22;
    const int maxComment = 0xffff;
    const int start = qMax(0, zipData.size() - minEocdSize - maxComment);
    for (int index = zipData.size() - minEocdSize; index >= start; --index) {
        if (readUInt32LE(zipData.constData(), index) == 0x06054b50U) {
            return index;
        }
    }
    return -1;
}

bool inflateZipEntry(const QByteArray &compressed, quint32 expectedSize, QByteArray *output, QString *errorMessage)
{
    if (compressed.isEmpty()) {
        *output = QByteArray();
        return true;
    }

    z_stream stream;
    std::memset(&stream, 0, sizeof(stream));
    // ZIP 条目是 raw DEFLATE（无 zlib/gzip 包装头），不能用 uncompress()
    if (inflateInit2(&stream, -MAX_WBITS) != Z_OK) {
        if (errorMessage != nullptr) {
            *errorMessage = QObject::tr("解压 DOCX 内容失败。");
        }
        return false;
    }

    QByteArray buffer;
    const int initialSize = expectedSize > 0
        ? int(expectedSize)
        : qMax(256, compressed.size() * 4);
    buffer.resize(initialSize);

    stream.next_in = reinterpret_cast<Bytef *>(const_cast<char *>(compressed.constData()));
    stream.avail_in = static_cast<uInt>(compressed.size());

    int status = Z_OK;
    while (status != Z_STREAM_END) {
        if (stream.total_out >= static_cast<uLong>(buffer.size())) {
            buffer.resize(buffer.size() * 2 + 1024);
        }
        stream.next_out = reinterpret_cast<Bytef *>(buffer.data()) + stream.total_out;
        stream.avail_out = static_cast<uInt>(buffer.size() - static_cast<int>(stream.total_out));

        status = inflate(&stream, Z_NO_FLUSH);
        if (status == Z_STREAM_END) {
            break;
        }
        if (status == Z_OK) {
            continue;
        }
        if (status == Z_BUF_ERROR) {
            buffer.resize(buffer.size() * 2 + 1024);
            continue;
        }

        inflateEnd(&stream);
        if (errorMessage != nullptr) {
            *errorMessage = QObject::tr("解压 DOCX 内容失败。");
        }
        return false;
    }

    buffer.resize(static_cast<int>(stream.total_out));
    *output = buffer;
    inflateEnd(&stream);
    return true;
}

bool extractZipFileToDirectory(const QString &zipPath, const QString &destDir, QString *errorMessage)
{
    QFile zipFile(zipPath);
    if (!zipFile.open(QIODevice::ReadOnly)) {
        if (errorMessage != nullptr) {
            *errorMessage = QObject::tr("无法打开 DOCX 文件：%1").arg(zipPath);
        }
        return false;
    }

    const QByteArray zipData = zipFile.readAll();
    const int eocdOffset = findEndOfCentralDirectory(zipData);
    if (eocdOffset < 0) {
        if (errorMessage != nullptr) {
            *errorMessage = QObject::tr("无效的 DOCX 压缩包。");
        }
        return false;
    }

    const quint16 totalEntries = readUInt16LE(zipData.constData(), eocdOffset + 10);
    const quint32 centralDirOffset = readUInt32LE(zipData.constData(), eocdOffset + 16);
    int offset = int(centralDirOffset);

    for (quint16 entryIndex = 0; entryIndex < totalEntries; ++entryIndex) {
        if (offset + 46 > zipData.size()) {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("DOCX 压缩包结构损坏。");
            }
            return false;
        }
        if (readUInt32LE(zipData.constData(), offset) != 0x02014b50U) {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("DOCX 压缩包结构损坏。");
            }
            return false;
        }

        const quint16 compressionMethod = readUInt16LE(zipData.constData(), offset + 10);
        const quint32 compressedSize = readUInt32LE(zipData.constData(), offset + 20);
        const quint32 uncompressedSize = readUInt32LE(zipData.constData(), offset + 24);
        const quint16 fileNameLength = readUInt16LE(zipData.constData(), offset + 28);
        const quint16 extraFieldLength = readUInt16LE(zipData.constData(), offset + 30);
        const quint16 commentLength = readUInt16LE(zipData.constData(), offset + 32);
        const quint32 localHeaderOffset = readUInt32LE(zipData.constData(), offset + 42);
        const QString entryName = QString::fromUtf8(zipData.constData() + offset + 46, fileNameLength);

        offset += 46 + fileNameLength + extraFieldLength + commentLength;

        if (entryName.endsWith(QLatin1Char('/'))) {
            QDir().mkpath(QDir(destDir).filePath(entryName));
            continue;
        }

        const int localOffset = int(localHeaderOffset);
        if (localOffset + 30 > zipData.size()) {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("DOCX 压缩包结构损坏。");
            }
            return false;
        }
        if (readUInt32LE(zipData.constData(), localOffset) != 0x04034b50U) {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("DOCX 压缩包结构损坏。");
            }
            return false;
        }

        const quint16 localNameLength = readUInt16LE(zipData.constData(), localOffset + 26);
        const quint16 localExtraLength = readUInt16LE(zipData.constData(), localOffset + 28);
        const int dataOffset = localOffset + 30 + localNameLength + localExtraLength;
        if (dataOffset + int(compressedSize) > zipData.size()) {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("DOCX 压缩包结构损坏。");
            }
            return false;
        }

        const QByteArray compressed = zipData.mid(dataOffset, int(compressedSize));
        QByteArray uncompressed;
        if (compressionMethod == 0) {
            uncompressed = compressed;
        } else if (compressionMethod == 8) {
            if (!inflateZipEntry(compressed, uncompressedSize, &uncompressed, errorMessage)) {
                return false;
            }
        } else {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("DOCX 使用了暂不支持的压缩格式。");
            }
            return false;
        }

        const QString outputPath = QDir(destDir).filePath(entryName);
        QDir().mkpath(QFileInfo(outputPath).absolutePath());
        QFile outputFile(outputPath);
        if (!outputFile.open(QIODevice::WriteOnly)) {
            if (errorMessage != nullptr) {
                *errorMessage = QObject::tr("无法写入临时文件。");
            }
            return false;
        }
        outputFile.write(uncompressed);
    }

    return true;
}

bool loadDocx(const QString &filePath, BookTextLoadResult *result)
{
    result->tempStorage = std::make_shared<QTemporaryDir>();
    if (!result->tempStorage->isValid()) {
        result->errorMessage = QObject::tr("无法创建临时目录。");
        return false;
    }

    if (!extractZipFileToDirectory(filePath, result->tempStorage->path(), &result->errorMessage)) {
        return false;
    }

    if (!buildDocxHtmlFromExtract(result->tempStorage->path(), result)) {
        if (result->errorMessage.isEmpty()) {
            result->errorMessage = QObject::tr("DOCX 文件中没有可读取的内容。");
        }
        return false;
    }

    return !result->text.isEmpty() || result->hasImages;
}

QString decodeTextBytes(const QByteArray &bytes)
{
    QString text = QString::fromUtf8(bytes);
    if (text.contains(QChar::ReplacementCharacter)) {
        text = QString::fromLocal8Bit(bytes);
    }
    return text;
}

QString plainTextFromHtml(const QString &html)
{
    QTextDocument document;
    document.setHtml(html);
    return document.toPlainText().trimmed();
}

QString loadPlainTextFile(const QString &filePath, BookTextLoadResult *result)
{
    QFile file(filePath);
    if (!file.open(QIODevice::ReadOnly)) {
        result->errorMessage = QObject::tr("无法打开文件：%1").arg(filePath);
        return {};
    }
    return decodeTextBytes(file.readAll());
}

QString loadHtmlBookFile(const QString &filePath, BookTextLoadResult *result)
{
    const QString html = loadPlainTextFile(filePath, result);
    if (html.isEmpty()) {
        return {};
    }
    result->html = html;
    result->hasImages = html.contains(QStringLiteral("<img"), Qt::CaseInsensitive);
    return plainTextFromHtml(html);
}

QString attributeValue(const QXmlStreamAttributes &attributes, const QString &localName)
{
    for (const auto &attribute : attributes) {
        if (attribute.name() == localName) {
            return attribute.value().toString();
        }
    }
    return {};
}

QHash<QString, QString> loadDocumentRelationships(const QString &extractDir)
{
    QHash<QString, QString> relationships;
    QFile relsFile(QDir(extractDir).filePath(QStringLiteral("word/_rels/document.xml.rels")));
    if (!relsFile.open(QIODevice::ReadOnly)) {
        return relationships;
    }

    QXmlStreamReader reader(&relsFile);
    while (!reader.atEnd()) {
        reader.readNext();
        if (!reader.isStartElement() || reader.name() != u"Relationship") {
            continue;
        }
        const QString id = attributeValue(reader.attributes(), QStringLiteral("Id"));
        const QString target = attributeValue(reader.attributes(), QStringLiteral("Target"));
        if (!id.isEmpty() && !target.isEmpty()) {
            relationships.insert(id, target);
        }
    }
    return relationships;
}

QString mediaPlaceholder(const QString &relativeTarget)
{
    return QStringLiteral("{{MEDIA:%1}}").arg(relativeTarget);
}

bool buildDocxHtmlFromExtract(const QString &extractDir, BookTextLoadResult *result)
{
    const QHash<QString, QString> relationships = loadDocumentRelationships(extractDir);
    QFile documentFile(QDir(extractDir).filePath(QStringLiteral("word/document.xml")));
    if (!documentFile.open(QIODevice::ReadOnly)) {
        result->errorMessage = QObject::tr("无法读取 DOCX 正文。");
        return false;
    }

    QXmlStreamReader reader(&documentFile);
    QString html = QStringLiteral("<html><body>");
    QString plainText;
    bool paragraphOpen = false;
    bool paragraphStarted = false;

    auto closeParagraph = [&]() {
        if (paragraphOpen) {
            html.append(QStringLiteral("</p>"));
            paragraphOpen = false;
        }
    };

    auto openParagraph = [&]() {
        if (!paragraphOpen) {
            html.append(QStringLiteral("<p>"));
            paragraphOpen = true;
        }
    };

    auto appendImage = [&](const QString &relationId) {
        const QString target = relationships.value(relationId);
        if (target.isEmpty()) {
            return;
        }

        const QString normalizedTarget = target.startsWith(QStringLiteral("word/"))
            ? target.mid(5)
            : target;
        const QString absolutePath = QDir(extractDir).filePath(
            QStringLiteral("word/") + normalizedTarget);
        if (!QFileInfo::exists(absolutePath)) {
            return;
        }

        closeParagraph();
        html.append(QStringLiteral("<p><img src=\"%1\" alt=\"\" /></p>")
                        .arg(mediaPlaceholder(normalizedTarget)));
        result->assetSources.insert(normalizedTarget, absolutePath);
        result->hasImages = true;
        plainText.append(QLatin1Char('\n'));
        paragraphStarted = false;
    };

    while (!reader.atEnd()) {
        reader.readNext();
        if (reader.isStartElement()) {
            const auto name = reader.name();
            if (name == u"p") {
                closeParagraph();
                openParagraph();
                paragraphStarted = false;
            } else if (name == u"t") {
                openParagraph();
                const QString chunk = reader.readElementText(QXmlStreamReader::SkipChildElements);
                html.append(escapeHtml(chunk));
                if (paragraphStarted) {
                    plainText.append(QLatin1Char('\n'));
                }
                plainText.append(chunk);
                paragraphStarted = true;
            } else if (name == u"tab") {
                openParagraph();
                html.append(QStringLiteral("&nbsp;&nbsp;&nbsp;&nbsp;"));
                plainText.append(QLatin1Char('\t'));
                paragraphStarted = true;
            } else if (name == u"br") {
                openParagraph();
                html.append(QStringLiteral("<br/>"));
                plainText.append(QLatin1Char('\n'));
                paragraphStarted = true;
            } else if (name == u"blip") {
                appendImage(attributeValue(reader.attributes(), QStringLiteral("embed")));
            } else if (name == u"imagedata") {
                appendImage(attributeValue(reader.attributes(), QStringLiteral("id")));
            }
        } else if (reader.isEndElement() && reader.name() == u"p") {
            closeParagraph();
            if (paragraphStarted) {
                plainText.append(QLatin1Char('\n'));
            }
            paragraphStarted = false;
        }
    }

    closeParagraph();
    html.append(QStringLiteral("</body></html>"));

    if (reader.hasError()) {
        result->errorMessage = QObject::tr("解析 DOCX 正文失败。");
        return false;
    }

    result->html = html;
    result->text = plainText.trimmed();
    return !result->text.isEmpty() || result->hasImages;
}

#ifdef Q_OS_WIN
QString powerShellExecutable()
{
    const QString systemRoot = qEnvironmentVariable("SystemRoot", QStringLiteral("C:\\Windows"));
    const QString candidate = QDir(systemRoot).filePath(
        QStringLiteral("System32/WindowsPowerShell/v1.0/powershell.exe"));
    if (QFileInfo::exists(candidate)) {
        return candidate;
    }
    return QStringLiteral("powershell");
}

bool runPowerShellScript(const QString &script, QString *output, QString *errorMessage, int timeoutMs = 120000)
{
    QProcess process;
    process.setProcessEnvironment(QProcessEnvironment::systemEnvironment());
    process.start(powerShellExecutable(),
                  {QStringLiteral("-NoProfile"),
                   QStringLiteral("-ExecutionPolicy"),
                   QStringLiteral("Bypass"),
                   QStringLiteral("-Command"),
                   script});
    if (!process.waitForStarted(5000)) {
        *errorMessage = QObject::tr("无法启动 PowerShell。");
        return false;
    }
    if (!process.waitForFinished(timeoutMs)) {
        process.kill();
        *errorMessage = QObject::tr("读取文件超时。");
        return false;
    }

    const QString stderrText = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        *errorMessage = stderrText.isEmpty()
            ? QObject::tr("读取 Word 文件失败。")
            : stderrText;
        return false;
    }

    *output = QString::fromUtf8(process.readAllStandardOutput()).trimmed();
    return true;
}

QString escapePowerShellPath(const QString &path)
{
    return QString(path).replace(QLatin1Char('\''), QStringLiteral("''"));
}

bool loadDocWindows(const QString &filePath, BookTextLoadResult *result)
{
    result->tempStorage = std::make_shared<QTemporaryDir>();
    if (!result->tempStorage->isValid()) {
        result->errorMessage = QObject::tr("无法创建临时目录。");
        return false;
    }

    const QString nativePath = QDir::toNativeSeparators(QFileInfo(filePath).absoluteFilePath());
    const QString htmlPath = QDir(result->tempStorage->path()).filePath(QStringLiteral("book.html"));
    const QString nativeHtmlPath = QDir::toNativeSeparators(htmlPath);
    const QString script = QStringLiteral(
        "$ErrorActionPreference = 'Stop';"
        "$path = '%1';"
        "$htmlPath = '%2';"
        "$word = New-Object -ComObject Word.Application;"
        "$word.Visible = $false;"
        "$doc = $word.Documents.Open($path, $false, $true);"
        "$doc.SaveAs2([ref]$htmlPath, 10);"
        "$doc.Close([ref]0);"
        "$word.Quit();"
    ).arg(escapePowerShellPath(nativePath), escapePowerShellPath(nativeHtmlPath));

    QString output;
    if (!runPowerShellScript(script, &output, &result->errorMessage)) {
        if (result->errorMessage.contains(QStringLiteral("ComObject"), Qt::CaseInsensitive)
            || result->errorMessage.contains(QStringLiteral("80040154"), Qt::CaseInsensitive)) {
            result->errorMessage = QObject::tr("读取 DOC 需要安装 Microsoft Word。建议另存为 DOCX 或 TXT 后导入。");
        }
        return false;
    }

    const QString html = loadPlainTextFile(htmlPath, result);
    if (html.isEmpty()) {
        result->errorMessage = QObject::tr("DOC 文件中没有可读取的内容。");
        return false;
    }

    result->html = html;
    result->text = plainTextFromHtml(html);
    result->hasImages = html.contains(QStringLiteral("<img"), Qt::CaseInsensitive);

    QDir assetsDir(QDir(result->tempStorage->path()).filePath(QStringLiteral("book_files")));
    if (assetsDir.exists()) {
        QDirIterator iterator(assetsDir.absolutePath(), QDir::Files, QDirIterator::Subdirectories);
        while (iterator.hasNext()) {
            const QString assetPath = iterator.next();
            const QString relativePath = QStringLiteral("book_files/")
                + assetsDir.relativeFilePath(assetPath);
            result->assetSources.insert(relativePath, assetPath);
            result->hasImages = true;
        }
    }

    return !result->text.isEmpty() || result->hasImages;
}
#endif

QString finalizeImportedBookHtml(const QString &html,
                                 const QHash<QString, QString> &assetSources,
                                 const QString &assetsFolderName)
{
    QString finalizedHtml = html;
    for (auto it = assetSources.cbegin(); it != assetSources.cend(); ++it) {
        const QString fileName = QFileInfo(it.key()).fileName();
        const QString relativePath = assetsFolderName + QLatin1Char('/') + fileName;
        finalizedHtml.replace(mediaPlaceholder(it.key()), relativePath);
        finalizedHtml.replace(it.key(), relativePath);
    }
    return finalizedHtml;
}

BookTextLoadResult loadBookText(const QString &filePath)
{
    BookTextLoadResult result;
    const QString suffix = QFileInfo(filePath).suffix().toLower();

    if (suffix == QStringLiteral("html") || suffix == QStringLiteral("htm")) {
        result.text = loadHtmlBookFile(filePath, &result);
        result.ok = !result.text.isEmpty() || result.hasImages;
        if (!result.ok && result.errorMessage.isEmpty()) {
            result.errorMessage = QObject::tr("HTML 书籍内容为空。");
        }
        return result;
    }

    if (suffix == QStringLiteral("docx")) {
        result.ok = loadDocx(filePath, &result);
        return result;
    }

    if (suffix == QStringLiteral("doc")) {
#ifdef Q_OS_WIN
        result.ok = loadDocWindows(filePath, &result);
#else
        result.errorMessage = QObject::tr("当前平台暂不支持 DOC 格式，请另存为 DOCX 或 TXT 后导入。");
#endif
        return result;
    }

    result.text = loadPlainTextFile(filePath, &result);
    result.ok = !result.text.isEmpty();
    if (!result.ok && result.errorMessage.isEmpty()) {
        result.errorMessage = QObject::tr("文件内容为空。");
    }
    return result;
}
