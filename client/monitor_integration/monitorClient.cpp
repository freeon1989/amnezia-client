#include "monitorClient.h"

#include <QDateTime>
#include <QLocale>
#include <QMetaObject>
#include <QtConcurrent/QtConcurrentRun>

#include "core/controllers/serversController.h"
#include "core/models/serverDescription.h"
#include "monitorAppStore.h"
#include "secureQSettings.h"

namespace amnezia::monitor
{

    namespace
    {

        constexpr QLatin1String kLanguageKey("Conf/appLanguage");
        constexpr int kForegroundPollSec = 20;
        constexpr int kBackgroundPollSec = 60;

    }

    MonitorDeviceModel::MonitorDeviceModel(QObject *parent) : QAbstractListModel(parent)
    {
    }

    int MonitorDeviceModel::rowCount(const QModelIndex &parent) const
    {
        if (parent.isValid())
            return 0;
        return m_rows.size();
    }

    int MonitorDeviceModel::count() const
    {
        return m_rows.size();
    }

    QVariant MonitorDeviceModel::data(const QModelIndex &index, int role) const
    {
        if (!index.isValid() || index.row() < 0 || index.row() >= m_rows.size())
            return {};
        const MonitorDeviceRecord &row = m_rows.at(index.row());
        switch (role) {
        case NameRole:
        case Qt::DisplayRole: return row.name;
        case ServerRole: return row.server;
        case OnlineRole: return row.online;
        case HandshakeRole: return row.handshake;
        case RxRole: return row.rx;
        case TxRole: return row.tx;
        case ProtocolRole: return row.protocol;
        case VpnIpRole: return row.vpnIp;
        default: return {};
        }
    }

    QHash<int, QByteArray> MonitorDeviceModel::roleNames() const
    {
        return { { NameRole, "name" },           { ServerRole, "server" }, { OnlineRole, "online" },
                 { HandshakeRole, "handshake" }, { RxRole, "rx" },         { TxRole, "tx" },
                 { ProtocolRole, "protocol" },   { VpnIpRole, "vpnIp" } };
    }

    void MonitorDeviceModel::setDevices(const QVector<MonitorDeviceRecord> &devices)
    {
        if (devices == m_all)
            return;
        m_all = devices;
        rebuild();
    }

    void MonitorDeviceModel::setSearchText(const QString &text)
    {
        if (text == m_searchText)
            return;
        m_searchText = text;
        rebuild();
    }

    void MonitorDeviceModel::setServerFilter(const QString &server)
    {
        if (server == m_serverFilter)
            return;
        m_serverFilter = server;
        rebuild();
    }

    void MonitorDeviceModel::setOnlineOnly(bool onlineOnly)
    {
        if (onlineOnly == m_onlineOnly)
            return;
        m_onlineOnly = onlineOnly;
        rebuild();
    }

    QVector<MonitorDeviceRecord> MonitorDeviceModel::applyFilter(const QVector<MonitorDeviceRecord> &devices) const
    {
        QVector<MonitorDeviceRecord> filtered;
        const QString needle = m_searchText.trimmed();
        for (const MonitorDeviceRecord &device : devices) {
            if (m_onlineOnly && !device.online)
                continue;
            if (!m_serverFilter.isEmpty() && device.server.compare(m_serverFilter, Qt::CaseInsensitive) != 0)
                continue;
            if (!needle.isEmpty()) {
                const QString haystack = device.name + QLatin1Char(' ') + device.server;
                if (!haystack.contains(needle, Qt::CaseInsensitive))
                    continue;
            }
            filtered.append(device);
        }
        return filtered;
    }

    void MonitorDeviceModel::rebuild()
    {
        const QVector<MonitorDeviceRecord> filtered = applyFilter(m_all);
        if (filtered == m_rows)
            return;

        bool sameIdentity = filtered.size() == m_rows.size() && !filtered.isEmpty();
        for (int index = 0; sameIdentity && index < filtered.size(); ++index) {
            if (filtered.at(index).name != m_rows.at(index).name || filtered.at(index).server != m_rows.at(index).server)
                sameIdentity = false;
        }
        if (sameIdentity) {
            m_rows = filtered;
            emit dataChanged(this->index(0), this->index(m_rows.size() - 1));
            return;
        }

        beginResetModel();
        m_rows = filtered;
        endResetModel();
        emit countChanged();
    }

