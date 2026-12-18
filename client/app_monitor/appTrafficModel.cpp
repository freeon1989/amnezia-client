#include "appTrafficModel.h"

#include "core/utils/routeModes.h"

#include <algorithm>

#include <QFile>
#include <QHash>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace amnezia::app_monitor
{

    namespace
    {

        const QStringList &probeDomains()
        {
            static const QStringList domains = {
                QStringLiteral("facebook.com"),
                QStringLiteral("fb.com"),
                QStringLiteral("fbcdn.net"),
                QStringLiteral("instagram.com"),
                QStringLiteral("cdninstagram.com"),
                QStringLiteral("x.com"),
                QStringLiteral("twitter.com"),
                QStringLiteral("twimg.com"),
                QStringLiteral("youtube.com"),
                QStringLiteral("youtu.be"),
                QStringLiteral("googlevideo.com"),
                QStringLiteral("ytimg.com"),
                QStringLiteral("google.com"),
                QStringLiteral("ipify.org"),
                QStringLiteral("2ip.ru"),
                QStringLiteral("2ip.io"),
                QStringLiteral("ifconfig.me"),
                QStringLiteral("ifconfig.co"),
                QStringLiteral("ifconfig.io"),
                QStringLiteral("icanhazip.com"),
                QStringLiteral("ipecho.net"),
                QStringLiteral("ident.me"),
                QStringLiteral("ipinfo.io"),
                QStringLiteral("ipapi.co"),
                QStringLiteral("ip-api.com"),
                QStringLiteral("seeip.org"),
                QStringLiteral("wtfismyip.com"),
                QStringLiteral("myexternalip.com"),
                QStringLiteral("whatismyipaddress.com"),
                QStringLiteral("whatismyip.com"),
                QStringLiteral("checkip.amazonaws.com"),
                QStringLiteral("whoer.net"),
                QStringLiteral("browserleaks.com"),
                QStringLiteral("ipleak.net"),
                QStringLiteral("dnsleaktest.com"),
                QStringLiteral("ip.sb"),
            };
            return domains;
        }

        bool hostMatchesDomain(const QString &host, const QString &domain)
        {
            return host == domain || host.endsWith(QLatin1Char('.') + domain);
        }

        bool isIpAddress(const QString &host)
        {
            return QHostAddress(host).protocol() != QAbstractSocket::UnknownNetworkLayerProtocol;
        }

        QString fileNameOf(const QString &path)
        {
            QString value = path.trimmed();
            value.replace(QLatin1Char('\\'), QLatin1Char('/'));
            const int slash = value.lastIndexOf(QLatin1Char('/'));
            if (slash >= 0)
                value = value.mid(slash + 1);
            return value.toLower();
        }

        QString normalizedId(const QString &appId)
        {
            QString value = appId.trimmed();
            value.replace(QLatin1Char('\\'), QLatin1Char('/'));
            return value.toLower();
        }

        QString preferredName(const QString &appId, const QString &appName)
        {
            const QString name = appName.trimmed();
            if (!name.isEmpty())
                return name;
            const QString fileName = fileNameOf(appId);
            if (!fileName.isEmpty())
                return fileName;
            return appId.trimmed();
        }

        QStringList cappedSorted(QSet<QString> values, int limit)
        {
            QStringList list = values.values();
            list.sort(Qt::CaseInsensitive);
            if (list.size() > limit)
                list = list.mid(0, limit);
            return list;
        }

    }

    QStringList readListFile(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
            return {};

        QStringList lines;
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                continue;
            lines.append(line);
        }
        lines.removeDuplicates();
        return lines;
    }

    QString destinationHost(const QString &destination)
    {
        QString value = destination.trimmed().toLower();
        if (value.isEmpty())
            return {};

        if (value.startsWith(QLatin1Char('['))) {
            const int end = value.indexOf(QLatin1Char(']'));
            if (end > 1)
                return value.mid(1, end - 1);
        }

        const int scheme = value.indexOf(QStringLiteral("://"));
        if (scheme >= 0)
            value = value.mid(scheme + 3);

        const int slash = value.indexOf(QLatin1Char('/'));
        if (slash >= 0)
            value = value.left(slash);

        if (value.count(QLatin1Char(':')) == 1) {
            const QString port = value.section(QLatin1Char(':'), 1, 1);
            bool ok = false;
            const int portNumber = port.toInt(&ok);
            if (ok && portNumber > 0 && portNumber <= 65535)
                value = value.section(QLatin1Char(':'), 0, 0);
        }

        if (value.endsWith(QLatin1Char('.')))
            value.chop(1);
        return value;
    }

    bool isProbeTarget(const QString &destination)
    {
        const QString host = destinationHost(destination);
        if (host.isEmpty() || isIpAddress(host))
            return false;

        if (host.startsWith(QLatin1String("stun.")) || host.startsWith(QLatin1String("stuns."))
            || host.startsWith(QLatin1String("turn.")) || host.startsWith(QLatin1String("turns."))
            || host == QLatin1String("webrtc") || host.startsWith(QLatin1String("webrtc."))
            || host.contains(QLatin1String(".webrtc."))) {
            return true;
        }

        for (const QString &domain : probeDomains()) {
            if (hostMatchesDomain(host, domain))
                return true;
        }
        return false;
    }

    bool sameAppId(const QString &left, const QString &right)
    {
        const QString a = normalizedId(left);
        const QString b = normalizedId(right);
        return !a.isEmpty() && a == b;
    }

    bool listContainsApp(const QStringList &ids, const QString &appId)
    {
        for (const QString &id : ids) {
            if (sameAppId(id, appId))
                return true;
        }
        return false;
    }

    bool isKnownRuApp(const QString &appId, const QString &appName, const QStringList &androidPackages,
                      const QStringList &windowsProcesses)
    {
        const QString id = appId.trimmed();
        const QString name = appName.trimmed();
        for (const QString &packageName : androidPackages) {
            if (id.compare(packageName, Qt::CaseInsensitive) == 0 || name.compare(packageName, Qt::CaseInsensitive) == 0) {
                return true;
            }
        }

        const QString idFile = fileNameOf(id);
        const QString nameFile = fileNameOf(name);
        for (const QString &processName : windowsProcesses) {
            const QString expected = processName.trimmed().toLower();
            if (expected.isEmpty())
                continue;
            if (idFile == expected || nameFile == expected)
                return true;
        }
        return false;
    }

    bool isUserWatched(const QString &appId, const QStringList &userWatchedIds)
    {
        return listContainsApp(userWatchedIds, appId);
    }

    bool appIsBypassed(const QString &appId, bool splitEnabled, int routeMode, const QStringList &exceptIds,
                       const QStringList &forwardIds)
    {
        static_assert(static_cast<int>(amnezia::AppsRouteMode::VpnAllApps) == 0, "apps route mode changed");
        static_assert(static_cast<int>(amnezia::AppsRouteMode::VpnOnlyForwardApps) == 1, "apps route mode changed");
        static_assert(static_cast<int>(amnezia::AppsRouteMode::VpnAllExceptApps) == 2, "apps route mode changed");

        if (!splitEnabled || appId.trimmed().isEmpty())
            return false;
        if (routeMode == static_cast<int>(amnezia::AppsRouteMode::VpnAllExceptApps)) {
            if (exceptIds.isEmpty())
                return false;
            return listContainsApp(exceptIds, appId);
        }
        if (routeMode == static_cast<int>(amnezia::AppsRouteMode::VpnOnlyForwardApps)) {
            if (forwardIds.isEmpty())
                return false;
            return !listContainsApp(forwardIds, appId);
        }
        return false;
    }

    SnapshotParse parseConnectionSnapshot(const QByteArray &json)
    {
        SnapshotParse parsed;
        const QJsonDocument document = QJsonDocument::fromJson(json);
        if (!document.isObject()) {
            parsed.limitation = QStringLiteral("unreadable");
            return parsed;
        }

        const QJsonObject root = document.object();
        parsed.supported = root.value(QStringLiteral("supported")).toBool(false);
        parsed.platform = root.value(QStringLiteral("platform")).toString();
        parsed.limitation = root.value(QStringLiteral("limitation")).toString();
        if (!parsed.supported && parsed.limitation.isEmpty())
            parsed.limitation = QStringLiteral("unreadable");

        const QJsonArray connections = root.value(QStringLiteral("connections")).toArray();
        parsed.connections.reserve(connections.size());
        for (const QJsonValue &value : connections) {
            if (!value.isObject())
                continue;
            const QJsonObject object = value.toObject();
            ConnectionRecord record;
            record.appId = object.value(QStringLiteral("appId")).toString().trimmed().left(1024);
            record.appName = object.value(QStringLiteral("appName")).toString().trimmed().left(256);
            record.destination = object.value(QStringLiteral("destination")).toString().trimmed().left(512);
            record.hostname = object.value(QStringLiteral("hostname")).toString().trimmed().left(512);
            record.viaTunnel = object.value(QStringLiteral("viaTunnel")).toBool(false);
            record.proto = object.value(QStringLiteral("proto")).toString().trimmed().left(16);
            if (record.appId.isEmpty())
                continue;
            parsed.connections.append(record);
        }
        return parsed;
    }

    QVector<AppTrafficRow> classifyAppTraffic(const ClassifyRequest &request)
    {
        struct Accumulator
        {
            AppTrafficRow row;
            QSet<QString> destinations;
            QSet<QString> probeTargets;
        };

        QHash<QString, Accumulator> rows;
        QStringList order;

        auto touch = [&](const QString &appId, const QString &appName) -> Accumulator & {
            const QString key = normalizedId(appId);
            if (!rows.contains(key)) {
                Accumulator created;
                created.row.appId = appId.trimmed();
                created.row.appName = preferredName(appId, appName);
                rows.insert(key, created);
                order.append(key);
            } else if (rows[key].row.appName.isEmpty()) {
                rows[key].row.appName = preferredName(appId, appName);
            } else if (!appName.trimmed().isEmpty() && rows[key].row.appName == fileNameOf(appId)) {
                rows[key].row.appName = appName.trimmed();
            }
            return rows[key];
        };

        for (const ConnectionRecord &connection : request.connections) {
            if (connection.appId.trimmed().isEmpty())
                continue;
            Accumulator &row = touch(connection.appId, connection.appName);
            row.row.active = true;
            if (connection.viaTunnel)
                row.row.viaTunnel = true;
            else
                row.row.direct = true;

            const QString shown = connection.hostname.trimmed().isEmpty() ? destinationHost(connection.destination)
                                                                          : destinationHost(connection.hostname);
            if (!shown.isEmpty())
                row.destinations.insert(shown);
        }

        for (int i = 0; i < request.idleAppIds.size(); ++i) {
            const QString appId = request.idleAppIds.at(i).trimmed();
            if (appId.isEmpty())
                continue;
            const QString name = i < request.idleNames.size() ? request.idleNames.at(i) : QString();
            touch(appId, name);
        }

        for (const QString &key : order) {
            Accumulator &row = rows[key];
            row.row.userWatched = isUserWatched(row.row.appId, request.userWatchedIds);
            row.row.catalogWatched =
                    isKnownRuApp(row.row.appId, row.row.appName, request.androidPackages, request.windowsProcesses);
            row.row.watched = row.row.userWatched || row.row.catalogWatched;
            row.row.bypassed = listContainsApp(request.bypassedAppIds, row.row.appId);
        }

        for (const ConnectionRecord &connection : request.connections) {
            const QString key = normalizedId(connection.appId);
            if (!rows.contains(key) || !connection.viaTunnel)
                continue;
            Accumulator &row = rows[key];
            if (!row.row.watched)
                continue;
            const QString candidate =
                    connection.hostname.trimmed().isEmpty() ? connection.destination : connection.hostname;
            if (!isProbeTarget(candidate))
                continue;
            const QString target = destinationHost(candidate);
            if (!target.isEmpty())
                row.probeTargets.insert(target);
        }

        QVector<AppTrafficRow> result;
        result.reserve(order.size());
        for (const QString &key : order) {
            Accumulator row = rows.value(key);
            row.row.destinations = cappedSorted(row.destinations, 8);
            row.row.probeTargets = cappedSorted(row.probeTargets, 4);
            row.row.probe = !row.row.probeTargets.isEmpty();
            result.append(row.row);
        }

        std::sort(result.begin(), result.end(), [](const AppTrafficRow &left, const AppTrafficRow &right) {
            if (left.probe != right.probe)
                return left.probe;
            if (left.viaTunnel != right.viaTunnel)
                return left.viaTunnel;
            if (left.active != right.active)
                return left.active;
            const int byName = left.appName.compare(right.appName, Qt::CaseInsensitive);
            if (byName != 0)
                return byName < 0;
            return left.appId.compare(right.appId, Qt::CaseInsensitive) < 0;
        });
        return result;
    }

}
