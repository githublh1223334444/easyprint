#include "printermanagerdialog.h"
#include "ui_printermanagerdialog.h"
#include "printerconfig.h"
#include "networkscanner.h"
#include "printerconnection.h"
#include "printcommand.h"

#include <QMessageBox>
#include <QFileDialog>
#include <QTableWidgetItem>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QComboBox>
#include <QLineEdit>
#include <QSpinBox>
#include <QCheckBox>
#include <QHeaderView>
#include <QSharedPointer>
#include <QApplication>

PrinterManagerDialog::PrinterManagerDialog(PrinterConfig *config, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::PrinterManagerDialog)
    , m_config(config)
    , m_scanner(new NetworkScanner(this))
{
    ui->setupUi(this);
    ui->tablePrinters->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);

    // 管理按钮
    connect(ui->btnAdd, &QPushButton::clicked, this, &PrinterManagerDialog::onAdd);
    connect(ui->btnEdit, &QPushButton::clicked, this, &PrinterManagerDialog::onEdit);
    connect(ui->btnDelete, &QPushButton::clicked, this, &PrinterManagerDialog::onDelete);
    connect(ui->btnSetDefault, &QPushButton::clicked, this, &PrinterManagerDialog::onSetDefault);
    connect(ui->btnTest, &QPushButton::clicked, this, &PrinterManagerDialog::onTest);

    // 扫描
    connect(ui->btnScan, &QPushButton::clicked, this, &PrinterManagerDialog::onScan);
    connect(m_scanner, &NetworkScanner::printerFound, this, &PrinterManagerDialog::onScanFound);
    connect(m_scanner, &NetworkScanner::progress, this, &PrinterManagerDialog::onScanProgress);
    connect(m_scanner, &NetworkScanner::finished, this, &PrinterManagerDialog::onScanFinished);
    connect(ui->btnAddFound, &QPushButton::clicked, this, &PrinterManagerDialog::onAddFound);

    // 导入导出
    connect(ui->btnImport, &QPushButton::clicked, this, &PrinterManagerDialog::onImport);
    connect(ui->btnExport, &QPushButton::clicked, this, &PrinterManagerDialog::onExport);

    // 使用/关闭
    connect(ui->btnUse, &QPushButton::clicked, this, &PrinterManagerDialog::onUse);
    connect(ui->btnClose, &QPushButton::clicked, this, &QDialog::reject);
    connect(ui->tablePrinters, &QTableWidget::cellDoubleClicked, this, [this](int, int) { onUse(); });

    // 选择变化时更新按钮状态
    connect(ui->tablePrinters, &QTableWidget::itemSelectionChanged, this, &PrinterManagerDialog::onSelectionChanged);

    refreshTable();
}

PrinterManagerDialog::~PrinterManagerDialog()
{
    delete ui;
}

void PrinterManagerDialog::refreshTable()
{
    const QList<PrinterProfile> &list = m_config->printers();
    ui->tablePrinters->setRowCount(list.size());
    for (int i = 0; i < list.size(); ++i) {
        const PrinterProfile &p = list[i];
        ui->tablePrinters->setItem(i, 0, new QTableWidgetItem(p.name));
        ui->tablePrinters->setItem(i, 1, new QTableWidgetItem(p.kindText()));
        ui->tablePrinters->setItem(i, 2, new QTableWidgetItem(p.connTypeText()));
        ui->tablePrinters->setItem(i, 3, new QTableWidgetItem(p.addressText()));
        ui->tablePrinters->setItem(i, 4, new QTableWidgetItem(p.isDefault ? QStringLiteral("★") : QString()));
    }
    onSelectionChanged();
}

int PrinterManagerDialog::currentRow() const
{
    return ui->tablePrinters->currentRow();
}

void PrinterManagerDialog::onSelectionChanged()
{
    bool has = currentRow() >= 0;
    ui->btnEdit->setEnabled(has);
    ui->btnDelete->setEnabled(has);
    ui->btnSetDefault->setEnabled(has);
    ui->btnTest->setEnabled(has);
    ui->btnUse->setEnabled(has);
}

