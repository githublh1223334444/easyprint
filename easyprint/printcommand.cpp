#include "printcommand.h"

#include <QTextCodec>
#include "third_party/qrcodegen.hpp"

// ==================== ESC/POS 指令 ====================

QByteArray PrintCommand::escPosInit()
{
    // ESC @ 初始化 + ESC t 3 切换代码页到 GBK(936)，支持中文
    QByteArray cmd = QByteArray::fromHex("1B40");   // ESC @
    cmd += QByteArray::fromHex("1B7403");            // ESC t 3 → 代码页 936 (GBK)
    return cmd;
}

QByteArray PrintCommand::escPosText(const QString &text)
{
    // 先尝试 GBK（支持中文），不支持时退回 UTF-8
    static QTextCodec *gbkCodec = QTextCodec::codecForName("GBK");
    if (gbkCodec) {
        return gbkCodec->fromUnicode(text);
    }
    return text.toUtf8();
}

QByteArray PrintCommand::escPosAlign(int align)
{
    // ESC a n
    return QByteArray::fromHex("1B61") + static_cast<char>(align);
}

QByteArray PrintCommand::escPosFontSize(int size)
{
    // GS ! n
    return QByteArray::fromHex("1D21") + static_cast<char>(size);
}

QByteArray PrintCommand::escPosBold(bool on)
{
    // ESC E n
    return QByteArray::fromHex("1B45") + static_cast<char>(on ? 1 : 0);
}

QByteArray PrintCommand::escPosUnderline(bool on)
{
    // ESC - n
    return QByteArray::fromHex("1B2D") + static_cast<char>(on ? 1 : 0);
}

QByteArray PrintCommand::escPosNewLine(int n)
{
    QByteArray data;
    for (int i = 0; i < n; ++i) {
        data += "\n";
    }
    return data;
}

QByteArray PrintCommand::escPosFeedLines(int n)
{
    // ESC d n  走纸 n 行
    return QByteArray::fromHex("1B64") + static_cast<char>(n);
}

QByteArray PrintCommand::escPosCut()
{
    // GS V 1  全切
    return QByteArray::fromHex("1D563001");
}

QByteArray PrintCommand::escPosBarcode(const QString &data, int width, int height)
{
    // GS w n   宽度
    // GS h n   高度
    // GS k 73 m d1...dk NUL   CODE128
    QByteArray cmd;
    cmd += QByteArray::fromHex("1D77") + static_cast<char>(width);   // GS w n
    cmd += QByteArray::fromHex("1D68") + static_cast<char>(height);  // GS h n
    cmd += QByteArray::fromHex("1D6B49");  // GS k 73 (CODE128)
    cmd += static_cast<char>(data.length());
    cmd += data.toUtf8();
    return cmd;
}

QByteArray PrintCommand::escPosQrCode(const QString &data)
{
    // GS ( k ... 二维码指令（ESC/POS 标准）
    // 步骤 1：存储二维码数据
    // 步骤 2：打印二维码
    QByteArray utf8Data = data.toUtf8();

    QByteArray cmd;

    // ---- 步骤 1：存储数据 ----
    // GS ( k pL pH cn fn m d1...dk
    // cn=49 (function type), fn=80 (store data), m=0 (QR model 1), d1..dk 为数据
    int storeLen = utf8Data.length() + 3;   // cn + fn + m + 数据长度
    cmd += QByteArray::fromHex("1D286B");           // GS ( k
    cmd += static_cast<char>(storeLen & 0xFF);       // pL
    cmd += static_cast<char>((storeLen >> 8) & 0xFF);// pH
    cmd += static_cast<char>(49);                    // cn = 49
    cmd += static_cast<char>(80);                    // fn = 80
    cmd += static_cast<char>(0);                     // m = 0 (model 1)
    cmd += utf8Data;

    // ---- 步骤 2：打印二维码 ----
    // GS ( k pL pH cn fn m
    // cn=49, fn=81 (print), m=0 (自动最佳模块数)
    cmd += QByteArray::fromHex("1D286B");           // GS ( k
    cmd += static_cast<char>(3);                    // pL = cn + fn + m = 3
    cmd += static_cast<char>(0);                    // pH
    cmd += static_cast<char>(49);                    // cn = 49
    cmd += static_cast<char>(81);                    // fn = 81 (0x51) ← 关键！之前写的 0x30 是 ASCII '0'，规范要数值 0
    cmd += static_cast<char>(0);                     // m = 0 (0x00) ← 这里才是数值 0

    return cmd;
}

// ==================== 二维码位图打印 ====================

