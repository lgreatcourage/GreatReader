#include "addbookpage.h"
#include "ui_addbookpage.h"
#include "../../apptheme.h"
#include "../../iconutils.h"
#include <QEvent>
#include <QPushButton>
#include <QFileDialog>
#include <QFileInfo>

AddBookPage::AddBookPage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::AddBookPage)
{
    ui->setupUi(this);
    connect(ui->returnHomePageButton, &QPushButton::clicked, this, &AddBookPage::requestHomePage);

    ui->addSingeFileBook->installEventFilter(this);
    ui->label->installEventFilter(this);
    ui->addMultipleFileBook->installEventFilter(this);

    applyTheme(1);
}

AddBookPage::~AddBookPage()
{
    delete ui;
}

void AddBookPage::applyTheme(int themeMode)
{
    const AppShellColors colors = AppTheme::appShellColors(themeMode);
    setStyleSheet(QString());
    ui->label->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(colors.accent));
    ui->comingSoonLabel->setStyleSheet(QStringLiteral("color: %1; font-size: 12px;").arg(colors.accent));
    ui->returnHomePageButton->setIcon(loadSvgIcon(
        QStringLiteral(":/icon/return.svg"), QStringLiteral("return.svg"), 16, colors.accent));
    ui->returnHomePageButton->setIconSize(QSize(16, 16));
}

bool AddBookPage::eventFilter(QObject *obj, QEvent *event)
{
    if (event->type() == QEvent::MouseButtonPress) {
        if (obj == ui->addSingeFileBook || obj == ui->label) {
            openSingleFileBook();
            return true;
        }
        if (obj == ui->addMultipleFileBook) {
            openMultiFileBook();
            return true;
        }
    }

    return QWidget::eventFilter(obj, event);
}

void AddBookPage::openSingleFileBook()
{
    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        tr("选择书籍文件"),
        QString(),
        tr("书籍文件 (*.txt *.md *.doc *.docx *.rtf *.epub);;所有文件 (*.*)")
    );

    if (filePaths.isEmpty()) {
        return;
    }

    ui->label->setText(tr("已选择 %1 本书").arg(filePaths.size()));
    emit booksSelected(filePaths);
}

void AddBookPage::openMultiFileBook()
{
    const QStringList filePaths = QFileDialog::getOpenFileNames(
        this,
        tr("选择多个章节文件"),
        QString(),
        tr("书籍文件 (*.txt *.md *.doc *.docx *.rtf *.epub);;所有文件 (*.*)")
    );

    if (filePaths.isEmpty()) {
        return;
    }

    ui->comingSoonLabel->setText(tr("已选择 %1 个文件").arg(filePaths.size()));
    emit multiBooksSelected(filePaths);
}
