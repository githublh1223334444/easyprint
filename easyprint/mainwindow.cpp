#include "mainwindow.h"
#include "ui_mainwindow.h"
#include "homepage.h"
#include "printcommand.h"
#include "printerconfig.h"
#include "printermanagerdialog.h"

#include <QDateTime>
#include <QFileDialog>
#include <QMessageBox>
#include <QScrollBar>
#include <QFile>
#include <QTextStream>
#include <QComboBox>
#include <QSettings>
#include <QShortcut>

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
    , m_conn(new PrinterConnection(this))
    , m_config(new PrinterConfig(this))
{
    ui->setupUi(this);

    // 加载打印机配置
    m_config->load();

    // 保留原“打印机管理”快捷键（菜单已移除）
    QShortcut *shortcutManage = new QShortcut(QKeySequence(QStringLiteral("Ctrl+M")), this);
    connect(shortcutManage, &QShortcut::activated, this, &MainWindow::onManagePrinters);

    // 左侧导航与设置页按钮
    connect(ui->btnNavHome, &QPushButton::clicked, this, [this] {
        ui->stackPages->setCurrentWidget(ui->homePage);
    });
    connect(ui->btnNavSettings, &QPushButton::clicked, this, [this] {
        ui->stackPages->setCurrentWidget(ui->pageSettings);
    });
    connect(ui->btnManagePrinters, &QPushButton::clicked, this, &MainWindow::onManagePrinters);

    // 首页交互
    connect(ui->homePage, &HomePage::connectToggled, this, &MainWindow::onHomeConnectToggled);
    connect(ui->homePage, &HomePage::switchPrinterRequested, this, &MainWindow::onManagePrinters);
    connect(ui->homePage, &HomePage::printRequested, this, &MainWindow::onHomePrint);
    connect(ui->homePage, &HomePage::printTestRequested, this, &MainWindow::onHomePrintTest);

    // 连接管理信号
    connect(m_conn, &PrinterConnection::connectionChanged, this, &MainWindow::onConnChanged);
    connect(m_conn, &PrinterConnection::dataSent, this, &MainWindow::onDataSent);
    connect(m_conn, &PrinterConnection::dataReceived, this, &MainWindow::onDataReceived);
    connect(m_conn, &PrinterConnection::errorOccurred, this, &MainWindow::onErrorOccurred);

    // 按钮/列表信号
    connect(ui->cmbConnType, SIGNAL(currentIndexChanged(int)), this, SLOT(onConnTypeChanged(int)));
    connect(ui->btnConnect, &QPushButton::clicked, this, &MainWindow::onConnect);
    connect(ui->btnDisconnect, &QPushButton::clicked, this, &MainWindow::onDisconnect);
    connect(ui->listCommands, &QListWidget::currentRowChanged, this, &MainWindow::onCommandSelected);
    connect(ui->btnSendCommand, &QPushButton::clicked, this, &MainWindow::onSendCommand);
    connect(ui->btnClearLog, &QPushButton::clicked, this, &MainWindow::onClearLog);
    connect(ui->btnSaveLog, &QPushButton::clicked, this, &MainWindow::onSaveLog);

    // 初始化设备列表
    refreshDeviceList();
    onConnTypeChanged(0);

    // 恢复纸宽设置（0 = 58mm，1 = 80mm）
    QSettings settings;
    int paperIdx = settings.value(QStringLiteral("paperWidth"), 0).toInt();
    if (paperIdx < 0 || paperIdx > 1) paperIdx = 0;
    ui->cmbPaperWidth->setCurrentIndex(paperIdx);

    // 纸宽切换时持久化并刷新指令预览
    connect(ui->cmbPaperWidth, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, [this](int idx) {
        QSettings s;
        s.setValue(QStringLiteral("paperWidth"), idx);
        QByteArray cmd = buildCommand();
        if (!cmd.isEmpty()) {
            ui->lblHexPreview->setText(QStringLiteral("Hex 预览: ") + previewHex(cmd));
        }
    });

    // 启动时自动连接默认打印机
    connectDefaultPrinter();
}

