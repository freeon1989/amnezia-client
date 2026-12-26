#ifndef MONITOR_RESPONSE_PARSER_H
#define MONITOR_RESPONSE_PARSER_H

#include <QByteArray>
#include <QList>
#include <QString>
#include <QVector>

namespace amnezia::monitor
{

    struct MonitorServer
    {
        QString name;
        QString host;
        bool online = false;
        int pingMs = -1;
        double cpu = -1;
        double ram = -1;
        bool blockAlert = false;
        QString blockVerdict;
        int peersOnline = -1;
        int peersTotal = -1;
        qint64 uptimeSec = -1;
        double trafficBytesPerSec = -1;
        QString themeCode;
    };

    struct MonitorDevice
    {
        QString name;
        QString server;
        bool online = false;
        qint64 handshakeAgeSec = -1;
        qint64 rxBytes = 0;
        qint64 txBytes = 0;
        bool hasRx = false;
        bool hasTx = false;
        QString protocol;
        QString vpnIp;
    };

    struct MonitorHealth
    {
        bool recognized = false;
        bool ok = false;
    };

    struct MonitorParseInput
    {
        bool transportOk = false;
        QByteArray health;
        QByteArray servers;
        QByteArray overview;
        QList<QByteArray> serverDetails;
        QByteArray peers;
        QByteArray theme;
        qint64 nowSec = 0;
    };

    struct MonitorBundle
    {
        bool reachable = false;
        QVector<MonitorServer> servers;
        QVector<MonitorDevice> devices;
        QString bestName;
        QString bestText;
        int bestPingMs = -1;
        double bestCpu = -1;
        double bestRam = -1;
        bool blockAlert = false;
        QString themeCode;
    };

    MonitorHealth parseHealth(const QByteArray &body);
    MonitorBundle parseMonitorBundle(const MonitorParseInput &input);
    QString formatTrafficBytes(qint64 bytes);
    QString formatHandshakeAge(qint64 ageSeconds, bool online, const QString &language);
    QString parseThemeCode(const QByteArray &body);

}

#endif
