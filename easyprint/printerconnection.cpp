#include "printerconnection.h"

#include <QTcpSocket>
#include <QFile>
#include <QDir>
#include <QTimer>
#include <QDebug>

#ifdef HAVE_SERIALPORT
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

PrinterConnection::PrinterConnection(QObject *parent)
    : QObject(parent)
{
}

PrinterConnection::~PrinterConnection()
{
    disconnect();
}

// 扫描 /dev/usb/lp* 设备节点
QStringList PrinterConnection::availableUsbDevices()
{
    QStringList devices;
    QDir dir(QStringLiteral("/dev/usb"));
    if (dir.exists()) {
        const auto entries = dir.entryList(QStringList() << QStringLiteral("lp*"), QDir::System);
        for (const QString &entry : entries) {
            devices << QStringLiteral("/dev/usb/") + entry;
        }
    }
    return devices;
}

// 扫描系统可用串口
#ifdef HAVE_SERIALPORT
QStringList PrinterConnection::availableSerialPorts()
{
    QStringList ports;
    const auto infos = QSerialPortInfo::availablePorts();
    for (const QSerialPortInfo &info : infos) {
        ports << info.portName();
    }
    return ports;
}
#endif

bool PrinterConnection::connectUsb(const QString &deviceNode)
{
    disconnect();

    m_usbFile = new QFile(deviceNode, this);
    // Unbuffered：绕过 Qt 内部写缓冲，确保指令立即下发到打印机
    if (!m_usbFile->open(QIODevice::ReadWrite | QIODevice::Unbuffered)) {
        // 某些打印机设备可能只支持写入
        if (!m_usbFile->open(QIODevice::WriteOnly | QIODevice::Unbuffered)) {
            emit errorOccurred(QStringLiteral("无法打开 USB 设备 %1: %2")
                                   .arg(deviceNode, m_usbFile->errorString()));
            delete m_usbFile;
            m_usbFile = nullptr;
            return false;
        }
    }
    m_type = UsbConnection;
    m_device = m_usbFile;
    m_info = QStringLiteral("USB: %1").arg(deviceNode);
    emit connectionChanged(true);
    return true;
}

bool PrinterConnection::connectNetwork(const QString &host, quint16 port)
{
    disconnect();

    m_tcpSocket = new QTcpSocket(this);
    m_tcpSocket->connectToHost(host, port);
    if (!m_tcpSocket->waitForConnected(3000)) {
        emit errorOccurred(QStringLiteral("网络连接失败 %1:%2 - %3")
                              .arg(host).arg(port).arg(m_tcpSocket->errorString()));
        delete m_tcpSocket;
        m_tcpSocket = nullptr;
        return false;
    }
    m_type = NetworkConnection;
    m_device = m_tcpSocket;
    m_info = QStringLiteral("Network: %1:%2").arg(host).arg(port);
    connect(m_tcpSocket, &QTcpSocket::readyRead, this, &PrinterConnection::onReadyRead);
    emit connectionChanged(true);
    return true;
}

#ifdef HAVE_SERIALPORT
bool PrinterConnection::connectSerial(const QString &portName, qint32 baudRate)
{
    disconnect();

    m_serialPort = new QSerialPort(portName, this);
    m_serialPort->setBaudRate(baudRate);
    m_serialPort->setDataBits(QSerialPort::Data8);
    m_serialPort->setParity(QSerialPort::NoParity);
    m_serialPort->setStopBits(QSerialPort::OneStop);
    m_serialPort->setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serialPort->open(QIODevice::ReadWrite)) {
        emit errorOccurred(QStringLiteral("串口打开失败 %1: %2")
                               .arg(portName, m_serialPort->errorString()));
        delete m_serialPort;
        m_serialPort = nullptr;
        return false;
    }
    m_type = SerialConnection;
    m_device = m_serialPort;
    m_info = QStringLiteral("Serial: %1 @ %2").arg(portName).arg(baudRate);
    connect(m_serialPort, &QSerialPort::readyRead, this, &PrinterConnection::onReadyRead);
    emit connectionChanged(true);
    return true;
}
#endif

void PrinterConnection::disconnect()
{
    if (m_tcpSocket) {
        m_tcpSocket->disconnectFromHost();
        m_tcpSocket->deleteLater();
        m_tcpSocket = nullptr;
    }
#ifdef HAVE_SERIALPORT
    if (m_serialPort) {
        m_serialPort->close();
        m_serialPort->deleteLater();
        m_serialPort = nullptr;
    }
#endif
    if (m_usbFile) {
        m_usbFile->close();
        m_usbFile->deleteLater();
        m_usbFile = nullptr;
    }
    if (m_type != NoConnection) {
        m_type = NoConnection;
        m_device = nullptr;
        m_info.clear();
        emit connectionChanged(false);
    }
}

qint64 PrinterConnection::send(const QByteArray &data)
{
    if (!m_device) {
        emit errorOccurred(QStringLiteral("未连接打印机，无法发送数据"));
        return -1;
    }
    qint64 written = m_device->write(data);
    if (written < 0) {
        emit errorOccurred(QStringLiteral("发送数据失败"));
    } else {
        // 确保数据立即下发到打印机，不滞留在任何缓冲层
        if (m_tcpSocket) {
            m_tcpSocket->flush();
            m_tcpSocket->waitForBytesWritten(1000);
        }
#ifdef HAVE_SERIALPORT
        if (m_serialPort) {
            m_serialPort->flush();
            m_serialPort->waitForBytesWritten(1000);
        }
#endif
        if (m_usbFile) {
            // QFile::flush() 内部调用 fsync，把数据真正推给内核 usblp 驱动
            m_usbFile->flush();
        }
        emit dataSent(written);
    }
    return written;
}

bool PrinterConnection::isConnected() const
{
    switch (m_type) {
    case NetworkConnection:
        return m_tcpSocket && m_tcpSocket->state() == QAbstractSocket::ConnectedState;
#ifdef HAVE_SERIALPORT
    case SerialConnection:
        return m_serialPort && m_serialPort->isOpen();
#endif
    case UsbConnection:
        return m_usbFile && m_usbFile->isOpen();
    default:
        return false;
    }
}

PrinterConnection::ConnectionType PrinterConnection::connectionType() const
{
    return m_type;
}

QString PrinterConnection::connectionInfo() const
{
    return m_info;
}

void PrinterConnection::onReadyRead()
{
    QByteArray data;
    if (m_tcpSocket) {
        data = m_tcpSocket->readAll();
    }
#ifdef HAVE_SERIALPORT
    else if (m_serialPort) {
        data = m_serialPort->readAll();
    }
#endif
    if (!data.isEmpty()) {
        emit dataReceived(data);
    }
}