MainWindow::~MainWindow()
{
    delete ui;
}

// ==================== 连接管理 ====================

void MainWindow::onConnTypeChanged(int index)
{
    // 0=USB, 1=网络, 2=串口
    bool isUsb = (index == 0);
    bool isNet = (index == 1);
    bool isSerial = (index == 2);

    ui->lblDevice->setText(isNet ? QStringLiteral("IP 地址:") : QStringLiteral("设备路径:"));
    ui->cmbDevice->clear();

    if (isUsb) {
        QStringList devices = PrinterConnection::availableUsbDevices();
        if (devices.isEmpty()) {
            ui->cmbDevice->addItem(QStringLiteral("/dev/usb/lp0"));
        } else {
            ui->cmbDevice->addItems(devices);
        }
    } else if (isNet) {
        ui->cmbDevice->addItem(QStringLiteral("192.168.1.100"));
    } else if (isSerial) {
#ifdef HAVE_SERIALPORT
        QStringList ports = PrinterConnection::availableSerialPorts();
        if (ports.isEmpty()) {
            ui->cmbDevice->addItem(QStringLiteral("/dev/ttyUSB0"));
        } else {
            ui->cmbDevice->addItems(ports);
        }
#else
        ui->cmbDevice->addItem(QStringLiteral("/dev/ttyUSB0"));
#endif
    }

    // 端口和波特率的显隐
    ui->lblPort->setVisible(isNet);
    ui->spinPort->setVisible(isNet);
    ui->lblBaud->setVisible(isSerial);
    ui->cmbBaud->setVisible(isSerial);
}

void MainWindow::refreshDeviceList()
{
    // 由 onConnTypeChanged 触发刷新
    onConnTypeChanged(ui->cmbConnType->currentIndex());
}

void MainWindow::onConnect()
{
    int type = ui->cmbConnType->currentIndex();
    QString device = ui->cmbDevice->currentText().trimmed();

    if (type == 0) {
        // USB
        m_conn->connectUsb(device);
    } else if (type == 1) {
        // 网络
        quint16 port = static_cast<quint16>(ui->spinPort->value());
        m_conn->connectNetwork(device, port);
    } else if (type == 2) {
        // 串口
#ifdef HAVE_SERIALPORT
        qint32 baud = ui->cmbBaud->currentText().toInt();
        m_conn->connectSerial(device, baud);
#else
        QMessageBox::warning(this, QStringLiteral("提示"),
            QStringLiteral("串口功能不可用：未安装 Qt5 SerialPort 开发包 (libqt5serialport5-dev)"));
#endif
    }
}

void MainWindow::onDisconnect()
{
    m_conn->disconnect();
}

void MainWindow::onConnChanged(bool connected)
{
    ui->btnConnect->setEnabled(!connected);
    ui->btnDisconnect->setEnabled(connected);
    ui->cmbConnType->setEnabled(!connected);
    ui->cmbDevice->setEnabled(!connected);
    ui->spinPort->setEnabled(!connected);
    ui->cmbBaud->setEnabled(!connected);

    if (connected) {
        ui->lblStatus->setText(QStringLiteral("状态: 已连接 - ") + m_conn->connectionInfo());
        ui->lblStatus->setStyleSheet(QStringLiteral("color: #16a34a; font-weight: bold;"));
        ui->homePage->setConnectionState(true, m_conn->connectionInfo(), m_currentPrinterName);
        ui->homePage->setNotice(QStringLiteral("打印机已连接，可以开始打印"), QStringLiteral("success"));
    } else {
        ui->lblStatus->setText(QStringLiteral("状态: 未连接"));
        ui->lblStatus->setStyleSheet(QStringLiteral("color: #6b7280; font-weight: bold;"));
        ui->homePage->setConnectionState(false, QString());
        ui->homePage->setNotice(QStringLiteral("打印机已断开"), QStringLiteral("info"));
    }
}