QByteArray PrintCommand::escPosQrBitmap(const QString &data, int printerWidthDots)
{
    QByteArray utf8 = data.toUtf8();
    if (utf8.isEmpty()) {
        return QByteArray();
    }

    // 本地生成二维码矩阵（纠错等级 M，约 15% 容错）
    qrcodegen::QrCode qr = qrcodegen::QrCode::encodeText(
        utf8.constData(), qrcodegen::QrCode::Ecc::MEDIUM);

    const int moduleCount = qr.getSize();   // 二维码模块数（不含静区）
    const int quietZone = 4;                 // QR 规范要求的四周静区（模块数）
    const int totalModules = moduleCount + quietZone * 2;

    // 计算每个模块的放大像素数：取不超过打印机行宽的最大整数倍
    int scale = printerWidthDots / totalModules;
    if (scale < 1) {
        scale = 1;
    }
    int qrPixels = totalModules * scale;      // 二维码实际占用像素（含静区）

    // 位图宽度取 8 的整数倍，二维码水平居中
    const int bytesPerRow = (printerWidthDots + 7) / 8;
    const int bitmapWidth = bytesPerRow * 8;
    const int offsetX = (bitmapWidth - qrPixels) / 2;

    // 逐行生成位图数据（每字节 8 个像素，bit7 对应最左侧像素）
    QByteArray pixels;
    pixels.reserve(bytesPerRow * qrPixels);

    for (int py = 0; py < qrPixels; ++py) {
        const int moduleY = py / scale - quietZone;
        QByteArray row(bytesPerRow, '\0');    // 0 表示不打印（白）

        for (int px = 0; px < qrPixels; ++px) {
            const int moduleX = px / scale - quietZone;
            bool dark = false;
            if (moduleX >= 0 && moduleX < moduleCount &&
                moduleY >= 0 && moduleY < moduleCount) {
                dark = qr.getModule(moduleX, moduleY);
            }
            if (dark) {
                const int bitIndex = offsetX + px;
                row[bitIndex / 8] = static_cast<char>(
                    row[bitIndex / 8] | (0x80 >> (bitIndex % 8)));
            }
        }
        pixels += row;
    }

    // 拼装 ESC/POS 光栅位图指令：GS v 0 m xL xH yL yH d1...dk
    QByteArray cmd;
    cmd += QByteArray::fromHex("1D7630");                       // GS v 0
    cmd += static_cast<char>(0);                                 // m = 0 正常模式
    cmd += static_cast<char>(bytesPerRow & 0xFF);                // xL
    cmd += static_cast<char>((bytesPerRow >> 8) & 0xFF);         // xH
    cmd += static_cast<char>(qrPixels & 0xFF);                   // yL
    cmd += static_cast<char>((qrPixels >> 8) & 0xFF);            // yH
    cmd += pixels;
    return cmd;
}

// ==================== TSPL 指令 ====================
QByteArray PrintCommand::tsplSize(int widthMm, int heightMm, int gapMm)
{
    // SIZE width,height,GAP gap
    QString cmd = QStringLiteral("SIZE %1 mm,%2 mm,GAP %3 mm\r\n")
                      .arg(widthMm).arg(heightMm).arg(gapMm);
    return cmd.toUtf8();
}

QByteArray PrintCommand::tsplSpeed(int speed)
{
    return QStringLiteral("SPEED %1\r\n").arg(speed).toUtf8();
}

QByteArray PrintCommand::tsplDensity(int density)
{
    return QStringLiteral("DENSITY %1\r\n").arg(density).toUtf8();
}

QByteArray PrintCommand::tsplDirection(int dir)
{
    return QStringLiteral("DIRECTION %1\r\n").arg(dir).toUtf8();
}

QByteArray PrintCommand::tsplText(int x, int y, const QString &text, int fontSize)
{
    // TEXT x,y,"font",fontSize,"content"
    QString cmd = QStringLiteral("TEXT %1,%2,\"TSS24.BF2\",%3,\"%4\"\r\n")
                      .arg(x).arg(y).arg(fontSize).arg(text);
    return cmd.toUtf8();
}

QByteArray PrintCommand::tsplBarcode(int x, int y, const QString &type, int height, const QString &data)
{
    // BARCODE x,y,type,height,readable,fontsize,"content"
    QString cmd = QStringLiteral("BARCODE %1,%2,\"%3\",%4,1,3,\"%5\"\r\n")
                      .arg(x).arg(y).arg(type).arg(height).arg(data);
    return cmd.toUtf8();
}

QByteArray PrintCommand::tsplQrCode(int x, int y, int cellSize, const QString &data)
{
    // QRCODE x,y,E,cellSize,level,mask,"content"
    QString cmd = QStringLiteral("QRCODE %1,%2,E,%3,3,1,\"%4\"\r\n")
                      .arg(x).arg(y).arg(cellSize).arg(data);
    return cmd.toUtf8();
}

QByteArray PrintCommand::tsplPrint(int count)
{
    return QStringLiteral("PRINT %1,1\r\n").arg(count).toUtf8();
}

// ==================== 通用 ====================

QByteArray PrintCommand::fromHex(const QString &hexStr)
{
    QString cleaned = hexStr;
    cleaned.remove(' ');
    cleaned.remove('\t');
    cleaned.remove('\n');
    cleaned.remove('\r');
    return QByteArray::fromHex(cleaned.toUtf8());
}
