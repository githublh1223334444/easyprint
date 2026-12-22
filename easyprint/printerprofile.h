#ifndef PRINTERPROFILE_H
#define PRINTERPROFILE_H

#include <QString>
#include <QJsonObject>

/**
 * @brief 打印机配置数据模型
 */
class PrinterProfile
{
public:
    enum ConnType {
        ConnUsb = 0,      // USB (/dev/usb/lp*)
        ConnNetwork = 1,  // 网络 TCP
        ConnSerial = 2    // 串口
    };

    enum PrinterKind {
        KindReceipt = 0,  // 小票/热敏 (ESC/POS)
        KindLabel = 1     // 标签 (TSPL)
    };

    QString name;              // 打印机名称
    ConnType connType = ConnNetwork;
    PrinterKind kind = KindReceipt;
    QString device;            // USB 设备路径 / 主机名或IP / 串口名
    int port = 9100;           // 网络端口
    int baud = 9600;           // 串口波特率
    bool isDefault = false;    // 是否默认打印机

    // 连接方式显示文本
    QString connTypeText() const;
    // 打印机类型显示文本
    QString kindText() const;
    // 连接地址描述
    QString addressText() const;

    QJsonObject toJson() const;
    static PrinterProfile fromJson(const QJsonObject &obj);
};

#endif // PRINTERPROFILE_H