// ==================== 指令选择和发送 ====================

void MainWindow::onCommandSelected(int row)
{
    if (row < 0) return;
    updateParamHints(row);

    // 清空参数输入
    ui->editParam1->clear();
    ui->editParam2->clear();
    ui->editParam3->clear();
    ui->editMultiLine->clear();
    ui->lblHexPreview->setText(QStringLiteral("Hex 预览: (未生成)"));

    // 预填默认值
    switch (row) {
    case 0: // ESC/POS 文本
        ui->editMultiLine->setPlainText(QStringLiteral("Hello World!\n打印机测试\n中文打印测试"));
        break;
    case 1: // ESC/POS 条码
        ui->editParam1->setText(QStringLiteral("123456789012"));
        break;
    case 2: // ESC/POS 二维码
        ui->editParam1->setText(QStringLiteral("https://example.com"));
        break;
    case 3: // 格式控制
        ui->editParam1->setText(QStringLiteral("1"));   // 对齐
        ui->editParam2->setText(QStringLiteral("0"));   // 字号
        ui->editParam3->setText(QStringLiteral("1"));   // 加粗
        break;
    case 5: // 走纸
        ui->editParam1->setText(QStringLiteral("5"));
        break;
    case 7: // ESC/POS 自定义Hex
        ui->editMultiLine->setPlainText(QStringLiteral("1B 40"));
        break;
    case 8: // TSPL 文本
        ui->editParam1->setText(QStringLiteral("100"));   // x
        ui->editParam2->setText(QStringLiteral("50"));    // y
        ui->editMultiLine->setPlainText(QStringLiteral("标签测试"));
        break;
    case 9: // TSPL 条码
        ui->editParam1->setText(QStringLiteral("100"));   // x
        ui->editParam2->setText(QStringLiteral("50"));    // y
        ui->editParam3->setText(QStringLiteral("12345678")); // data
        break;
    case 10: // TSPL 二维码
        ui->editParam1->setText(QStringLiteral("100"));   // x
        ui->editParam2->setText(QStringLiteral("50"));    // y
        ui->editParam3->setText(QStringLiteral("https://example.com")); // data
        break;
    case 11: // TSPL 标签设置
        ui->editParam1->setText(QStringLiteral("40"));    // 宽 mm
        ui->editParam2->setText(QStringLiteral("30"));    // 高 mm
        ui->editParam3->setText(QStringLiteral("2"));      // 间隙 mm
        break;
    case 12: // TSPL 打印
        ui->editParam1->setText(QStringLiteral("1"));      // 数量
        break;
    case 13: // TSPL 自定义Hex
        ui->editMultiLine->setPlainText(QStringLiteral("SIZE 40 mm,30 mm"));
        break;
    case 14: // ESC/POS 一键小票全能测试
        ui->editMultiLine->setPlainText(QStringLiteral("EasyPrint 小票功能验证"));
        break;
    }
}

