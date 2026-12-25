#include "appMonitorController.h"

#include "ruAppCatalog.h"

#include <QDateTime>
#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>

#include "secureQSettings.h"

#if defined(Q_OS_WIN)
    #include "core/utils/ipcClient.h"
#elif defined(Q_OS_ANDROID)
    #include "platforms/android/android_controller.h"
#endif

namespace amnezia::app_monitor
{

    namespace
    {

        constexpr char kLiveKey[] = "Conf/appMonitorLive";
        constexpr char kWatchedKey[] = "Conf/appMonitorWatchedApps";

        QByteArray unsupportedSnapshot(const QString &platform, const QString &limitation)
        {
            QJsonObject root;
            root.insert(QStringLiteral("supported"), false);
            root.insert(QStringLiteral("platform"), platform);
            root.insert(QStringLiteral("limitation"), limitation);
            root.insert(QStringLiteral("connections"), QJsonArray());
            return QJsonDocument(root).toJson(QJsonDocument::Compact);
        }

        bool isPublicLookupTarget(const QString &host)
        {
            const QHostAddress address(host);
            if (address.protocol() == QAbstractSocket::UnknownNetworkLayerProtocol)
                return false;
            if (address.isLoopback() || address.isLinkLocal() || address.isMulticast())
                return false;
            if (address.protocol() == QAbstractSocket::IPv4Protocol) {
                const quint32 value = address.toIPv4Address();
                const quint8 first = static_cast<quint8>((value >> 24) & 0xff);
                const quint8 second = static_cast<quint8>((value >> 16) & 0xff);
                if (first == 0 || first == 10 || first == 127 || first >= 224)
                    return false;
                if (first == 172 && second >= 16 && second <= 31)
                    return false;
                if (first == 192 && second == 168)
                    return false;
                if (first == 100 && second >= 64 && second <= 127)
                    return false;
                if (first == 169 && second == 254)
                    return false;
            }
            if (address.protocol() == QAbstractSocket::IPv6Protocol) {
                const QString text = address.toString().toLower();
                if (text.startsWith(QLatin1String("fc")) || text.startsWith(QLatin1String("fd")))
                    return false;
            }
            return true;
        }

        bool infoMatches(const amnezia::InstalledAppInfo &info, const QString &appId)
        {
            if (!info.packageName.isEmpty() && sameAppId(info.packageName, appId))
                return true;
            if (!info.appPath.isEmpty() && sameAppId(info.appPath, appId))
                return true;
            return false;
        }

    }

    AppTrafficListModel::AppTrafficListModel(QObject *parent) : QAbstractListModel(parent)
    {
    }

    int AppTrafficListModel::rowCount(const QModelIndex &parent) const
    {
        if (parent.isValid())
            return 0;
        return m_rows.size();
    }

