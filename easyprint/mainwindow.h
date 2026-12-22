#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <QMainWindow>
#include "printerconnection.h"
#include "printerprofile.h"

QT_BEGIN_NAMESPACE
namespace Ui { class MainWindow; }
QT_END_NAMESPACE

class PrinterConfig;

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QWidget *parent = nullptr);
    ~MainWindow();

private slots:
    void onConnTypeChanged(int index);
    void onConnect();
    void onDisconnect();
    void onCommandSelected(int row);
    void onSendCommand();
    void onClearLog();
    void onSaveLog();
    void onConnChanged(bool connected);
    void onDataSent(qint64 bytes);
    void onDataReceived(const QByteArray &data);
    void onErrorOccurred(const QString &msg);
    void onManagePrinters();
    void onUsePrinter(const PrinterProfile &profile);

    // 首页（打印工作台）
    void onHomeConnectToggled();
    void onHomePrint();
    void onHomePrintTest();

private:
    Ui::MainWindow *ui;
    PrinterConnection *m_conn;
    PrinterConfig *m_config;
    QString m_currentPrinterName;
    PrinterProfile::PrinterKind m_currentKind = PrinterProfile::KindReceipt;

    // 根据当前选择构建指令
    QByteArray buildCommand();
    // 按当前打印机类型构建首页打印指令
    QByteArray buildHomePrintCommand(const QString &title, const QString &body);
    // 当前纸宽对应的打印机点行宽度（58mm=384, 80mm=576）
    int paperWidthDots() const;
    // 当前纸宽对应的整行字符数（58mm=32, 80mm=48）
    int paperColumns() const;
    // 生成与纸宽匹配的分隔线
    QString separatorLine() const;
    // 生成指令预览文本（超长数据自动截断，避免界面卡顿）
    static QString previewHex(const QByteArray &data);
    // 更新参数区的显示
    void updateParamHints(int row);
    // 刷新设备列表
    void refreshDeviceList();
    // 记录日志
    void appendLog(const QString &direction, const QByteArray &data);
    // 格式化 Hex 字符串
    static QString toHex(const QByteArray &data);
    // 启动时自动连接默认打印机
    void connectDefaultPrinter();
};
#endif // MAINWINDOW_H