void MainWindow::updateParamHints(int row)
{
    // 参数标签和提示文本
    struct ParamInfo { QString p1, p2, p3, hint; };

    const ParamInfo infos[] = {
        {QStringLiteral("打印文本:"), {}, {}, QStringLiteral("在下方多行文本框中输入要打印的内容")},
        {QStringLiteral("条码数据:"), {}, {}, QStringLiteral("输入 CODE128 条码内容")},
        {QStringLiteral("二维码内容:"), {}, {}, QStringLiteral("输入二维码内容（URL/文本）")},
        {QStringLiteral("对齐(0左/1中/2右):"), QStringLiteral("字号(0-7):"), QStringLiteral("加粗(0/1):"), QStringLiteral("设置文本格式后打印测试行")},
        {QStringLiteral(), {}, {}, QStringLiteral("发送切纸指令（全切）")},
        {QStringLiteral("走纸行数:"), {}, {}, QStringLiteral("输入要走纸的行数")},
        {QStringLiteral(), {}, {}, QStringLiteral("发送 ESC @ 初始化指令")},
        {QStringLiteral(), {}, {}, QStringLiteral("在下方输入十六进制指令，如: 1B 40 1B 61 01")},
        {QStringLiteral("X 坐标:"), QStringLiteral("Y 坐标:"), {}, QStringLiteral("在下方输入标签文本内容")},
        {QStringLiteral("X 坐标:"), QStringLiteral("Y 坐标:"), QStringLiteral("条码数据:"), QStringLiteral("TSPL CODE128 条码")},
        {QStringLiteral("X 坐标:"), QStringLiteral("Y 坐标:"), QStringLiteral("二维码内容:"), QStringLiteral("TSPL 二维码")},
        {QStringLiteral("宽度(mm):"), QStringLiteral("高度(mm):"), QStringLiteral("间隙(mm):"), QStringLiteral("设置标签尺寸+速度+密度+方向")},
        {QStringLiteral("打印数量:"), {}, {}, QStringLiteral("发送 TSPL PRINT 指令")},
        {QStringLiteral(), {}, {}, QStringLiteral("在下方输入 TSPL 文本指令或十六进制指令")},
        {QStringLiteral(), {}, {}, QStringLiteral("一键验证：中文、格式、条码、二维码、切纸全功能")},
    };

    const ParamInfo &info = infos[row];
    ui->lblParam1->setText(info.p1.isEmpty() ? QStringLiteral("参数1:") : info.p1);
    ui->lblParam2->setText(info.p2.isEmpty() ? QStringLiteral("参数2:") : info.p2);
    ui->lblParam3->setText(info.p3.isEmpty() ? QStringLiteral("参数3:") : info.p3);
    ui->lblHint->setText(info.hint);

    // 参数输入框的显隐
    bool p1Visible = !info.p1.isEmpty() || row == 5 || row == 12;
    ui->lblParam1->setVisible(p1Visible);
    ui->editParam1->setVisible(p1Visible);
    ui->lblParam2->setVisible(!info.p2.isEmpty());
    ui->editParam2->setVisible(!info.p2.isEmpty());
    ui->lblParam3->setVisible(!info.p3.isEmpty());
    ui->editParam3->setVisible(!info.p3.isEmpty());
}

