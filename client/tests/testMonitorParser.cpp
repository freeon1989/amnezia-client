#include "monitor_integration/monitorResponseParser.h"

#include <QtTest>

using namespace amnezia::monitor;

namespace
{

    MonitorParseInput healthyInput()
    {
        MonitorParseInput input;
        input.transportOk = true;
        input.health = QByteArrayLiteral("{\"ok\":true,\"app\":\"amnezia-monitor\"}");
        return input;
    }

}

class TestMonitorParser : public QObject
{
    Q_OBJECT

private slots:
    void formatsTraffic()
    {
        QCOMPARE(formatTrafficBytes(0), QStringLiteral("0 B"));
        QCOMPARE(formatTrafficBytes(-4), QStringLiteral("0 B"));
        QCOMPARE(formatTrafficBytes(512), QStringLiteral("512 B"));
        QCOMPARE(formatTrafficBytes(1536), QStringLiteral("1.5 KB"));
        QCOMPARE(formatTrafficBytes(1024 * 1024), QStringLiteral("1 MB"));
        QCOMPARE(formatTrafficBytes(qint64(12.4 * 1024 * 1024)), QStringLiteral("12.4 MB"));
        QCOMPARE(formatTrafficBytes(qint64(2) * 1024 * 1024 * 1024), QStringLiteral("2 GB"));
    }

    void formatsHandshakeAge()
    {
        QCOMPARE(formatHandshakeAge(12, true, QStringLiteral("ru_RU")), QStringLiteral("12 сек назад"));
        QCOMPARE(formatHandshakeAge(120, true, QStringLiteral("ru")), QStringLiteral("2 мин назад"));
        QCOMPARE(formatHandshakeAge(-1, false, QStringLiteral("ru_RU")), QStringLiteral("офлайн"));
        QCOMPARE(formatHandshakeAge(400, false, QStringLiteral("ru")), QStringLiteral("офлайн"));
        QCOMPARE(formatHandshakeAge(12, true, QStringLiteral("en_US")), QStringLiteral("12 sec ago"));
        QCOMPARE(formatHandshakeAge(120, true, QStringLiteral("en")), QStringLiteral("2 min ago"));
        QCOMPARE(formatHandshakeAge(-1, false, QStringLiteral("en_US")), QStringLiteral("offline"));
        QCOMPARE(formatHandshakeAge(90, false, QStringLiteral("ru")), QStringLiteral("1 мин назад"));
        QCOMPARE(formatHandshakeAge(-1, true, QStringLiteral("en")), QStringLiteral("just now"));
    }

    void healthAndOfflineFallback()
    {
        const MonitorHealth ok = parseHealth(QByteArrayLiteral("{\"ok\":true}"));
        QVERIFY(ok.recognized);
        QVERIFY(ok.ok);

        const MonitorHealth status = parseHealth(QByteArrayLiteral("{\"status\":\"ok\"}"));
        QVERIFY(status.ok);

        const MonitorHealth app = parseHealth(QByteArrayLiteral("{\"app\":\"amnezia-monitor\"}"));
        QVERIFY(app.ok);

        const MonitorHealth down = parseHealth(QByteArrayLiteral("{\"ok\":false}"));
        QVERIFY(down.recognized);
        QVERIFY(!down.ok);

        const MonitorHealth garbage = parseHealth(QByteArrayLiteral("not-json"));
        QVERIFY(!garbage.recognized);
        QVERIFY(!garbage.ok);

        MonitorParseInput offline = healthyInput();
        offline.transportOk = false;
        offline.servers =
                QByteArrayLiteral("[{\"name\":\"alpha\",\"status\":\"up\",\"tcp_ms\":10,\"cpu\":1,\"mem\":1}]");
        const MonitorBundle dropped = parseMonitorBundle(offline);
        QVERIFY(!dropped.reachable);
        QVERIFY(dropped.servers.isEmpty());
        QVERIFY(dropped.devices.isEmpty());

        MonitorParseInput unhealthy = healthyInput();
        unhealthy.health = QByteArrayLiteral("{\"ok\":false}");
        unhealthy.servers = offline.servers;
        QVERIFY(!parseMonitorBundle(unhealthy).reachable);

        MonitorParseInput empty;
        empty.transportOk = true;
        QVERIFY(!parseMonitorBundle(empty).reachable);
    }

