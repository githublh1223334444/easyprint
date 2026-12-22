#include "printerprofile.h"

QString PrinterProfile::connTypeText() const
{
    switch (connType) {
    case ConnUsb:     return QStringLiteral("USB");
    case ConnNetwork: return QStringLiteral("网络");
    case ConnSerial:  return QStringLiteral("串口");
    }
    return QStringLiteral("未知");
}

QString PrinterProfile::kindText() const
{
    switch (kind) {
    case KindReceipt: return QStringLiteral("小票/热敏");
    case KindLabel:   return QStringLiteral("标签");
    }
    return QStringLiteral("未知");
}

QString PrinterProfile::addressText() const
{
    switch (connType) {
    case ConnUsb:     return device;
    case ConnNetwork: return QStringLiteral("%1:%2").arg(device).arg(port);
    case ConnSerial:  return QStringLiteral("%1@%2").arg(device).arg(baud);
    }
    return device;
}

QJsonObject PrinterProfile::toJson() const
{
    QJsonObject obj;
    obj[QStringLiteral("name")] = name;
    obj[QStringLiteral("connType")] = static_cast<int>(connType);
    obj[QStringLiteral("kind")] = static_cast<int>(kind);
    obj[QStringLiteral("device")] = device;
    obj[QStringLiteral("port")] = port;
    obj[QStringLiteral("baud")] = baud;
    obj[QStringLiteral("isDefault")] = isDefault;
    return obj;
}

PrinterProfile PrinterProfile::fromJson(const QJsonObject &obj)
{
    PrinterProfile p;
    p.name = obj[QStringLiteral("name")].toString();
    p.connType = static_cast<ConnType>(obj[QStringLiteral("connType")].toInt(ConnNetwork));
    p.kind = static_cast<PrinterKind>(obj[QStringLiteral("kind")].toInt(KindReceipt));
    p.device = obj[QStringLiteral("device")].toString();
    p.port = obj[QStringLiteral("port")].toInt(9100);
    p.baud = obj[QStringLiteral("baud")].toInt(9600);
    p.isDefault = obj[QStringLiteral("isDefault")].toBool(false);
    return p;
}