QByteArray MainWindow::buildCommand()
{
    int row = ui->listCommands->currentRow();
    if (row < 0) return QByteArray();

    QString p1 = ui->editParam1->text().trimmed();
    QString p2 = ui->editParam2->text().trimmed();
    QString p3 = ui->editParam3->text().trimmed();
    QString multi = ui->editMultiLine->toPlainText();

    switch (row) {
    case 0: { // ESC/POS 打印文本
        QByteArray cmd = PrintCommand::escPosInit();
        cmd += multi.toUtf8();
        cmd += PrintCommand::escPosNewLine();
        return cmd;
    }
    case 1: { // ESC/POS 条码
        QByteArray cmd = PrintCommand::escPosInit();
        cmd += PrintCommand::escPosAlign(1);
        cmd += PrintCommand::escPosBarcode(p1);
        cmd += PrintCommand::escPosNewLine();
        return cmd;
    }
    case 2: { // ESC/POS 二维码
        QByteArray cmd = PrintCommand::escPosInit();
        cmd += PrintCommand::escPosAlign(1);
        cmd += PrintCommand::escPosQrBitmap(p1, paperWidthDots());
        cmd += PrintCommand::escPosNewLine();
        return cmd;
    }
    case 3: { // ESC/POS 格式控制
        QByteArray cmd = PrintCommand::escPosInit();
        cmd += PrintCommand::escPosAlign(p1.toInt());
        cmd += PrintCommand::escPosFontSize(p2.toInt());
        cmd += PrintCommand::escPosBold(p3.toInt() != 0);
        cmd += QStringLiteral("格式测试文本 ABC123").toUtf8();
        cmd += PrintCommand::escPosNewLine();
        return cmd;
    }
    case 4: { // ESC/POS 切纸
        return PrintCommand::escPosCut();
    }
    case 5: { // ESC/POS 走纸
        return PrintCommand::escPosFeedLines(p1.toInt());
    }
    case 6: { // ESC/POS 初始化
        return PrintCommand::escPosInit();
    }
    case 7: { // ESC/POS 自定义Hex
        return PrintCommand::fromHex(multi);
    }
    case 8: { // TSPL 文本
        QByteArray cmd;
        cmd += PrintCommand::tsplSize(40, 30);
        cmd += PrintCommand::tsplSpeed(4);
        cmd += PrintCommand::tsplDirection(0);
        cmd += PrintCommand::tsplText(p1.toInt(), p2.toInt(), multi);
        cmd += PrintCommand::tsplPrint(1);
        return cmd;
    }
    case 9: { // TSPL 条码
        QByteArray cmd;
        cmd += PrintCommand::tsplSize(40, 30);
        cmd += PrintCommand::tsplSpeed(4);
        cmd += PrintCommand::tsplBarcode(p1.toInt(), p2.toInt(), QStringLiteral("128"), 100, p3);
        cmd += PrintCommand::tsplPrint(1);
        return cmd;
    }
    case 10: { // TSPL 二维码
        QByteArray cmd;
        cmd += PrintCommand::tsplSize(40, 30);
        cmd += PrintCommand::tsplSpeed(4);
        cmd += PrintCommand::tsplQrCode(p1.toInt(), p2.toInt(), 5, p3);
        cmd += PrintCommand::tsplPrint(1);
        return cmd;
    }
    case 11: { // TSPL 标签设置
        QByteArray cmd;
        cmd += PrintCommand::tsplSize(p1.toInt(), p2.toInt(), p3.toInt());
        cmd += PrintCommand::tsplSpeed(4);
        cmd += PrintCommand::tsplDensity(8);
        cmd += PrintCommand::tsplDirection(0);
        return cmd;
    }
    case 12: { // TSPL 打印
        return PrintCommand::tsplPrint(p1.toInt());
    }
    case 13: { // TSPL 自定义Hex/文本
        return multi.toUtf8();
    }
    case 14: { // ESC/POS 一键小票全能测试
        QByteArray cmd;
        // ---- 初始化 + 切 GBK 代码页 ----
        cmd += PrintCommand::escPosInit();

        // ---- 居中大字号标题（中文） ----
        cmd += PrintCommand::escPosAlign(1);                    // 居中
        cmd += PrintCommand::escPosFontSize(7);                 // 最大字号
        cmd += PrintCommand::escPosBold(true);
        cmd += PrintCommand::escPosText(QStringLiteral("易印小票全能测试"));
        cmd += PrintCommand::escPosNewLine(2);

        // ---- 分隔线 ----
        cmd += PrintCommand::escPosAlign(0);                    // 左对齐
        cmd += PrintCommand::escPosFontSize(0);                 // 正常字号
        cmd += PrintCommand::escPosBold(false);
        cmd += PrintCommand::escPosText(separatorLine());
        cmd += PrintCommand::escPosNewLine();

        // ---- 普通文本行 ----
        cmd += PrintCommand::escPosText(QStringLiteral("商品名称：测试商品 A"));
        cmd += PrintCommand::escPosNewLine();
        cmd += PrintCommand::escPosText(QStringLiteral("单价：￥ 99.00      数量：2"));
        cmd += PrintCommand::escPosNewLine();

        // ---- 加粗行（合计） ----
        cmd += PrintCommand::escPosBold(true);
        cmd += PrintCommand::escPosText(QStringLiteral("合计金额：￥ 198.00"));
        cmd += PrintCommand::escPosNewLine();
        cmd += PrintCommand::escPosBold(false);

        // ---- 下划线行（卡号） ----
        cmd += PrintCommand::escPosUnderline(true);
        cmd += PrintCommand::escPosText(QStringLiteral("会员卡号：VIP12345678"));
        cmd += PrintCommand::escPosNewLine();
        cmd += PrintCommand::escPosUnderline(false);

        // ---- 分隔线 ----
        cmd += PrintCommand::escPosText(separatorLine());
        cmd += PrintCommand::escPosNewLine(2);

        // ---- 居中二维码 ----
        cmd += PrintCommand::escPosAlign(1);
        cmd += PrintCommand::escPosText(QStringLiteral("【二维码】"));
        cmd += PrintCommand::escPosNewLine();
        cmd += PrintCommand::escPosQrBitmap(QStringLiteral("https://easyprint.example.com/verify/202611040001"), paperWidthDots());
        cmd += PrintCommand::escPosNewLine(2);

        // ---- 居中条码 ----
        cmd += PrintCommand::escPosText(QStringLiteral("【条码】"));
        cmd += PrintCommand::escPosNewLine();
        cmd += PrintCommand::escPosBarcode(QStringLiteral("1234567890"));
        cmd += PrintCommand::escPosNewLine(2);

        // ---- 靠右打印时间 ----
        cmd += PrintCommand::escPosAlign(2);                    // 右对齐
        cmd += PrintCommand::escPosText(QDateTime::currentDateTime().toString(
            QStringLiteral("yyyy-MM-dd hh:mm:ss")));
        cmd += PrintCommand::escPosNewLine(2);

        // ---- 走纸 + 切纸 ----
        cmd += PrintCommand::escPosFeedLines(3);
        cmd += PrintCommand::escPosCut();
        return cmd;
    }
    default:
        return QByteArray();
    }
}

