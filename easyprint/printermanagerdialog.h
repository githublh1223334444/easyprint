#ifndef PRINTERMANAGERDIALOG_H
#define PRINTERMANAGERDIALOG_H

#include <QDialog>
#include "printerprofile.h"

class PrinterConfig;
class NetworkScanner;

namespace Ui { class PrinterManagerDialog; }

/**
 * @brief 打印机管理对话框：打印机列表增删改查、默认设置、连接测试、局域网扫描、配置导入导出
 */
class PrinterManagerDialog : public QDialog
{
    Q_OBJECT
public:
    explicit PrinterManagerDialog(PrinterConfig *config, QWidget *parent = nullptr);
    ~PrinterManagerDialog();

signals:
    // 用户选择"使用并连接"时发出
    void usePrinter(const PrinterProfile &profile);

private slots:
    void onAdd();
    void onEdit();
    void onDelete();
    void onSetDefault();
    void onTest();
    void onScan();
    void onScanFound(const QString &ip, int port);
    void onScanProgress(int done, int total);
    void onScanFinished(int scanned, int found);
    void onAddFound();
    void onImport();
    void onExport();
    void onUse();
    void onSelectionChanged();

private:
    Ui::PrinterManagerDialog *ui;
    PrinterConfig *m_config;
    NetworkScanner *m_scanner;
    QStringList m_foundList;   // 发现的 "ip:port"

    void refreshTable();
    int currentRow() const;
    bool editPrinter(PrinterProfile &p, bool isNew);
};

#endif // PRINTERMANAGERDIALOG_H
