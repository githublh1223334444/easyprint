#ifndef NETWORKSCANNER_H
#define NETWORKSCANNER_H

#include <QObject>
#include <QStringList>

class QTcpSocket;
class QTimer;

/**
 * @brief 局域网打印机扫描器，并发探测指定网段的主机端口（默认 9100 RAW 打印端口）
 */
class NetworkScanner : public QObject
{
    Q_OBJECT
public:
    explicit NetworkScanner(QObject *parent = nullptr);

    // 开始扫描，baseIp 形如 "192.168.1"，将探测 x.x.x.1 ~ x.x.x.254
    void start(const QString &baseIp, int port = 9100);
    void stop();
    bool isRunning() const { return m_running; }

signals:
    // 发现打印机
    void printerFound(const QString &ip, int port);
    // 扫描进度
    void progress(int done, int total);
    // 扫描完成
    void finished(int scanned, int found);

private:
    void probeNext();

    QStringList m_targets;
    int m_port = 9100;
    int m_active = 0;
    int m_maxConcurrent = 32;
    int m_total = 0;
    int m_done = 0;
    int m_found = 0;
    bool m_running = false;
};

#endif // NETWORKSCANNER_H
