#include "networkscanner.h"

#include <QTcpSocket>
#include <QTimer>
#include <QPointer>

NetworkScanner::NetworkScanner(QObject *parent)
    : QObject(parent)
{
}

void NetworkScanner::start(const QString &baseIp, int port)
{
    stop();
    m_port = port;

    m_targets.clear();
    for (int i = 1; i <= 254; ++i) {
        m_targets << QStringLiteral("%1.%2").arg(baseIp).arg(i);
    }
    m_total = m_targets.size();
    m_done = 0;
    m_found = 0;
    m_active = 0;
    m_running = true;

    probeNext();
}

void NetworkScanner::stop()
{
    m_running = false;
    m_targets.clear();
    // 已建立的探测 socket 会在超时后自行清理
}

void NetworkScanner::probeNext()
{
    while (m_active < m_maxConcurrent && !m_targets.isEmpty() && m_running) {
        QString ip = m_targets.takeFirst();
        ++m_active;

        QTcpSocket *sock = new QTcpSocket(this);
        // done 标志防止重复计数（connected 和超时同时触发）
        auto done = QSharedPointer<bool>::create(false);

        auto finish = [this, sock, done, ip]() {
            if (*done) return;
            *done = true;
            --m_active;
            ++m_done;
            emit progress(m_done, m_total);
            sock->abort();
            sock->deleteLater();
            probeNext();
            if (m_done >= m_total) {
                m_running = false;
                emit finished(m_total, m_found);
            }
        };

        // 连接成功 → 发现打印机
        connect(sock, &QTcpSocket::connected, this, [this, finish, ip]() {
            ++m_found;
            emit printerFound(ip, m_port);
            finish();
        });

        // 超时判定
        QTimer::singleShot(800, sock, [sock, finish]() {
            finish();
        });

        sock->connectToHost(ip, m_port);
    }
}