    void parsesServerMetricsAndPartialData()
    {
        MonitorParseInput input = healthyInput();
        input.servers = QByteArrayLiteral(
                "["
                "{\"name\":\"alpha\",\"host\":\"203.0.113.5\",\"status\":\"up\",\"tcp_ms\":42,\"cpu\":12.4,\"mem\":63,"
                "\"peers_online\":2,\"peers_total\":5,\"block\":{\"verdict\":\"ok\"}},"
                "{\"name\":\"beta\",\"status\":\"down\",\"ping\":9,\"cpu_pct\":80,\"ram\":10},"
                "{\"name\":\"gamma\",\"status\":\"nodata\"},"
                "{\"server\":\"delta\",\"status\":\"ok\",\"ping_ms\":15,\"cpu_percent\":7,\"memory\":8,\"block_alert\":"
                "true},"
                "{\"name\":\"epsilon\"}"
                "]");

        const MonitorBundle bundle = parseMonitorBundle(input);
        QVERIFY(bundle.reachable);
        QCOMPARE(bundle.servers.size(), 5);

        QCOMPARE(bundle.servers.at(0).name, QStringLiteral("alpha"));
        QCOMPARE(bundle.servers.at(0).host, QStringLiteral("203.0.113.5"));
        QVERIFY(bundle.servers.at(0).online);
        QCOMPARE(bundle.servers.at(0).pingMs, 42);
        QCOMPARE(bundle.servers.at(0).cpu, 12.4);
        QCOMPARE(bundle.servers.at(0).ram, 63.0);
        QCOMPARE(bundle.servers.at(0).peersOnline, 2);
        QCOMPARE(bundle.servers.at(0).peersTotal, 5);
        QVERIFY(!bundle.servers.at(0).blockAlert);

        QVERIFY(!bundle.servers.at(1).online);
        QCOMPARE(bundle.servers.at(1).pingMs, 9);
        QCOMPARE(bundle.servers.at(1).cpu, 80.0);
        QCOMPARE(bundle.servers.at(1).ram, 10.0);

        QVERIFY(!bundle.servers.at(2).online);
        QCOMPARE(bundle.servers.at(2).pingMs, -1);
        QCOMPARE(bundle.servers.at(2).cpu, -1.0);

        QVERIFY(bundle.servers.at(3).online);
        QCOMPARE(bundle.servers.at(3).name, QStringLiteral("delta"));
        QCOMPARE(bundle.servers.at(3).pingMs, 15);
        QVERIFY(bundle.servers.at(3).blockAlert);

        QVERIFY(!bundle.servers.at(4).online);
        QCOMPARE(bundle.servers.at(4).pingMs, -1);
        QVERIFY(!bundle.servers.at(4).blockAlert);

        MonitorParseInput broken = healthyInput();
        broken.servers = QByteArrayLiteral("{");
        const MonitorBundle stillUp = parseMonitorBundle(broken);
        QVERIFY(stillUp.reachable);
        QVERIFY(stillUp.servers.isEmpty());
    }

    void recommendsBestServerAndReadsOverview()
    {
        MonitorParseInput input = healthyInput();
        input.servers = QByteArrayLiteral("["
                                          "{\"name\":\"alpha\",\"status\":\"down\",\"tcp_ms\":5,\"cpu\":1,\"mem\":1},"
                                          "{\"name\":\"blocked\",\"status\":\"up\",\"tcp_ms\":10,\"cpu\":1,\"mem\":1,"
                                          "\"block\":{\"verdict\":\"blocked_ru\"}},"
                                          "{\"name\":\"slow\",\"status\":\"up\",\"tcp_ms\":80,\"cpu\":5,\"mem\":5,"
                                          "\"block\":{\"verdict\":\"ok\"}},"
                                          "{\"name\":\"near\",\"status\":\"up\",\"tcp_ms\":30,\"cpu\":50,\"mem\":10,"
                                          "\"block\":{\"verdict\":\"ok\"}}"
                                          "]");
        const MonitorBundle ranked = parseMonitorBundle(input);
        QCOMPARE(ranked.bestName, QStringLiteral("near"));
        QCOMPARE(ranked.bestPingMs, 30);
        QVERIFY(ranked.blockAlert);

        input.overview = QByteArrayLiteral("{\"best\":{\"name\":\"slow\",\"text\":\"Best hint\"}}");
        const MonitorBundle hinted = parseMonitorBundle(input);
        QCOMPARE(hinted.bestName, QStringLiteral("slow"));
        QCOMPARE(hinted.bestText, QStringLiteral("Best hint"));
        QCOMPARE(hinted.bestPingMs, 80);
    }