// ==================== 增删改 ====================

void PrinterManagerDialog::onAdd()
{
    PrinterProfile p;
    p.name = QStringLiteral("打印机%1").arg(m_config->printers().size() + 1);
    if (editPrinter(p, true)) {
        m_config->addPrinter(p);
        refreshTable();
    }
}

void PrinterManagerDialog::onEdit()
{
    int row = currentRow();
    if (row < 0) return;
    PrinterProfile p = m_config->printers()[row];
    if (editPrinter(p, false)) {
        m_config->updatePrinter(row, p);
        refreshTable();
    }
}

void PrinterManagerDialog::onDelete()
{
    int row = currentRow();
    if (row < 0) return;
    const QString name = m_config->printers()[row].name;
    if (QMessageBox::question(this, QStringLiteral("删除确认"),
            QStringLiteral("确定删除打印机 \"%1\" 吗？").arg(name))
        == QMessageBox::Yes) {
        m_config->removePrinter(row);
        refreshTable();
    }
}

void PrinterManagerDialog::onSetDefault()
{
    int row = currentRow();
    if (row < 0) return;
    m_config->setDefault(row);
    refreshTable();
}

// ==================== 连接测试 ====================

void PrinterManagerDialog::onTest()
{
    int row = currentRow();
    if (row < 0) return;
    const PrinterProfile p = m_config->printers()[row];

    QApplication::setOverrideCursor(Qt::WaitCursor);

    PrinterConnection conn;
    QString errMsg;
    QObject::connect(&conn, &PrinterConnection::errorOccurred,
                     [&errMsg](const QString &m) { errMsg = m; });

    bool ok = false;
    switch (p.connType) {
    case PrinterProfile::ConnUsb:
        ok = conn.connectUsb(p.device);
        break;
    case PrinterProfile::ConnNetwork:
        ok = conn.connectNetwork(p.device, static_cast<quint16>(p.port));
        break;
    case PrinterProfile::ConnSerial:
#ifdef HAVE_SERIALPORT
        ok = conn.connectSerial(p.device, p.baud);
#else
        errMsg = QStringLiteral("串口功能不可用：未安装 Qt5 SerialPort 开发包");
#endif
        break;
    }

    // 连接成功后发送初始化指令验证
    if (ok) {
        QByteArray init = (p.kind == PrinterProfile::KindReceipt)
                              ? PrintCommand::escPosInit()   // ESC @
                              : QByteArrayLiteral("");        // TSPL 无需初始化
        if (!init.isEmpty() && conn.send(init) < 0) {
            ok = false;
            errMsg = QStringLiteral("连接成功但发送初始化指令失败");
        }
    }
    conn.disconnect();
    QApplication::restoreOverrideCursor();

    if (ok) {
        QMessageBox::information(this, QStringLiteral("测试结果"),
            QStringLiteral("打印机 \"%1\" 连接测试成功！").arg(p.name));
    } else {
        QMessageBox::warning(this, QStringLiteral("测试结果"),
            QStringLiteral("打印机 \"%1\" 连接测试失败：\n%2").arg(p.name, errMsg));
    }
}

// ==================== 局域网扫描 ====================

void PrinterManagerDialog::onScan()
{
    if (m_scanner->isRunning()) {
        m_scanner->stop();
        return;
    }

    QString subnet = ui->editSubnet->text().trimmed();
    // 校验子网前缀格式（如 192.168.1）
    QRegularExpression re(QStringLiteral("^\\d{1,3}\\.\\d{1,3}\\.\\d{1,3}$"));
    if (!re.match(subnet).hasMatch()) {
        QMessageBox::warning(this, QStringLiteral("提示"),
            QStringLiteral("子网前缀格式不正确，应为如 \"192.168.1\""));
        return;
    }

    ui->listFound->clear();
    m_foundList.clear();
    ui->btnAddFound->setEnabled(false);
    ui->btnScan->setText(QStringLiteral("停止扫描"));
    ui->lblScanStatus->setText(QStringLiteral("扫描中..."));
    m_scanner->start(subnet, 9100);
}

