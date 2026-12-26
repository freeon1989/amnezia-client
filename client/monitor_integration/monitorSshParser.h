#ifndef MONITOR_SSH_PARSER_H
#define MONITOR_SSH_PARSER_H

#include <QByteArray>
#include <QHash>
#include <QString>
#include <QVector>

namespace amnezia::monitor
{

    struct MonitorCpuSample
    {
        qint64 busy = 0;
        qint64 total = 0;
    };

    struct MonitorNetCounters
    {
        qint64 rxBytes = 0;
        qint64 txBytes = 0;
    };

    struct MonitorWgPeer
    {
        QString publicKey;
        QString endpoint;
        QString allowedIps;
        qint64 handshakeSec = 0;
        qint64 rxBytes = 0;
        qint64 txBytes = 0;
    };

    QVector<MonitorCpuSample> parseProcStatSamples(const QString &text);
    double cpuPercentFromSamples(const QVector<MonitorCpuSample> &samples);
    double parseMemPercent(const QString &text);
    qint64 parseUptimeSeconds(const QString &text);
    QHash<QString, MonitorNetCounters> parseNetDev(const QString &text);
    bool netRates(const QHash<QString, MonitorNetCounters> &previous, const QHash<QString, MonitorNetCounters> &current,
                  double elapsedSec, double *rxBytesPerSec, double *txBytesPerSec);
    QVector<MonitorWgPeer> parseWgDump(const QString &text);
    QHash<QString, QString> parseClientsTable(const QByteArray &body);
    QString formatUptime(qint64 seconds, const QString &language);
    QString formatBitrate(double bytesPerSec);

}

#endif
