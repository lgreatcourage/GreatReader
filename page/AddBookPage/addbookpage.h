#ifndef ADDBOOKPAGE_H
#define ADDBOOKPAGE_H

#include <QWidget>

namespace Ui {
class AddBookPage;
}

class AddBookPage : public QWidget
{
    Q_OBJECT

public:
    explicit AddBookPage(QWidget *parent = nullptr);
    ~AddBookPage();
    void applyTheme(int themeMode);

signals:
    void requestHomePage();
    void booksSelected(const QStringList &filePaths);
    void multiBooksSelected(const QStringList &filePaths);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void openSingleFileBook();
    void openMultiFileBook();

    Ui::AddBookPage *ui;
};

#endif // ADDBOOKPAGE_H