void PrinterManagerDialog::onScanFound(const QString &ip, int port)
{
    QString entry = QStringLiteral("%1:%2").arg(ip).arg(port);
    m_foundList << entry;
    ui->listFound->addItem(entry);
    ui->btnAddFound->setEnabled(true);
}

void PrinterManagerDialog::onScanProgress(int done, int total)
{
    ui->lblScanStatus->setText(QStringLiteral("扫描中... %1/%2").arg(done).arg(total));
}

void PrinterManagerDialog::onScanFinished(int scanned, int found)
{
    ui->btnScan->setText(QStringLiteral("开始扫描"));
    ui->lblScanStatus->setText(QStringLiteral("扫描完成：共探测 %1 台主机，发现 %2 台打印机")
                                   .arg(scanned).arg(found));
    if (m_foundList.isEmpty()) {
        ui->btnAddFound->setEnabled(false);
    }
}

void PrinterManagerDialog::onAddFound()
{
    QListWidgetItem *item = ui->listFound->currentItem();
    if (!item) return;

    QString ip = item->text().split(QStringLiteral(":")).first();
    PrinterProfile p;
    p.name = QStringLiteral("网络打印机-%1").arg(ip);
    p.connType = PrinterProfile::ConnNetwork;
    p.device = ip;
    p.port = 9100;
    if (editPrinter(p, true)) {
        m_config->addPrinter(p);
        refreshTable();
    }
}

// ==================== 导入导出 ====================

void PrinterManagerDialog::onImport()
{
    QString path = QFileDialog::getOpenFileName(this, QStringLiteral("导入打印机配置"),
        QString(), QStringLiteral("JSON 文件 (*.json);;所有文件 (*)"));
    if (path.isEmpty()) return;

    if (m_config->importFrom(path)) {
        refreshTable();
        QMessageBox::information(this, QStringLiteral("导入成功"), QStringLiteral("打印机配置导入成功"));
    } else {
        QMessageBox::warning(this, QStringLiteral("导入失败"),
            QStringLiteral("文件格式错误或无新增打印机"));
    }
}

void PrinterManagerDialog::onExport()
{
    if (m_config->printers().isEmpty()) {
        QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("当前没有打印机配置可导出"));
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("导出打印机配置"),
        QStringLiteral("printers.json"), QStringLiteral("JSON 文件 (*.json)"));
    if (path.isEmpty()) return;

    if (m_config->exportTo(path)) {
        QMessageBox::information(this, QStringLiteral("导出成功"), QStringLiteral("配置已导出到:\n") + path);
    } else {
        QMessageBox::warning(this, QStringLiteral("导出失败"), QStringLiteral("无法写入文件"));
    }
}

// ==================== 使用并连接 ====================

void PrinterManagerDialog::onUse()
{
    int row = currentRow();
    if (row < 0) return;
    emit usePrinter(m_config->printers()[row]);
    accept();
}

// ==================== 编辑对话框 ====================