void MainWindow::onSendCommand()
{
    if (!m_conn->isConnected()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请先连接打印机"));
        return;
    }

    QByteArray cmd = buildCommand();
    if (cmd.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("提示"), QStringLiteral("请选择一个指令项"));
        return;
    }

    // 可选：发送后自动追加切纸指令（仅对 ESC/POS 指令生效，通过是否包含 ESC @ 特征字节判断）
    if (ui->chkAutoCut->isChecked() && cmd.contains('\x1B')) {
        cmd += PrintCommand::escPosCut();
    }

    // 更新 Hex 预览（超长位图数据自动截断）
    ui->lblHexPreview->setText(QStringLiteral("Hex 预览: ") + previewHex(cmd));

    // 发送
    qint64 sent = m_conn->send(cmd);
    if (sent < 0) {
        QMessageBox::warning(this, QStringLiteral("错误"), QStringLiteral("发送指令失败"));
    }
}

// ==================== 日志 ====================

void MainWindow::onDataSent(qint64 bytes)
{
    appendLog(QStringLiteral(">>>"), QByteArray::number(bytes) + " bytes sent");
}

void MainWindow::onDataReceived(const QByteArray &data)
{
    appendLog(QStringLiteral("<<<"), data);
}

void MainWindow::onErrorOccurred(const QString &msg)
{
    appendLog(QStringLiteral("[ERROR]"), msg.toUtf8());
    ui->homePage->setNotice(msg, QStringLiteral("error"));
}

void MainWindow::onClearLog()
{
    ui->editLog->clear();
}

void MainWindow::onSaveLog()
{
    QString path = QFileDialog::getSaveFileName(this, QStringLiteral("保存日志"),
        QStringLiteral("printer_log_%1.txt").arg(
            QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss"))),
        QStringLiteral("文本文件 (*.txt);;所有文件 (*)"));
    if (path.isEmpty()) return;

    QFile file(path);
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(ui->editLog->toPlainText().toUtf8());
        file.close();
        QMessageBox::information(this, QStringLiteral("保存成功"), QStringLiteral("日志已保存到:\n") + path);
    } else {
        QMessageBox::warning(this, QStringLiteral("保存失败"), QStringLiteral("无法写入文件: ") + path);
    }
}

// ==================== 打印机管理 ====================

