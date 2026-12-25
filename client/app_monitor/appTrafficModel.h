#ifndef APPTRAFFICMODEL_H
#define APPTRAFFICMODEL_H

#include <QString>
#include <QStringList>
#include <QVector>

namespace amnezia::app_monitor
{

    struct ConnectionRecord
    {
        QString appId;
        QString appName;
        QString destination;
        QString hostname;
        bool viaTunnel = false;
        QString proto;
    };

    struct AppTrafficRow
    {
        QString appId;
        QString appName;
        bool viaTunnel = false;
        bool direct = false;
        bool bypassed = false;
        bool watched = false;
        bool userWatched = false;
        bool catalogWatched = false;
        bool probe = false;
        bool active = false;
        QStringList destinations;
        QStringList probeTargets;

        bool operator==(const AppTrafficRow &other) const
        {
            return appId == other.appId && appName == other.appName && viaTunnel == other.viaTunnel
                    && direct == other.direct && bypassed == other.bypassed && watched == other.watched
                    && userWatched == other.userWatched && catalogWatched == other.catalogWatched
                    && probe == other.probe && active == other.active && destinations == other.destinations
                    && probeTargets == other.probeTargets;
        }
    };

    struct SnapshotParse
    {
        bool supported = false;
        QString platform;
        QString limitation;
        QVector<ConnectionRecord> connections;
    };

    struct ClassifyRequest
    {
        QVector<ConnectionRecord> connections;
        QStringList bypassedAppIds;
        QStringList idleAppIds;
        QStringList idleNames;
        QStringList userWatchedIds;
        QStringList androidPackages;
        QStringList windowsProcesses;
    };

    QStringList readListFile(const QString &path);
    QString destinationHost(const QString &destination);
    bool isProbeTarget(const QString &destination);
    bool sameAppId(const QString &left, const QString &right);
    bool isKnownRuApp(const QString &appId, const QString &appName, const QStringList &androidPackages,
                      const QStringList &windowsProcesses);
    bool isUserWatched(const QString &appId, const QStringList &userWatchedIds);
    bool appIsBypassed(const QString &appId, bool splitEnabled, int routeMode, const QStringList &exceptIds,
                       const QStringList &forwardIds);
    bool listContainsApp(const QStringList &ids, const QString &appId);

    SnapshotParse parseConnectionSnapshot(const QByteArray &json);
    QVector<AppTrafficRow> classifyAppTraffic(const ClassifyRequest &request);

}

#endif