bool PrinterManagerDialog::editPrinter(PrinterProfile &p, bool isNew)
{
    QDialog dlg(this);
    dlg.setWindowTitle(isNew ? QStringLiteral("添加打印机") : QStringLiteral("编辑打印机"));
    dlg.setMinimumWidth(360);

    QFormLayout *form = new QFormLayout(&dlg);

    QLineEdit *editName = new QLineEdit(p.name, &dlg);
    form->addRow(QStringLiteral("名称:"), editName);

    QComboBox *cmbKind = new QComboBox(&dlg);
    cmbKind->addItem(QStringLiteral("小票/热敏 (ESC/POS)"), PrinterProfile::KindReceipt);
    cmbKind->addItem(QStringLiteral("标签 (TSPL)"), PrinterProfile::KindLabel);
    cmbKind->setCurrentIndex(static_cast<int>(p.kind));
    form->addRow(QStringLiteral("打印机类型:"), cmbKind);

    QComboBox *cmbConn = new QComboBox(&dlg);
    cmbConn->addItem(QStringLiteral("USB"), PrinterProfile::ConnUsb);
    cmbConn->addItem(QStringLiteral("网络 (TCP)"), PrinterProfile::ConnNetwork);
    cmbConn->addItem(QStringLiteral("串口"), PrinterProfile::ConnSerial);
    cmbConn->setCurrentIndex(static_cast<int>(p.connType));
    form->addRow(QStringLiteral("连接方式:"), cmbConn);

    // 设备/地址
    QComboBox *cmbDevice = new QComboBox(&dlg);
    cmbDevice->setEditable(true);
    form->addRow(QStringLiteral("设备/地址:"), cmbDevice);

    QSpinBox *spinPort = new QSpinBox(&dlg);
    spinPort->setRange(1, 65535);
    spinPort->setValue(p.port);
    form->addRow(QStringLiteral("网络端口:"), spinPort);

    QComboBox *cmbBaud = new QComboBox(&dlg);
    cmbBaud->addItems({QStringLiteral("9600"), QStringLiteral("19200"), QStringLiteral("115200")});
    cmbBaud->setCurrentText(QString::number(p.baud));
    form->addRow(QStringLiteral("波特率:"), cmbBaud);

    QCheckBox *chkDefault = new QCheckBox(QStringLiteral("设为默认打印机"), &dlg);
    chkDefault->setChecked(p.isDefault);
    form->addRow(QString(), chkDefault);

    QDialogButtonBox *btns = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);

    // 联动：连接方式变化时刷新设备列表和端口/波特率显隐
    auto refreshDevices = [this, &form, cmbConn, cmbDevice, spinPort, cmbBaud]() {
        int type = cmbConn->currentData().toInt();
        bool isNet = (type == PrinterProfile::ConnNetwork);
        bool isSerial = (type == PrinterProfile::ConnSerial);
        spinPort->setVisible(isNet);
        cmbBaud->setVisible(isSerial);
        // 找到端口/波特率所在行的标签一并隐藏
        QLabel *portLbl = qobject_cast<QLabel *>(form->labelForField(spinPort));
        QLabel *baudLbl = qobject_cast<QLabel *>(form->labelForField(cmbBaud));
        if (portLbl) portLbl->setVisible(isNet);
        if (baudLbl) baudLbl->setVisible(isSerial);

        cmbDevice->clear();
        if (type == PrinterProfile::ConnUsb) {
            QStringList devices = PrinterConnection::availableUsbDevices();
            if (devices.isEmpty()) devices << QStringLiteral("/dev/usb/lp0");
            cmbDevice->addItems(devices);
        } else if (isNet) {
            cmbDevice->addItem(QStringLiteral("192.168.1.100"));
        } else {
#ifdef HAVE_SERIALPORT
            QStringList ports = PrinterConnection::availableSerialPorts();
            if (ports.isEmpty()) ports << QStringLiteral("/dev/ttyUSB0");
            cmbDevice->addItems(ports);
#else
            cmbDevice->addItem(QStringLiteral("/dev/ttyUSB0"));
#endif
        }
    };
    QObject::connect(cmbConn, QOverload<int>::of(&QComboBox::currentIndexChanged),
                     &dlg, [refreshDevices](int) { refreshDevices(); });

    // 预填当前值
    refreshDevices();
    cmbDevice->setCurrentText(p.device);

    if (dlg.exec() != QDialog::Accepted) {
        return false;
    }

    QString name = editName->text().trimmed();
    if (name.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("打印机名称不能为空"));
        return false;
    }

    p.name = name;
    p.kind = static_cast<PrinterProfile::PrinterKind>(cmbKind->currentData().toInt());
    p.connType = static_cast<PrinterProfile::ConnType>(cmbConn->currentData().toInt());
    p.device = cmbDevice->currentText().trimmed();
    p.port = spinPort->value();
    p.baud = cmbBaud->currentText().toInt();
    p.isDefault = chkDefault->isChecked();
    return true;
}