    MonitorController::MonitorController(SecureQSettings *settings, ServersController *serversController, QObject *parent)
        : QObject(parent), m_settings(settings), m_serversController(serversController), m_timer(this), m_devices(this)
    {
        m_timer.setTimerType(Qt::CoarseTimer);
        connect(&m_timer, &QTimer::timeout, this, &MonitorController::refresh);
        applyTimer();
        QTimer::singleShot(0, this, &MonitorController::refresh);
    }

    bool MonitorController::enabled() const
    {
        return true;
    }

    bool MonitorController::reachable() const
    {
        return m_reachable;
    }

    bool MonitorController::refreshing() const
    {
        return m_refreshing;
    }

    QString MonitorController::statusText() const
    {
        return m_statusText;
    }

    QString MonitorController::statusPillText() const
    {
        return m_statusPillText;
    }

    QString MonitorController::bestServerName() const
    {
        return m_bestServerName;
    }

    QString MonitorController::bestServerHint() const
    {
        return m_bestServerHint;
    }

    bool MonitorController::blockAlert() const
    {
        return false;
    }

    QVariantList MonitorController::servers() const
    {
        return m_servers;
    }

    QStringList MonitorController::serverNames() const
    {
        return m_serverNames;
    }

    bool MonitorController::hasDevices() const
    {
        return m_hasDevices;
    }

    MonitorDeviceModel *MonitorController::devices()
    {
        return &m_devices;
    }

    QString MonitorController::searchText() const
    {
        return m_searchText;
    }

    void MonitorController::setSearchText(const QString &text)
    {
        if (text == m_searchText)
            return;
        m_searchText = text;
        m_devices.setSearchText(text);
        emit filterChanged();
    }

    QString MonitorController::serverFilter() const
    {
        return m_serverFilter;
    }

    void MonitorController::setServerFilter(const QString &server)
    {
        if (server == m_serverFilter)
            return;
        m_serverFilter = server;
        m_devices.setServerFilter(server);
        emit filterChanged();
    }

    bool MonitorController::onlineOnly() const
    {
        return m_onlineOnly;
    }

    void MonitorController::setOnlineOnly(bool onlineOnly)
    {
        if (onlineOnly == m_onlineOnly)
            return;
        m_onlineOnly = onlineOnly;
        m_devices.setOnlineOnly(onlineOnly);
        emit filterChanged();
    }

    void MonitorController::refresh()
    {
        if (m_refreshing)
            return;
        const int generation = ++m_generation;
        const QVector<MonitorCollectTarget> targets = collectTargets();
        const QHash<QString, MonitorNetSample> previousNet = m_netSamples;
        setRefreshing(true);

        (void)QtConcurrent::run([this, generation, targets, previousNet]() {
            const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
            QVector<MonitorCollectResult> results = readMonitorAppStore(monitorAppDatabasePath(), nowMs);
            if (results.isEmpty()) {
                results.reserve(targets.size());
                for (const MonitorCollectTarget &target : targets)
                    results.append(collectServerMonitor(target, previousNet.value(target.serverId), nowMs));
            }

            QMetaObject::invokeMethod(
                    this,
                    [this, generation, results]() {
                        if (generation != m_generation)
                            return;
                        applyResults(results);
                    },
                    Qt::QueuedConnection);
        });
    }

    void MonitorController::setScreenActive(bool active)
    {
        if (active == m_screenActive)
            return;
        m_screenActive = active;
        applyTimer();
        if (active)
            refresh();
    }

    void MonitorController::reformat()
    {
        if (!m_hasLastBundle)
            return;
        publish(m_lastBundle);
    }

    QString MonitorController::languageTag() const
    {
        if (!m_settings)
            return QLocale::system().name();
        return m_settings->value(kLanguageKey, QLocale::system().name()).toString();
    }

    void MonitorController::applyTimer()
    {
        const int seconds = m_screenActive ? kForegroundPollSec : kBackgroundPollSec;
        m_timer.setInterval(seconds * 1000);
        if (!m_timer.isActive())
            m_timer.start();
    }

