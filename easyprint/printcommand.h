#ifndef PRINTCOMMAND_H
#define PRINTCOMMAND_H

#include <QByteArray>
#include <QString>

/**
 * @brief 打印指令封装类，提供 ESC/POS 和 TSPL 指令的构造方法
 *
 * 所有方法返回 QByteArray，由调用者通过 PrinterConnection::send() 发送。
 */
class PrintCommand
{
public:
    // ==================== ESC/POS 指令（小票/热敏打印机） ====================

    // 初始化打印机
    static QByteArray escPosInit();

    // 打印文本（自动追加换行）
    static QByteArray escPosText(const QString &text);

    // 设置对齐方式: 0=左, 1=居中, 2=右
    static QByteArray escPosAlign(int align);

    // 设置字号: 0-7
    static QByteArray escPosFontSize(int size);

    // 加粗开关
    static QByteArray escPosBold(bool on);

    // 下划线开关
    static QByteArray escPosUnderline(bool on);

    // 换行（打印并走纸一行）
    static QByteArray escPosNewLine(int n = 1);

    // 走纸 n 行
    static QByteArray escPosFeedLines(int n);

    // 切纸（全切）
    static QByteArray escPosCut();

    // 打印 CODE128 条码
    static QByteArray escPosBarcode(const QString &data, int width = 2, int height = 80);

    // 打印二维码（原生 GS ( k 指令，部分打印机不支持）
    static QByteArray escPosQrCode(const QString &data);

    // 打印二维码（位图方式：本地生成二维码矩阵，转为光栅位图后通过 GS v 0 发送）
    // 兼容性最好，适用于不支持原生 QR 指令的热敏打印机
    // printerWidthDots: 打印机点行宽度，58mm 机型通常 384，80mm 机型通常 576
    static QByteArray escPosQrBitmap(const QString &data, int printerWidthDots = 384);

    // ==================== TSPL 指令（标签打印机） ====================

    // 标签尺寸（mm） + 间隙
    static QByteArray tsplSize(int widthMm, int heightMm, int gapMm = 2);

    // 打印速度/浓度/方向
    static QByteArray tsplSpeed(int speed);        // 1-5
    static QByteArray tsplDensity(int density);    // 0-15
    static QByteArray tsplDirection(int dir);       // 0 或 1

    // 标签文本 x,y,"内容",字号
    static QByteArray tsplText(int x, int y, const QString &text, int fontSize = 1);

    // 标签条码 x,y,类型(如 "128"),高度,内容,可读性,字号
    static QByteArray tsplBarcode(int x, int y, const QString &type, int height, const QString &data);

    // 标签二维码 x,y,单元大小,内容
    static QByteArray tsplQrCode(int x, int y, int cellSize, const QString &data);

    // 打印标签数量
    static QByteArray tsplPrint(int count = 1);

    // ==================== 通用 ====================

    // 将十六进制字符串转换为 QByteArray（如 "1B 40" -> ESC @）
    static QByteArray fromHex(const QString &hexStr);
};

#endif // PRINTCOMMAND_H
