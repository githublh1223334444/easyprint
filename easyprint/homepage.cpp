#include "homepage.h"
#include "ui_homepage.h"

#include <QStyle>

HomePage::HomePage(QWidget *parent)
    : QWidget(parent)
    , ui(new Ui::HomePage)
{
    ui->setupUi(this);

    connect(ui->btnHomeConnect, &QPushButton::clicked,
            this, &HomePage::connectToggled);
    connect(ui->btnSwitchPrinter, &QPushButton::clicked,
            this, &HomePage::switchPrinterRequested);
    connect(ui->btnPrint, &QPushButton::clicked,
            this, &HomePage::printRequested);
    connect(ui->btnPrintTest, &QPushButton::clicked,
            this, &HomePage::printTestRequested);
}

HomePage::~HomePage()
{
    delete ui;
}

void HomePage::setConnectionState(bool connected, const QString &info,
                                  const QString &printerName)
{
    ui->lblStatusDot->setProperty("state", connected ? QStringLiteral("on")
                                                     : QStringLiteral("off"));
    ui->lblStatusDot->style()->unpolish(ui->lblStatusDot);
    ui->lblStatusDot->style()->polish(ui->lblStatusDot);

    if (connected) {
        ui->lblPrinterName->setText(printerName.isEmpty()
                                        ? QStringLiteral("已连接打印机")
                                        : printerName);
        ui->lblPrinterDetail->setText(info);
    } else {
        ui->lblPrinterName->setText(QStringLiteral("未连接打印机"));
        ui->lblPrinterDetail->setText(QStringLiteral("请先连接打印机，或切换到其他打印机"));
    }

    ui->btnHomeConnect->setText(connected ? QStringLiteral("断开连接")
                                          : QStringLiteral("连接打印机"));
}

void HomePage::setNotice(const QString &text, const QString &level)
{
    ui->lblHomeNotice->setProperty("level", level);
    ui->lblHomeNotice->style()->unpolish(ui->lblHomeNotice);
    ui->lblHomeNotice->style()->polish(ui->lblHomeNotice);
    ui->lblHomeNotice->setText(text);
}

QString HomePage::printTitle() const
{
    return ui->editPrintTitle->text().trimmed();
}

QString HomePage::printBody() const
{
    return ui->editPrintBody->toPlainText().trimmed();
}