    void parsesPeersFromServerUsersAndFallbacks()
    {
        MonitorParseInput input = healthyInput();
        input.nowSec = 1700000012;
        input.servers = QByteArrayLiteral(
                "[{\"name\":\"alpha\",\"host\":\"192.0.2.10\",\"status\":\"up\",\"tcp_ms\":11,\"cpu\":4,\"mem\":8,"
                "\"users\":[{\"client\":\"old\",\"online\":true,\"down_total\":10,\"up_total\":10}]}]");
        input.serverDetails.append(QByteArrayLiteral(
                "{\"name\":\"alpha\",\"users\":["
                "{\"client\":\"phone\",\"online\":true,\"handshake_age\":12,\"down_total\":1048576,\"up_total\":2048,"
                "\"container\":\"amnezia-awg\",\"endpoint\":\"192.0.2.10:51820\",\"vpn_ip\":\"198.51.100.7\"},"
                "{\"client\":\"tablet\",\"online\":false,\"last_handshake\":1700000000,"
                "\"allowed_ips\":\"198.51.100.8/32, 203.0.113.9/32\"}"
                "]}"));

        const MonitorBundle bundle = parseMonitorBundle(input);
        QCOMPARE(bundle.devices.size(), 2);
        QCOMPARE(bundle.devices.at(0).name, QStringLiteral("phone"));
        QCOMPARE(bundle.devices.at(0).server, QStringLiteral("alpha"));
        QVERIFY(bundle.devices.at(0).online);
        QCOMPARE(bundle.devices.at(0).handshakeAgeSec, qint64(12));
        QVERIFY(bundle.devices.at(0).hasRx);
        QCOMPARE(bundle.devices.at(0).rxBytes, qint64(1048576));
        QVERIFY(bundle.devices.at(0).hasTx);
        QCOMPARE(bundle.devices.at(0).txBytes, qint64(2048));
        QCOMPARE(bundle.devices.at(0).protocol, QStringLiteral("amnezia-awg"));
        QCOMPARE(bundle.devices.at(0).vpnIp, QStringLiteral("198.51.100.7"));

        QCOMPARE(bundle.devices.at(1).name, QStringLiteral("tablet"));
        QVERIFY(!bundle.devices.at(1).online);
        QCOMPARE(bundle.devices.at(1).handshakeAgeSec, qint64(12));
        QCOMPARE(bundle.devices.at(1).vpnIp, QStringLiteral("198.51.100.8/32"));
        QVERIFY(!bundle.devices.at(1).hasRx);

        MonitorParseInput peers = healthyInput();
        peers.servers = QByteArrayLiteral("[{\"name\":\"beta\",\"status\":\"up\",\"tcp_ms\":5,\"cpu\":1,\"mem\":1}]");
        peers.peers = QByteArrayLiteral(
                "{\"peers\":[{\"name\":\"laptop\",\"server\":\"beta\",\"status\":\"online\",\"rx\":4096,\"tx\":512,"
                "\"protocol\":\"awg\",\"vpn_ip\":\"203.0.113.5\"}],"
                "\"clients\":[{\"device\":\"ignored\"}]}");
        const MonitorBundle fromPeers = parseMonitorBundle(peers);
        QCOMPARE(fromPeers.devices.size(), 1);
        QCOMPARE(fromPeers.devices.at(0).name, QStringLiteral("laptop"));
        QCOMPARE(fromPeers.devices.at(0).rxBytes, qint64(4096));
        QCOMPARE(fromPeers.devices.at(0).txBytes, qint64(512));
        QCOMPARE(fromPeers.devices.at(0).vpnIp, QStringLiteral("203.0.113.5"));
        QVERIFY(fromPeers.devices.at(0).online);

        MonitorParseInput clients = healthyInput();
        clients.servers = QByteArrayLiteral("[{\"name\":\"beta\",\"status\":\"ok\",\"tcp_ms\":5,\"cpu\":1,\"mem\":1}]");
        clients.peers = QByteArrayLiteral("{\"clients\":[{\"device\":\"tablet\",\"server\":\"beta\",\"status\":"
                                          "\"offline\",\"rx_bytes\":0,\"tx_bytes\":512,"
                                          "\"protocol\":\"wireguard\"}]}");
        const MonitorBundle fromClients = parseMonitorBundle(clients);
        QCOMPARE(fromClients.devices.size(), 1);
        QCOMPARE(fromClients.devices.at(0).name, QStringLiteral("tablet"));
        QVERIFY(!fromClients.devices.at(0).online);
        QVERIFY(fromClients.devices.at(0).hasRx);
        QCOMPARE(fromClients.devices.at(0).rxBytes, qint64(0));
        QCOMPARE(formatTrafficBytes(fromClients.devices.at(0).rxBytes), QStringLiteral("0 B"));
        QCOMPARE(fromClients.devices.at(0).handshakeAgeSec, qint64(-1));
    }

