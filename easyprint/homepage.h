#ifndef HOMEPAGE_H
#define HOMEPAGE_H

#include <QString>
#include <QWidget>

namespace Ui { class HomePage; }

/**
 * @brief 面向客户的打印工作台：只展示打印机状态与打印内容，隐藏指令细节
 */
class HomePage : public QWidget
{
    Q_OBJECT

public:
    explicit HomePage(QWidget *parent = nullptr);
    ~HomePage();

    // 更新打印机状态卡片
    void setConnectionState(bool connected, const QString &info,
                            const QString &printerName = QString());
    // 显示底部提示，level: info / success / error
    void setNotice(const QString &text, const QString &level = QStringLiteral("info"));

    QString printTitle() const;
    QString printBody() const;

signals:
    void connectToggled();
    void switchPrinterRequested();
    void printRequested();
    void printTestRequested();

private:
    Ui::HomePage *ui;
};

#endif // HOMEPAGE_H