    void MonitorController::setRefreshing(bool refreshing)
    {
        if (refreshing == m_refreshing)
            return;
        m_refreshing = refreshing;
        emit refreshingChanged();
    }

    QVector<MonitorCollectTarget> MonitorController::collectTargets() const
    {
        QVector<MonitorCollectTarget> targets;
        if (!m_serversController)
            return targets;

        const auto descriptions = m_serversController->buildServerDescriptions(false);
        const int count = m_serversController->getServersCount();
        for (int i = 0; i < count; ++i) {
            const QString serverId = m_serversController->getServerId(i);
            MonitorCollectTarget target;
            target.serverId = serverId;
            target.credentials = m_serversController->getServerCredentials(serverId);
            target.containers = m_serversController->getServerContainersMap(serverId);
            target.defaultContainer = m_serversController->getDefaultContainer(serverId);
            target.defaultContainerConfig = m_serversController->getContainerConfig(serverId, target.defaultContainer);
            for (const ServerDescription &description : descriptions) {
                if (description.serverId != serverId)
                    continue;
                target.serverName = description.serverName;
                target.hostName = description.hostName;
                break;
            }
            if (target.serverName.isEmpty())
                target.serverName = m_serversController->notificationDisplayName(serverId);
            if (target.hostName.isEmpty())
                target.hostName = target.credentials.hostName;
            if (target.serverName.isEmpty() && target.hostName.isEmpty())
                continue;
            targets.append(target);
        }
        return targets;
    }

    void MonitorController::applyResults(const QVector<MonitorCollectResult> &results)
    {
        MonitorBundle bundle;
        bool anySsh = false;
        bool anySshOk = false;
        bool anyAppStore = false;
        bool anyMetric = false;
        for (const MonitorCollectResult &result : results) {
            bundle.servers.append(result.server);
            bundle.devices += result.devices;
            if (result.hasNetSample)
                m_netSamples.insert(result.serverId, result.netSample);
            if (result.fromAppStore)
                anyAppStore = true;
            if (result.sshAttempted)
                anySsh = true;
            if (result.sshOk)
                anySshOk = true;
            if (result.server.online || result.server.pingMs >= 0 || result.server.cpu >= 0)
                anyMetric = true;
        }

        bundle.reachable = anyMetric || anySshOk || anyAppStore;
        recommendBest(&bundle);
        m_sshLimited = !anyAppStore && (!anySsh || !anySshOk);
        m_lastBundle = bundle;
        m_hasLastBundle = true;
        publish(bundle);
        setRefreshing(false);
    }

    void MonitorController::recommendBest(MonitorBundle *bundle) const
    {
        int bestIndex = -1;
        for (int i = 0; i < bundle->servers.size(); ++i) {
            const MonitorServer &server = bundle->servers.at(i);
            if (!server.online)
                continue;
            if (bestIndex < 0) {
                bestIndex = i;
                continue;
            }
            const MonitorServer &best = bundle->servers.at(bestIndex);
            const double serverLoad = qMax(server.cpu, server.ram);
            const double bestLoad = qMax(best.cpu, best.ram);
            if (server.pingMs >= 0 && (best.pingMs < 0 || server.pingMs < best.pingMs)
                && (serverLoad < 0 || bestLoad < 0 || serverLoad <= bestLoad + 15)) {
                bestIndex = i;
            } else if (best.pingMs < 0 && server.pingMs >= 0) {
                bestIndex = i;
            }
        }
        if (bestIndex < 0)
            return;
        const MonitorServer &best = bundle->servers.at(bestIndex);
        bundle->bestName = best.name;
        bundle->bestPingMs = best.pingMs;
        bundle->bestCpu = best.cpu;
        bundle->bestRam = best.ram;
    }

