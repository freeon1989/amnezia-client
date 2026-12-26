#include "tcpLatencyProbe.h"

#include <QElapsedTimer>
#include <QTcpSocket>

int measureTcpLatencyMs(const QString &host, const int port, const int timeoutMs)
{
    if (host.isEmpty() || port <= 0 || port > 65535 || timeoutMs <= 0) {
        return -1;
    }

    QTcpSocket socket;
    QElapsedTimer timer;
    timer.start();
    socket.connectToHost(host, static_cast<quint16>(port));
    if (socket.waitForConnected(timeoutMs)) {
        const int elapsed = static_cast<int>(timer.elapsed());
        socket.disconnectFromHost();
        return elapsed;
    }
    if (socket.error() == QAbstractSocket::ConnectionRefusedError) {
        return static_cast<int>(timer.elapsed());
    }
    return -1;
}
