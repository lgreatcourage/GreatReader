#ifndef HOMEPAGE_H
#define HOMEPAGE_H

#include <QWidget>
#include <QStringList>
#include <QTimer>
#include <QFrame>

namespace Ui {
class HomePage;
}

class HomePage : public QWidget
{
    Q_OBJECT

public:
    explicit HomePage(QWidget *parent = nullptr);
    ~HomePage();
    void setRecentBooks(const QStringList &internalBookPaths);
    void setAllBooks(const QStringList &internalBookPaths);
    void applyTheme(int themeMode);

signals:
    void requestAddBookPage();
    void requestOpenBook(const QString &internalBookPath);
    void requestOpenFolder(const QString &folderPath);
    void requestSettingsPage();
    void requestDeleteBook(const QString &internalBookPath);
    void requestRenameBook(const QString &internalBookPath);
    void requestMoveBookToCollection(const QString &internalBookPath);

protected:
    void resizeEvent(QResizeEvent *event) override;

private slots:
    void onSearchTextChanged(const QString &text);

private:
    void clearLayout(QLayout *layout);
    QWidget *createBookCard(const QString &title, const QString &internalBookPath, bool isFolder = false);
    void relayoutBooks();
    void refreshCardTheme(QFrame *card);
    void refreshSearchBoxChrome();
    void showBookContextMenu(QWidget *card, const QPoint &globalPos,
                             const QString &internalBookPath, bool isFolder);

    Ui::HomePage *ui;
    QList<QWidget*> m_recentCards;
    QList<QWidget*> m_allCards;
    QTimer *m_resizeTimer;
    int m_themeMode = 1;
};

#endif // HOMEPAGE_H