    QVariant AppTrafficListModel::data(const QModelIndex &index, int role) const
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
            return {};
        const AppTrafficRow &row = m_rows.at(index.row());
        switch (role) {
        case AppIdRole: return row.appId;
        case AppNameRole: return row.appName;
        case ViaTunnelRole: return row.viaTunnel;
        case DirectRole: return row.direct;
        case BypassedRole: return row.bypassed;
        case WatchedRole: return row.watched;
        case UserWatchedRole: return row.userWatched;
        case CatalogWatchedRole: return row.catalogWatched;
        case ProbeRole: return row.probe;
        case ActiveRole: return row.active;
        case DestinationsRole: return row.destinations.join(QStringLiteral(" · "));
        case ProbeTargetsRole: return row.probeTargets.join(QStringLiteral(" · "));
        case SearchTextRole: return row.appName + QLatin1Char(' ') + row.appId;
        default: return {};
        }
    }

    QHash<int, QByteArray> AppTrafficListModel::roleNames() const
    {
        return {
            { AppIdRole, "appId" },
            { AppNameRole, "appName" },
            { ViaTunnelRole, "viaTunnel" },
            { DirectRole, "direct" },
            { BypassedRole, "bypassed" },
            { WatchedRole, "watched" },
            { UserWatchedRole, "userWatched" },
            { CatalogWatchedRole, "catalogWatched" },
            { ProbeRole, "probe" },
            { ActiveRole, "active" },
            { DestinationsRole, "destinations" },
            { ProbeTargetsRole, "probeTargets" },
            { SearchTextRole, "searchText" },
        };
    }

    int AppTrafficListModel::count() const
    {
        return m_rows.size();
    }

    void AppTrafficListModel::setRows(const QVector<AppTrafficRow> &rows)
    {
        if (rows == m_rows)
            return;

        bool sameOrder = rows.size() == m_rows.size();
        if (sameOrder) {
            for (int i = 0; i < rows.size(); ++i) {
                if (!sameAppId(rows.at(i).appId, m_rows.at(i).appId)) {
                    sameOrder = false;
                    break;
                }
            }
        }

        if (sameOrder) {
            for (int i = 0; i < rows.size(); ++i) {
                if (rows.at(i) == m_rows.at(i))
                    continue;
                m_rows[i] = rows.at(i);
                const QModelIndex changed = index(i);
                emit dataChanged(changed, changed);
            }
            return;
        }

        const bool countDiffers = rows.size() != m_rows.size();
        beginResetModel();
        m_rows = rows;
        endResetModel();
        if (countDiffers)
            emit countChanged();
    }

    QString AppTrafficListModel::appName(const QString &appId) const
    {
        for (const AppTrafficRow &row : m_rows) {
            if (sameAppId(row.appId, appId))
                return row.appName;
        }
        return {};
    }

    AppMonitorController::AppMonitorController(SecureQSettings *settings, SecureAppSettingsRepository *appSettings,
                                               AppSplitTunnelingController *splitTunneling, QObject *parent)
        : QObject(parent),
          m_settings(settings),
          m_appSettings(appSettings),
          m_splitTunneling(splitTunneling),
          m_apps(this),
          m_timer(this)
    {
        m_live = m_settings->value(QLatin1String(kLiveKey), false).toBool();
        m_timer.setTimerType(Qt::CoarseTimer);
        connect(&m_timer, &QTimer::timeout, this, &AppMonitorController::refresh);
        connect(m_appSettings, &SecureAppSettingsRepository::appsChanged, this,
                [this](amnezia::AppsRouteMode) { publish(); });
        connect(m_appSettings, &SecureAppSettingsRepository::appsRouteModeChanged, this,
                [this](amnezia::AppsRouteMode) { publish(); });
        connect(m_appSettings, &SecureAppSettingsRepository::appsSplitTunnelingEnabledChanged, this,
                [this](bool) { publish(); });
        loadInstalledApps();
        publish();
        if (m_live) {
            applyTimer();
            QTimer::singleShot(0, this, &AppMonitorController::refresh);
        }
    }

    void AppMonitorController::setRussiaDirect(const QString &appId)
    {
        const QString id = appId.trimmed();
        if (id.isEmpty() || !m_splitTunneling || !m_appSettings)
            return;
        if (currentBypassed(id))
            return;
        enableBypass(id);
        publish();
        emit bypassChanged(true);
    }

    void AppMonitorController::setExternalVpn(const QString &appId)
    {
        const QString id = appId.trimmed();
        if (id.isEmpty() || !m_splitTunneling || !m_appSettings)
            return;
        disableBypass(id);
        publish();
        emit bypassChanged(false);
    }

    bool AppMonitorController::liveMonitoring() const
    {
        return m_live;
    }

    void AppMonitorController::setLiveMonitoring(bool enabled)
    {
        if (m_live == enabled)
            return;
        m_live = enabled;
        m_settings->setValue(QLatin1String(kLiveKey), enabled);
        emit liveMonitoringChanged();
        applyTimer();
        if (enabled)
            refresh();
    }

    bool AppMonitorController::attributionAvailable() const
    {
        return m_supported;
    }

    QString AppMonitorController::limitation() const
    {
        return m_limitation;
    }

    bool AppMonitorController::refreshing() const
    {
        return m_refreshing;
    }

    AppTrafficListModel *AppMonitorController::apps()
    {
        return &m_apps;
    }

    QVariantList AppMonitorController::probeLog() const
    {
        QVariantList rows;
        for (int i = m_probeLog.size() - 1; i >= 0; --i) {
            const ProbeLogEntry &entry = m_probeLog.at(i);
            QVariantMap row;
            row.insert(QStringLiteral("appName"), entry.appName);
            row.insert(QStringLiteral("target"), entry.target);
            row.insert(QStringLiteral("epochMs"), entry.epochMs);
            rows.append(row);
        }
        return rows;
    }

    void AppMonitorController::setScreenActive(bool active)
    {
        if (m_screenActive == active)
            return;
        m_screenActive = active;
        if (active)
            m_serviceMisses = 0;
        applyTimer();
        if (active) {
            loadInstalledApps();
            refresh();
        }
    }

    void AppMonitorController::refresh()
    {
        if (m_refreshing)
            return;
        m_refreshing = true;
        emit refreshingChanged();
        const SnapshotParse parsed = parseConnectionSnapshot(takeSnapshot());
        m_hasSnapshot = true;
        m_supported = parsed.supported;
        m_limitation = parsed.limitation;
        m_connections = parsed.connections;
        publish();
        m_refreshing = false;
        emit refreshingChanged();
    }

    void AppMonitorController::toggleBypass(const QString &appId)
    {
        const QString id = appId.trimmed();
        if (id.isEmpty() || !m_splitTunneling || !m_appSettings)
            return;
        const bool enabled = !currentBypassed(id);
        if (enabled)
            enableBypass(id);
        else
            disableBypass(id);
        publish();
        emit bypassChanged(enabled);
    }

    void AppMonitorController::toggleWatch(const QString &appId)
    {
        const QString id = appId.trimmed();
        if (id.isEmpty())
            return;
        QStringList watched = m_settings->value(QLatin1String(kWatchedKey)).toStringList();
        bool removed = false;
        for (int i = watched.size() - 1; i >= 0; --i) {
            if (sameAppId(watched.at(i), id)) {
                watched.removeAt(i);
                removed = true;
            }
        }
        if (!removed) {
            watched.append(id);
            while (watched.size() > 200)
                watched.removeFirst();
        }
        m_settings->setValue(QLatin1String(kWatchedKey), watched);
        publish();
    }

    void AppMonitorController::onHostLookup(const QHostInfo &info)
    {
        const QString ip = m_lookupIds.take(info.lookupId());
        if (ip.isEmpty())
            return;
        m_lookupPending.remove(ip);
        QString hostname;
        if (info.error() == QHostInfo::NoError) {
            const QString resolved = info.hostName().trimmed().toLower();
            if (!resolved.isEmpty() && resolved != ip.toLower())
                hostname = resolved;
        }
        m_hostByIp.insert(ip, hostname);
        publish();
    }

    void AppMonitorController::loadInstalledApps()
    {
#if defined(Q_OS_ANDROID)
        m_installedIds.clear();
        m_installedNames.clear();
        const QJsonArray apps = AndroidController::instance()->getMonitorAppList();
        for (const QJsonValue &value : apps) {
            const QJsonObject object = value.toObject();
            const QString packageName = object.value(QStringLiteral("package")).toString().trimmed();
            if (packageName.isEmpty())
                continue;
            const QString name = object.value(QStringLiteral("name")).toString().trimmed();
            m_installedIds.append(packageName);
            m_installedNames.append(name.isEmpty() ? packageName : name);
        }
#else
        m_installedIds.clear();
        m_installedNames.clear();
#endif
    }

    void AppMonitorController::applyTimer()
    {
#if !defined(Q_OS_WIN) && !defined(Q_OS_ANDROID)
        m_timer.stop();
        return;
#else
        if (!m_screenActive && !m_live) {
            m_timer.stop();
            return;
        }
        int interval = m_screenActive ? 2000 : 8000;
        if (m_serviceMisses > 1)
            interval = m_screenActive ? 10000 : 20000;
        m_timer.setInterval(interval);
        if (!m_timer.isActive())
            m_timer.start();
#endif
    }

    void AppMonitorController::publish()
    {
        QVector<ConnectionRecord> connections = m_connections;
        for (ConnectionRecord &connection : connections) {
            const QString ip = destinationHost(connection.destination);
            if (connection.hostname.isEmpty() && m_hostByIp.contains(ip))
                connection.hostname = m_hostByIp.value(ip);
        }

        const QStringList exceptIds = idsForMode(amnezia::AppsRouteMode::VpnAllExceptApps);
        const QStringList forwardIds = idsForMode(amnezia::AppsRouteMode::VpnOnlyForwardApps);
        const bool splitEnabled = m_appSettings && m_appSettings->isAppsSplitTunnelingEnabled();
        const int routeMode = m_appSettings ? static_cast<int>(m_appSettings->appsRouteMode()) : 0;
        const QStringList userWatched = m_settings->value(QLatin1String(kWatchedKey)).toStringList();

        QStringList knownIds = exceptIds + userWatched + m_installedIds;
        for (const ConnectionRecord &connection : connections)
            knownIds.append(connection.appId);

        QStringList bypassedIds;
        for (const QString &id : knownIds) {
            if (appIsBypassed(id, splitEnabled, routeMode, exceptIds, forwardIds) && !listContainsApp(bypassedIds, id))
                bypassedIds.append(id);
        }

        ClassifyRequest request;
        request.connections = connections;
        request.bypassedAppIds = bypassedIds;
        request.userWatchedIds = userWatched;
        request.androidPackages = builtinAndroidPackages();
        request.windowsProcesses = builtinWindowsProcesses();

        const auto exceptApps = m_appSettings ? m_appSettings->vpnApps(amnezia::AppsRouteMode::VpnAllExceptApps)
                                              : QVector<amnezia::InstalledAppInfo>();
        for (const amnezia::InstalledAppInfo &app : exceptApps) {
            const QString id = app.packageName.isEmpty() ? app.appPath : app.packageName;
            if (id.isEmpty())
                continue;
            request.idleAppIds.append(id);
            request.idleNames.append(app.appName);
        }
        for (const QString &id : userWatched) {
            if (!listContainsApp(request.idleAppIds, id)) {
                request.idleAppIds.append(id);
                request.idleNames.append(QString());
            }
        }
        for (int i = 0; i < m_installedIds.size(); ++i) {
            const QString id = m_installedIds.at(i);
            if (id.isEmpty() || listContainsApp(request.idleAppIds, id))
                continue;
            request.idleAppIds.append(id);
            request.idleNames.append(i < m_installedNames.size() ? m_installedNames.at(i) : QString());
        }

        const QVector<AppTrafficRow> rows = classifyAppTraffic(request);
        m_apps.setRows(rows);
        noteProbes(rows);
        scheduleLookups(rows, connections);
        emit snapshotChanged();
    }

    QByteArray AppMonitorController::takeSnapshot()
    {
#if defined(Q_OS_WIN)
        const auto iface = IpcClient::TryInterface(m_serviceMisses == 0 ? 200 : 0);
        if (iface.isNull()) {
            ++m_serviceMisses;
            applyTimer();
            return unsupportedSnapshot(QStringLiteral("windows"), QStringLiteral("windows-service"));
        }
        auto pending = iface->appConnectionSnapshot();
        if (!pending.waitForFinished(1500)) {
            ++m_serviceMisses;
            applyTimer();
            return unsupportedSnapshot(QStringLiteral("windows"), QStringLiteral("windows-service"));
        }
        m_serviceMisses = 0;
        applyTimer();
        const QByteArray payload = pending.returnValue().toUtf8();
        if (payload.isEmpty())
            return unsupportedSnapshot(QStringLiteral("windows"), QStringLiteral("windows-tables"));
        return payload;
#elif defined(Q_OS_ANDROID)
        const QString payload = AndroidController::instance()->appConnectionSnapshot();
        if (payload.isEmpty())
            return unsupportedSnapshot(QStringLiteral("android"), QStringLiteral("android-limited"));
        return payload.toUtf8();
#else
        return unsupportedSnapshot(QStringLiteral("desktop"), QStringLiteral("desktop"));
#endif
    }

    void AppMonitorController::noteProbes(const QVector<AppTrafficRow> &rows)
    {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        bool changed = false;
        for (const AppTrafficRow &row : rows) {
            if (!row.probe)
                continue;
            for (const QString &target : row.probeTargets) {
                bool recent = false;
                for (int i = m_probeLog.size() - 1; i >= 0; --i) {
                    const ProbeLogEntry &entry = m_probeLog.at(i);
                    if (sameAppId(entry.appId, row.appId) && entry.target == target) {
                        recent = now - entry.epochMs < 60000;
                        break;
                    }
                }
                if (recent)
                    continue;
                ProbeLogEntry entry;
                entry.appId = row.appId;
                entry.appName = row.appName;
                entry.target = target;
                entry.epochMs = now;
                m_probeLog.append(entry);
                changed = true;
            }
        }
        while (m_probeLog.size() > 40) {
            m_probeLog.removeFirst();
            changed = true;
        }
        if (changed)
            emit probeLogChanged();
    }

    void AppMonitorController::scheduleLookups(const QVector<AppTrafficRow> &rows,
                                               const QVector<ConnectionRecord> &connections)
    {
        if (!m_supported || (!m_screenActive && !m_live))
            return;

        int budget = 8;
        for (const ConnectionRecord &connection : connections) {
            if (budget <= 0)
                break;
            if (!connection.viaTunnel)
                continue;
            bool watchedTunnel = false;
            for (const AppTrafficRow &row : rows) {
                if (row.watched && row.viaTunnel && sameAppId(row.appId, connection.appId)) {
                    watchedTunnel = true;
                    break;
                }
            }
            if (!watchedTunnel)
                continue;
            const QString ip = destinationHost(connection.destination);
            if (!isPublicLookupTarget(ip) || m_hostByIp.contains(ip) || m_lookupPending.contains(ip))
                continue;
            const int id = QHostInfo::lookupHost(ip, this, SLOT(onHostLookup(QHostInfo)));
            if (id < 0)
                continue;
            m_lookupPending.insert(ip);
            m_lookupIds.insert(id, ip);
            --budget;
        }
    }

    bool AppMonitorController::currentBypassed(const QString &appId) const
    {
        if (!m_appSettings)
            return false;
        return appIsBypassed(appId, m_appSettings->isAppsSplitTunnelingEnabled(),
                             static_cast<int>(m_appSettings->appsRouteMode()),
                             idsForMode(amnezia::AppsRouteMode::VpnAllExceptApps),
                             idsForMode(amnezia::AppsRouteMode::VpnOnlyForwardApps));
    }

    void AppMonitorController::enableBypass(const QString &appId)
    {
        const bool splitEnabled = m_appSettings->isAppsSplitTunnelingEnabled();
        const amnezia::AppsRouteMode mode = m_splitTunneling->getRouteMode();
        if (splitEnabled && mode == amnezia::AppsRouteMode::VpnOnlyForwardApps) {
            removeFromCurrent(appId);
            addToMode(amnezia::AppsRouteMode::VpnAllExceptApps, appId);
            return;
        }
        if (!splitEnabled)
            m_splitTunneling->toggleSplitTunneling(true);
        if (m_splitTunneling->getRouteMode() != amnezia::AppsRouteMode::VpnAllExceptApps)
            m_splitTunneling->setRouteMode(amnezia::AppsRouteMode::VpnAllExceptApps);
        addToCurrent(appId);
    }

    void AppMonitorController::disableBypass(const QString &appId)
    {
        const amnezia::AppsRouteMode mode = m_splitTunneling->getRouteMode();
        if (mode == amnezia::AppsRouteMode::VpnOnlyForwardApps) {
            addToCurrent(appId);
            removeFromMode(amnezia::AppsRouteMode::VpnAllExceptApps, appId);
            return;
        }
        if (mode == amnezia::AppsRouteMode::VpnAllExceptApps)
            removeFromCurrent(appId);
        else
            removeFromMode(amnezia::AppsRouteMode::VpnAllExceptApps, appId);
    }

    QString AppMonitorController::displayName(const QString &appId) const
    {
        const QString known = m_apps.appName(appId);
        if (!known.isEmpty())
            return known;
        const QString fileName = QFileInfo(appId).fileName();
        return fileName.isEmpty() ? appId : fileName;
    }

    amnezia::InstalledAppInfo AppMonitorController::infoFor(const QString &appId) const
    {
        amnezia::InstalledAppInfo info;
        info.appName = displayName(appId);
        const bool path = appId.contains(QLatin1Char('/')) || appId.contains(QLatin1Char('\\'))
                || appId.endsWith(QLatin1String(".exe"), Qt::CaseInsensitive);
        if (path)
            info.appPath = appId;
        else
            info.packageName = appId;
        return info;
    }

    int AppMonitorController::indexOfApp(const QVector<amnezia::InstalledAppInfo> &apps, const QString &appId) const
    {
        for (int i = 0; i < apps.size(); ++i) {
            if (infoMatches(apps.at(i), appId))
                return i;
        }
        return -1;
    }

    void AppMonitorController::addToCurrent(const QString &appId)
    {
        if (indexOfApp(m_splitTunneling->getApps(), appId) >= 0)
            return;
        m_splitTunneling->addApp(infoFor(appId));
    }

    void AppMonitorController::removeFromCurrent(const QString &appId)
    {
        const int index = indexOfApp(m_splitTunneling->getApps(), appId);
        if (index >= 0)
            m_splitTunneling->removeApp(index);
    }

    void AppMonitorController::addToMode(amnezia::AppsRouteMode mode, const QString &appId)
    {
        QVector<amnezia::InstalledAppInfo> apps = m_appSettings->vpnApps(mode);
        if (indexOfApp(apps, appId) >= 0)
            return;
        apps.append(infoFor(appId));
        m_appSettings->setVpnApps(mode, apps);
    }

    void AppMonitorController::removeFromMode(amnezia::AppsRouteMode mode, const QString &appId)
    {
        QVector<amnezia::InstalledAppInfo> apps = m_appSettings->vpnApps(mode);
        const int index = indexOfApp(apps, appId);
        if (index < 0)
            return;
        apps.removeAt(index);
        m_appSettings->setVpnApps(mode, apps);
    }

    QStringList AppMonitorController::idsForMode(amnezia::AppsRouteMode mode) const
    {
        QStringList ids;
        if (!m_appSettings)
            return ids;
        const auto apps = m_appSettings->vpnApps(mode);
        for (const amnezia::InstalledAppInfo &app : apps) {
            if (!app.packageName.isEmpty())
                ids.append(app.packageName);
            else if (!app.appPath.isEmpty())
                ids.append(app.appPath);
        }
        return ids;
    }

}
