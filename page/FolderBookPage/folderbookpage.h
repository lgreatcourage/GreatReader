#ifndef FOLDERBOOKPAGE_H
#define FOLDERBOOKPAGE_H

#include <QWidget>
#include <QStringList>

namespace Ui {
class FolderBookPage;
}

class FolderBookPage : public QWidget
{
    Q_OBJECT

public:
    explicit FolderBookPage(QWidget *parent = nullptr);
    ~FolderBookPage() override;

    void setFolder(const QString &folderPath, const QString &title);
    QString folderPath() const { return m_folderPath; }
    void reload();
    void applyTheme(int themeMode);

signals:
    void requestHomePage();
    void requestOpenBook(const QString &internalBookPath);
    void requestDeleteBook(const QString &internalBookPath);
    void requestRenameBook(const QString &internalBookPath);
    void requestMoveBookToCollection(const QString &internalBookPath);
    void requestAddBooksToFolder(const QString &folderPath);

private:
    void clearChapterList();
    void rebuildChapterList();
    void showChapterContextMenu(QWidget *card, const QPoint &globalPos, const QString &chapterPath);

    Ui::FolderBookPage *ui;
    QString m_folderPath;
    int m_themeMode = 1;
};

#endif // FOLDERBOOKPAGE_H
