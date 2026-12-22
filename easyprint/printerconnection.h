#ifndef PRINTERCONNECTION_H
#define PRINTERCONNECTION_H

#include <QObject>
#include <QByteArray>
#include <QStringList>

class QIODevice;
class QTcpSocket;
class QFile;

#ifdef HAVE_SERIALPORT
class QSerialPort;
class QSerialPortInfo;
#endif

/**
 * @brief 打印机连接管理类，支持 USB(/dev/usb/lp*)、网络(TCP)、串口三种连接方式
 */
class PrinterConnection : public QObject
{
    Q_OBJECT
public:
    enum ConnectionType {
        NoConnection,
        UsbConnection,
        NetworkConnection,
        SerialConnection
    };
    Q_ENUM(ConnectionType)

    explicit PrinterConnection(QObject *parent = nullptr);
    ~PrinterConnection();

    // USB 相关
    static QStringList availableUsbDevices();   // 扫描 /dev/usb/lp*

    // 串口相关
#ifdef HAVE_SERIALPORT
    static QStringList availableSerialPorts(); // 扫描可用串口名
#endif

    // 连接/断开
    bool connectUsb(const QString &deviceNode);          // 如 /dev/usb/lp0
    bool connectNetwork(const QString &host, quint16 port = 9100);
#ifdef HAVE_SERIALPORT
    bool connectSerial(const QString &portName, qint32 baudRate = 9600);
#endif
    void disconnect();

    // 数据收发
    qint64 send(const QByteArray &data);
    bool isConnected() const;
    ConnectionType connectionType() const;
    QString connectionInfo() const;   // 返回当前连接的描述信息

signals:
    void dataSent(qint64 bytes);       // 数据已发送
    void dataReceived(const QByteArray &data); // 收到打印机返回数据
    void connectionChanged(bool connected);   // 连接状态变化
    void errorOccurred(const QString &msg);  // 错误信息

private slots:
    void onReadyRead();   // 读取打印机返回数据

private:
    ConnectionType m_type = NoConnection;
    QIODevice *m_device = nullptr;     // 统一设备指针
    QTcpSocket *m_tcpSocket = nullptr;
#ifdef HAVE_SERIALPORT
    QSerialPort *m_serialPort = nullptr;
#endif
    QFile *m_usbFile = nullptr;
    QString m_info;
};

#endif // PRINTERCONNECTION_H
