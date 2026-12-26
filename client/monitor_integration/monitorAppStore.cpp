#include "monitorAppStore.h"

#include <QDir>
#include <QFileInfo>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QUuid>
#include <QVariant>

namespace amnezia::monitor
{

    namespace
    {

        QString envPath(const char *name)
        {
            return QString::fromLocal8Bit(qgetenv(name)).trimmed();
        }

        double queryDouble(const QSqlQuery &query, const char *column, double fallback)
        {
            const QVariant value = query.value(QLatin1String(column));
            if (!value.isValid() || value.isNull())
                return fallback;
            bool ok = false;
            const double number = value.toDouble(&ok);
            return ok ? number : fallback;
        }

        int queryInt(const QSqlQuery &query, const char *column, int fallback)
        {
            const QVariant value = query.value(QLatin1String(column));
            if (!value.isValid() || value.isNull())
                return fallback;
            bool ok = false;
            const int number = value.toInt(&ok);
            return ok ? number : fallback;
        }

    }

    QString monitorAppDatabasePath()
    {
        const QString overrideDir = envPath("AMNEZIA_APP_DIR");
        if (!overrideDir.isEmpty())
            return QDir(overrideDir).filePath(QStringLiteral("amnezia_monitor.db"));

#ifdef Q_OS_WIN
        const QString appData = envPath("APPDATA");
        if (!appData.isEmpty())
            return QDir(appData).filePath(QStringLiteral("AmneziaMonitor/amnezia_monitor.db"));
        return QDir(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation))
                .filePath(QStringLiteral("AmneziaMonitor/amnezia_monitor.db"));
#else
        const QString configHome = envPath("XDG_CONFIG_HOME");
        const QString root = configHome.isEmpty() ? QDir::home().filePath(QStringLiteral(".config")) : configHome;
        return QDir(root).filePath(QStringLiteral("amnezia-monitor/amnezia_monitor.db"));
#endif
    }

    bool monitorAppDatabaseAvailable()
    {
        return QFileInfo::exists(monitorAppDatabasePath());
    }

    QVector<MonitorCollectResult> readMonitorAppStore(const QString &databasePath, qint64 nowMs)
    {
        QVector<MonitorCollectResult> results;
        if (databasePath.isEmpty() || !QFileInfo::exists(databasePath))
            return results;

        const QString connectionName =
                QStringLiteral("freeon-monitor-app-%1").arg(QUuid::createUuid().toString(QUuid::WithoutBraces));
        {
            QSqlDatabase db = QSqlDatabase::addDatabase(QStringLiteral("QSQLITE"), connectionName);
            db.setDatabaseName(databasePath);
            db.setConnectOptions(QStringLiteral("QSQLITE_OPEN_READONLY"));
            if (!db.open()) {
                db = QSqlDatabase();
                QSqlDatabase::removeDatabase(connectionName);
                return results;
            }

            QSqlQuery servers(db);
            if (!servers.exec(
                        QStringLiteral("SELECT server, MAX(ts) AS ts FROM polls GROUP BY server ORDER BY server"))) {
                db.close();
                db = QSqlDatabase();
                QSqlDatabase::removeDatabase(connectionName);
                return results;
            }

            const qint64 nowSec = nowMs / 1000;
            while (servers.next()) {
                const QString serverName = servers.value(0).toString().trimmed();
                const double ts = servers.value(1).toDouble();
                if (serverName.isEmpty())
                    continue;

                QSqlQuery poll(db);
                poll.prepare(QStringLiteral("SELECT * FROM polls WHERE server=? AND ts=? LIMIT 1"));
                poll.addBindValue(serverName);
                poll.addBindValue(ts);
                if (!poll.exec() || !poll.next())
                    continue;

                MonitorCollectResult result;
                result.serverId = serverName;
                result.server.name = serverName;
                result.fromAppStore = true;
                result.sshOk = queryInt(poll, "ssh_ok", 0) != 0;
                result.server.online = queryInt(poll, "reachable", 0) != 0 || result.sshOk;
                const double pingMs = queryDouble(poll, "ping_ms", -1);
                const double tcpMs = queryDouble(poll, "tcp_ms", -1);
                if (pingMs >= 0)
                    result.server.pingMs = qRound(pingMs);
                else if (tcpMs >= 0)
                    result.server.pingMs = qRound(tcpMs);
                result.server.cpu = queryDouble(poll, "cpu_pct", -1);
                result.server.ram = queryDouble(poll, "mem_pct", -1);
                const double uptime = queryDouble(poll, "uptime_s", -1);
                if (uptime >= 0)
                    result.server.uptimeSec = qint64(uptime);
                const double rxBps = queryDouble(poll, "rx_bps", -1);
                const double txBps = queryDouble(poll, "tx_bps", -1);
                if (rxBps >= 0 || txBps >= 0)
                    result.server.trafficBytesPerSec = qMax(0.0, rxBps) + qMax(0.0, txBps);
                result.server.peersOnline = queryInt(poll, "peers_online", -1);
                result.server.peersTotal = queryInt(poll, "peers_total", -1);

                QSqlQuery peers(db);
                peers.prepare(QStringLiteral("SELECT client, pubkey, container, handshake, rx, tx, online FROM peers "
                                             "WHERE server=? AND ts=(SELECT MAX(ts) FROM peers WHERE server=?)"));
                peers.addBindValue(serverName);
                peers.addBindValue(serverName);
                if (peers.exec()) {
                    while (peers.next()) {
                        MonitorDevice device;
                        device.server = serverName;
                        device.name = peers.value(0).toString().trimmed();
                        const QString publicKey = peers.value(1).toString().trimmed();
                        if (device.name.isEmpty())
                            device.name = publicKey.left(8);
                        device.protocol = peers.value(2).toString().trimmed();
                        const qint64 handshake = peers.value(3).toLongLong();
                        device.handshakeAgeSec = handshake > 0 ? qMax<qint64>(0, nowSec - handshake) : -1;
                        device.rxBytes = peers.value(4).toLongLong();
                        device.txBytes = peers.value(5).toLongLong();
                        device.hasRx = !peers.value(4).isNull();
                        device.hasTx = !peers.value(5).isNull();
                        device.online = peers.value(6).toInt() != 0;
                        if (!device.name.isEmpty())
                            result.devices.append(device);
                    }
                }
                results.append(result);
            }

            db.close();
        }
        QSqlDatabase::removeDatabase(connectionName);
        return results;
    }

}