    void MonitorController::publish(const MonitorBundle &bundle)
    {
        m_reachable = bundle.reachable;
        m_hasDevices = !bundle.devices.isEmpty();
        m_bestServerName = bundle.bestName;

        if (bundle.servers.isEmpty())
            m_statusText = tr("No servers to monitor");
        else if (m_sshLimited && !bundle.reachable)
            m_statusText = tr("Could not read server status over SSH");
        else if (m_sshLimited)
            m_statusText = tr("CPU, memory and clients need a self-hosted server with SSH access");
        else
            m_statusText.clear();

        int headlinePing = bundle.bestPingMs;
        double headlineCpu = bundle.bestCpu;
        if (headlinePing < 0 || headlineCpu < 0) {
            for (const MonitorServer &server : bundle.servers) {
                if (!server.online && server.pingMs < 0)
                    continue;
                if (headlinePing < 0)
                    headlinePing = server.pingMs;
                if (headlineCpu < 0)
                    headlineCpu = server.cpu;
                break;
            }
        }

        if (!bundle.reachable)
            m_statusPillText.clear();
        else if (headlineCpu >= 0)
            m_statusPillText = tr("Monitor · %1 · CPU %2").arg(pingText(headlinePing), percentText(headlineCpu));
        else
            m_statusPillText = tr("Monitor · %1").arg(pingText(headlinePing));

        if (!bundle.bestName.isEmpty()) {
            double load = -1;
            if (bundle.bestCpu >= 0)
                load = bundle.bestCpu;
            if (bundle.bestRam >= 0)
                load = load < 0 ? bundle.bestRam : qMax(load, bundle.bestRam);
            const QString loadText = load < 0 ? QStringLiteral("—") : QString::number(qRound(load)) + QLatin1Char('%');
            m_bestServerHint =
                    tr("Best now: %1 · %2 · load %3").arg(bundle.bestName, pingText(bundle.bestPingMs), loadText);
        } else {
            m_bestServerHint.clear();
        }

        const QString language = languageTag();
        m_servers.clear();
        m_serverNames.clear();
        for (const MonitorServer &server : bundle.servers) {
            QVariantMap map;
            map.insert(QStringLiteral("name"), server.name);
            map.insert(QStringLiteral("host"), server.host);
            map.insert(QStringLiteral("online"), server.online);
            map.insert(QStringLiteral("pingText"), pingText(server.pingMs));
            map.insert(QStringLiteral("cpuText"), percentText(server.cpu));
            map.insert(QStringLiteral("ramText"), percentText(server.ram));
            map.insert(QStringLiteral("uptimeText"), formatUptime(server.uptimeSec, language));
            map.insert(QStringLiteral("trafficText"), formatBitrate(server.trafficBytesPerSec));
            map.insert(QStringLiteral("blockAlert"), false);
            map.insert(QStringLiteral("peersOnline"), server.peersOnline);
            map.insert(QStringLiteral("peersTotal"), server.peersTotal);
            m_servers.append(map);
            m_serverNames.append(server.name);
        }
        if (!m_serverFilter.isEmpty()) {
            bool known = false;
            for (const QString &name : m_serverNames) {
                if (name.compare(m_serverFilter, Qt::CaseInsensitive) == 0) {
                    known = true;
                    break;
                }
            }
            if (!known)
                setServerFilter(QString());
        }
        m_devices.setDevices(deviceRecords(bundle.devices));
        emit snapshotChanged();
    }

    QString MonitorController::pingText(int pingMs) const
    {
        if (pingMs < 0)
            return QStringLiteral("—");
        return tr("%1 ms").arg(pingMs);
    }

    QString MonitorController::percentText(double value) const
    {
        if (value < 0)
            return QStringLiteral("—");
        return QString::number(qRound(value)) + QLatin1Char('%');
    }

    QVector<MonitorDeviceRecord> MonitorController::deviceRecords(const QVector<MonitorDevice> &devices) const
    {
        const QString language = languageTag();
        QVector<MonitorDeviceRecord> records;
        records.reserve(devices.size());
        for (const MonitorDevice &device : devices) {
            MonitorDeviceRecord record;
            record.name = device.name.isEmpty() ? QStringLiteral("—") : device.name;
            record.server = device.server;
            record.online = device.online;
            record.handshake = formatHandshakeAge(device.handshakeAgeSec, device.online, language);
            record.rx = device.hasRx ? formatTrafficBytes(device.rxBytes) : QStringLiteral("—");
            record.tx = device.hasTx ? formatTrafficBytes(device.txBytes) : QStringLiteral("—");
            record.protocol = device.protocol;
            record.vpnIp = device.vpnIp;
            records.append(record);
        }
        return records;
    }

}