void MainWindow::onManagePrinters()
{
    PrinterManagerDialog dlg(m_config, this);
    connect(&dlg, &PrinterManagerDialog::usePrinter, this, &MainWindow::onUsePrinter);
    dlg.exec();
}

void MainWindow::onUsePrinter(const PrinterProfile &profile)
{
    // 按配置填充连接栏
    m_currentPrinterName = profile.name;
    m_currentKind = profile.kind;
    ui->cmbConnType->setCurrentIndex(static_cast<int>(profile.connType));
    ui->cmbDevice->setCurrentText(profile.device);
    ui->spinPort->setValue(profile.port);
    ui->cmbBaud->setCurrentText(QString::number(profile.baud));

    appendLog(QStringLiteral("[INFO]"),
              QStringLiteral("使用打印机: %1 (%2)")
                  .arg(profile.name, profile.addressText()).toUtf8());

    // 立即连接
    onConnect();
}

void MainWindow::connectDefaultPrinter()
{
    int idx = m_config->defaultIndex();
    if (idx < 0) return;
    const PrinterProfile p = m_config->printers()[idx];

    m_currentPrinterName = p.name;
    m_currentKind = p.kind;
    ui->cmbConnType->setCurrentIndex(static_cast<int>(p.connType));
    ui->cmbDevice->setCurrentText(p.device);
    ui->spinPort->setValue(p.port);
    ui->cmbBaud->setCurrentText(QString::number(p.baud));

    appendLog(QStringLiteral("[INFO]"),
              QStringLiteral("自动连接默认打印机: %1 (%2)")
                  .arg(p.name, p.addressText()).toUtf8());
    onConnect();
}

// ==================== 首页（打印工作台） ====================

void MainWindow::onHomeConnectToggled()
{
    if (m_conn->isConnected()) {
        m_conn->disconnect();
        return;
    }

    if (ui->cmbDevice->currentText().trimmed().isEmpty()) {
        ui->homePage->setNotice(QStringLiteral("未找到可用设备，请先在“设置”中添加打印机"),
                                QStringLiteral("error"));
        return;
    }

    ui->homePage->setNotice(QStringLiteral("正在连接打印机..."));
    onConnect();
}

void MainWindow::onHomePrint()
{
    if (!m_conn->isConnected()) {
        ui->homePage->setNotice(QStringLiteral("请先连接打印机"), QStringLiteral("error"));
        return;
    }

    const QString title = ui->homePage->printTitle();
    const QString body = ui->homePage->printBody();
    if (title.isEmpty() && body.isEmpty()) {
        ui->homePage->setNotice(QStringLiteral("请输入需要打印的内容"), QStringLiteral("error"));
        return;
    }

    if (m_conn->send(buildHomePrintCommand(title, body)) < 0) {
        ui->homePage->setNotice(QStringLiteral("发送失败，请检查打印机连接"), QStringLiteral("error"));
        return;
    }

    appendLog(QStringLiteral("[INFO]"), QStringLiteral("打印内容").toUtf8());
    ui->homePage->setNotice(QStringLiteral("已发送打印任务"), QStringLiteral("success"));
}

void MainWindow::onHomePrintTest()
{
    if (!m_conn->isConnected()) {
        ui->homePage->setNotice(QStringLiteral("请先连接打印机"), QStringLiteral("error"));
        return;
    }

    const QString body = QStringLiteral("易印 EasyPrint\n打印机工作正常\n%1")
                             .arg(QDateTime::currentDateTime().toString(
                                 QStringLiteral("yyyy-MM-dd hh:mm:ss")));
    if (m_conn->send(buildHomePrintCommand(QStringLiteral("打印测试"), body)) < 0) {
        ui->homePage->setNotice(QStringLiteral("发送失败，请检查打印机连接"), QStringLiteral("error"));
        return;
    }

    appendLog(QStringLiteral("[INFO]"), QStringLiteral("打印测试页").toUtf8());
    ui->homePage->setNotice(QStringLiteral("测试页已发送，请查看打印机出纸"), QStringLiteral("success"));
}