    void parsesThemeCodes()
    {
        QCOMPARE(parseThemeCode(QByteArrayLiteral("{\"theme_override\":\"JP\"}")), QStringLiteral("jp"));
        QCOMPARE(parseThemeCode(QByteArrayLiteral("{\"theme\":{\"country\":\"de\",\"key\":\"de\"}}")),
                 QStringLiteral("de"));
        QCOMPARE(parseThemeCode(QByteArrayLiteral("{\"appearance\":{\"theme_override\":\"fr\"}}")), QStringLiteral("fr"));
        QVERIFY(parseThemeCode(QByteArrayLiteral("{\"theme_override\":\"germany\"}")).isEmpty());
        QVERIFY(parseThemeCode(QByteArrayLiteral("[]")).isEmpty());

        MonitorParseInput input = healthyInput();
        input.servers = QByteArrayLiteral("[{\"name\":\"near\",\"status\":\"up\",\"tcp_ms\":10,\"cpu\":1,\"mem\":1,"
                                          "\"theme\":{\"country\":\"fr\",\"key\":\"fr\"}}]");
        QCOMPARE(parseMonitorBundle(input).themeCode, QStringLiteral("fr"));

        input.theme = QByteArrayLiteral("{\"pinned\":\"se\"}");
        QCOMPARE(parseMonitorBundle(input).themeCode, QStringLiteral("se"));
    }

    void wrappedStatusDocumentStillParses()
    {
        MonitorParseInput input = healthyInput();
        input.servers = QByteArrayLiteral("{\"ok\":true,\"servers\":[{\"name\":\"alpha\",\"status\":\"up\",\"latency_"
                                          "ms\":21,\"cpu\":3,\"mem\":4}],"
                                          "\"peers\":[{\"name\":\"phone\",\"server\":\"alpha\",\"online\":true,"
                                          "\"handshake_age\":12,\"rx\":1024,\"tx\":2048}]}");
        const MonitorBundle bundle = parseMonitorBundle(input);
        QCOMPARE(bundle.servers.size(), 1);
        QCOMPARE(bundle.servers.at(0).pingMs, 21);
        QCOMPARE(bundle.devices.size(), 1);
        QCOMPARE(bundle.devices.at(0).name, QStringLiteral("phone"));
        QCOMPARE(bundle.devices.at(0).rxBytes, qint64(1024));
    }
};

QTEST_MAIN(TestMonitorParser)
#include "testMonitorParser.moc"
