#include <QHostAddress>
#include <QTcpServer>
#include <QTest>

#include "core/utils/tcpLatencyProbe.h"

class TestTcpLatencyProbe : public QObject
{
    Q_OBJECT

private slots:
    void connectedPortReportsNonNegativeLatency()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const int pingMs = measureTcpLatencyMs(QStringLiteral("127.0.0.1"), server.serverPort(), 1500);
        QVERIFY(pingMs >= 0);
    }

    void closedPortReportsLatencyOrUnknownWithoutHanging()
    {
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost, 0));
        const int closedPort = server.serverPort();
        server.close();
        const int pingMs = measureTcpLatencyMs(QStringLiteral("127.0.0.1"), closedPort, 400);
        QVERIFY(pingMs >= -1);
    }

    void invalidTargetReturnsUnknown()
    {
        QCOMPARE(measureTcpLatencyMs(QString(), 443, 200), -1);
        QCOMPARE(measureTcpLatencyMs(QStringLiteral("127.0.0.1"), 0, 200), -1);
    }
};

QTEST_MAIN(TestTcpLatencyProbe)
#include "testTcpLatencyProbe.moc"