QByteArray MainWindow::buildHomePrintCommand(const QString &title, const QString &body)
{
    QByteArray cmd;

    if (m_currentKind == PrinterProfile::KindLabel) {
        // 标签打印机：按标签默认尺寸排版纯文本
        cmd += PrintCommand::tsplSize(40, 30, 2);
        cmd += PrintCommand::tsplSpeed(4);
        cmd += PrintCommand::tsplDensity(8);
        cmd += PrintCommand::tsplDirection(0);

        int y = 10;
        if (!title.isEmpty()) {
            cmd += PrintCommand::tsplText(10, y, title);
            y += 35;
        }
        if (!body.isEmpty()) {
            cmd += PrintCommand::tsplText(10, y, body);
        }
        cmd += PrintCommand::tsplPrint(1);
        return cmd;
    }

    // 小票打印机：标题居中放大，正文左对齐，打印后走纸切纸
    cmd += PrintCommand::escPosInit();
    if (!title.isEmpty()) {
        cmd += PrintCommand::escPosAlign(1);
        cmd += PrintCommand::escPosBold(true);
        cmd += PrintCommand::escPosFontSize(0x11);   // 宽高各放大一倍
        cmd += PrintCommand::escPosText(title);
        cmd += PrintCommand::escPosNewLine(2);
        cmd += PrintCommand::escPosFontSize(0x00);
        cmd += PrintCommand::escPosBold(false);
    }
    if (!body.isEmpty()) {
        cmd += PrintCommand::escPosAlign(0);
        cmd += PrintCommand::escPosText(body);
        cmd += PrintCommand::escPosNewLine(2);
    }
    cmd += PrintCommand::escPosFeedLines(3);
    cmd += PrintCommand::escPosCut();
    return cmd;
}

// ==================== 纸宽相关 ====================

int MainWindow::paperWidthDots() const
{
    // 索引 0 = 58mm，索引 1 = 80mm
    return ui->cmbPaperWidth->currentIndex() == 1 ? 576 : 384;
}

int MainWindow::paperColumns() const
{
    // Font A (12x24) 下 58mm 每行 32 字符，80mm 每行 48 字符
    return ui->cmbPaperWidth->currentIndex() == 1 ? 48 : 32;
}

QString MainWindow::separatorLine() const
{
    return QString(paperColumns(), QLatin1Char('-'));
}

QString MainWindow::previewHex(const QByteArray &data)
{
    // 位图指令动辄上万字节，只展示前 48 字节，其余用总长度替代
    const int maxBytes = 48;
    QString text = toHex(data.left(maxBytes));
    if (data.size() > maxBytes) {
        text += QStringLiteral(" ... (共 %1 字节)").arg(data.size());
    }
    return text;
}

// ==================== 工具方法 ====================

void MainWindow::appendLog(const QString &direction, const QByteArray &data)
{
    QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
    QString line = QStringLiteral("[%1] %2 %3\n")
                       .arg(timestamp, direction, toHex(data));
    ui->editLog->append(line);

    // 自动滚动到底部
    QScrollBar *bar = ui->editLog->verticalScrollBar();
    bar->setValue(bar->maximum());
}

QString MainWindow::toHex(const QByteArray &data)
{
    if (data.isEmpty()) return QStringLiteral("(empty)");

    // 如果是纯可打印 ASCII，同时显示文本和 Hex
    bool isPrintable = true;
    for (char c : data) {
        if (static_cast<unsigned char>(c) < 0x20 || static_cast<unsigned char>(c) > 0x7E) {
            if (c != '\n' && c != '\r' && c != '\t') {
                isPrintable = false;
                break;
            }
        }
    }

    QString hexStr = data.toHex(' ').toUpper();
    if (isPrintable && data.size() < 100) {
        return QStringLiteral("%1  |  %2").arg(hexStr, QString::fromUtf8(data));
    }
    return hexStr;
}
