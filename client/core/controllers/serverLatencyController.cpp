#include "serverLatencyController.h"

#include <optional>

#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QMetaObject>
#include <QVariantMap>
#include <QVector>
#include <QtConcurrent/QtConcurrentRun>

#include "core/controllers/connectionController.h"
#include "core/controllers/serversController.h"
#include "core/models/api/apiV2ServerConfig.h"
#include "core/models/containerConfig.h"
#include "core/protocols/vpnProtocol.h"
#include "core/utils/constants/apiKeys.h"
#include "core/utils/endpointLatencyProbe.h"
#include "core/utils/serverEndpoint.h"
#include "monitor_integration/monitorClient.h"

using namespace amnezia;

namespace
{
    constexpr int probeTimeoutMs = 1500;
}

ServerLatencyController::ServerLatencyController(ServersController *serversController,
                                                 ConnectionController *connectionController,
                                                 amnezia::monitor::MonitorController *monitorController, QObject *parent)
    : QObject(parent),
      m_serversController(serversController),
      m_connectionController(connectionController),
      m_monitorController(monitorController)
{
    if (m_connectionController) {
        connect(m_connectionController, &ConnectionController::connectionStateChanged, this,
                [this](Vpn::ConnectionState state) {
                    setVpnBusy(state == Vpn::ConnectionState::Connected || state == Vpn::ConnectionState::Connecting
                               || state == Vpn::ConnectionState::Preparing
                               || state == Vpn::ConnectionState::Reconnecting);
                });
    }
    if (m_monitorController) {
        connect(m_monitorController, &amnezia::monitor::MonitorController::snapshotChanged, this,
                [this]() { emit resultsChanged(); });
    }
}

int ServerLatencyController::revision() const
{
    return m_revision;
}

void ServerLatencyController::refresh()
{
    if (!m_serversController) {
        return;
    }

    ++m_generation;
    const int generation = m_generation;
    m_pending = 0;

    const QString defaultServerId = m_serversController->getDefaultServerId();

    QVector<ProbeTarget> targets;
    const auto descriptions = m_serversController->buildServerDescriptions(false);
    const int count = m_serversController->getServersCount();
    for (int i = 0; i < count; ++i) {
        const QString serverId = m_serversController->getServerId(i);
        if (m_vpnBusy && serverId != defaultServerId) {
            continue;
        }
        const DockerContainer container = m_serversController->getDefaultContainer(serverId);
        const ContainerConfig containerConfig = m_serversController->getContainerConfig(serverId, container);
        QString hostName;
        for (const ServerDescription &description : descriptions) {
            if (description.serverId == serverId) {
                hostName = description.hostName;
                break;
            }
        }
        const ServerEndpoint endpoint = endpointFromContainer(hostName, container, containerConfig);
        if (endpoint.isValid()) {
            targets.append({ serverId, QString(), endpoint.host, endpoint.port });
        }

        const auto apiV2 = m_serversController->apiV2Config(serverId);
        if (!apiV2.has_value()) {
            continue;
        }

        const QString selectedCountry = apiV2->apiConfig.serverCountryCode;
        for (const QJsonValue &countryValue : apiV2->apiConfig.availableCountries) {
            const QJsonObject countryObject = countryValue.toObject();
            const QString countryCode = countryObject.value(apiDefs::key::serverCountryCode).toString();
            if (countryCode.isEmpty()) {
                continue;
            }

            ServerEndpoint countryEndpoint = endpointFromCountryObject(countryObject);
            if (countryCode.compare(selectedCountry, Qt::CaseInsensitive) == 0 && endpoint.isValid()) {
                countryEndpoint = endpoint;
            }
            if (!countryEndpoint.isValid()) {
                m_countryPingMs.remove(countryCode.toLower());
                continue;
            }
            targets.append({ serverId, countryCode, countryEndpoint.host, countryEndpoint.port });
        }
        if (!selectedCountry.isEmpty() && endpoint.isValid()) {
            bool selectedListed = false;
            for (const ProbeTarget &target : targets) {
                if (target.countryCode.compare(selectedCountry, Qt::CaseInsensitive) == 0) {
                    selectedListed = true;
                    break;
                }
            }
            if (!selectedListed) {
                targets.append({ serverId, selectedCountry, endpoint.host, endpoint.port });
            }
        }
    }

    m_pending = targets.size();
    if (m_pending == 0) {
        ++m_revision;
        emit resultsChanged();
        return;
    }

    for (const ProbeTarget &target : targets) {
        startProbe(target, generation);
    }
}

QString ServerLatencyController::pingTextForServer(const QString &serverId) const
{
    return formatPing(m_pingMs.value(serverId, -1));
}

QString ServerLatencyController::loadTextForServer(const QString &serverId) const
{
    return monitorLoadText(serverId);
}

QString ServerLatencyController::pingTextForCountry(const QString &countryCode) const
{
    if (!m_serversController || countryCode.isEmpty()) {
        return {};
    }

    const QString serverId = apiServerIdForCountry(countryCode);
    if (serverId.isEmpty()) {
        return {};
    }

    const auto apiV2 = m_serversController->apiV2Config(serverId);
    if (!apiV2.has_value()) {
        return {};
    }

    ServerEndpoint countryEndpoint = endpointFromCountryObject(countryObject(serverId, countryCode));
    if (apiV2->apiConfig.serverCountryCode.compare(countryCode, Qt::CaseInsensitive) == 0) {
        const DockerContainer container = m_serversController->getDefaultContainer(serverId);
        const ContainerConfig containerConfig = m_serversController->getContainerConfig(serverId, container);
        QString hostName = apiV2->hostName;
        const auto descriptions = m_serversController->buildServerDescriptions(false);
        for (const ServerDescription &description : descriptions) {
            if (description.serverId == serverId) {
                hostName = description.hostName;
                break;
            }
        }
        const ServerEndpoint storedEndpoint = endpointFromContainer(hostName, container, containerConfig);
        if (storedEndpoint.isValid()) {
            countryEndpoint = storedEndpoint;
        }
    }
    if (!countryEndpoint.isValid()) {
        return {};
    }

    const QString countryPing = formatPing(m_countryPingMs.value(countryCode.toLower(), -1));
    if (!countryPing.isEmpty()) {
        return countryPing;
    }
    if (apiV2->apiConfig.serverCountryCode.compare(countryCode, Qt::CaseInsensitive) == 0) {
        return pingTextForServer(serverId);
    }
    return {};
}

QString ServerLatencyController::apiServerIdForCountry(const QString &countryCode) const
{
    if (!m_serversController) {
        return {};
    }

    const QString defaultServerId = m_serversController->getDefaultServerId();
    const auto defaultApi = m_serversController->apiV2Config(defaultServerId);
    if (defaultApi.has_value()
        && (defaultApi->apiConfig.serverCountryCode.compare(countryCode, Qt::CaseInsensitive) == 0
            || !countryObject(defaultServerId, countryCode).isEmpty())) {
        return defaultServerId;
    }

    const int count = m_serversController->getServersCount();
    for (int i = 0; i < count; ++i) {
        const QString serverId = m_serversController->getServerId(i);
        const auto apiV2 = m_serversController->apiV2Config(serverId);
        if (!apiV2.has_value()) {
            continue;
        }
        if (apiV2->apiConfig.serverCountryCode.compare(countryCode, Qt::CaseInsensitive) == 0
            || !countryObject(serverId, countryCode).isEmpty()) {
            return serverId;
        }
    }
    return {};
}

QJsonObject ServerLatencyController::countryObject(const QString &serverId, const QString &countryCode) const
{
    const auto apiV2 = m_serversController ? m_serversController->apiV2Config(serverId) : std::nullopt;
    if (!apiV2.has_value()) {
        return {};
    }
    for (const QJsonValue &countryValue : apiV2->apiConfig.availableCountries) {
        const QJsonObject object = countryValue.toObject();
        if (object.value(apiDefs::key::serverCountryCode).toString().compare(countryCode, Qt::CaseInsensitive) == 0) {
            return object;
        }
    }
    return {};
}

QString ServerLatencyController::summaryForServer(const QString &serverId) const
{
    const QString ping = pingTextForServer(serverId);
    const QString load = loadTextForServer(serverId);
    if (ping.isEmpty() && load.isEmpty()) {
        return {};
    }
    if (load.isEmpty()) {
        return ping;
    }
    if (ping.isEmpty()) {
        return load;
    }
    return ping + QStringLiteral(" · ") + load;
}

void ServerLatencyController::startProbe(const ProbeTarget &target, const int generation)
{
    const QString host = target.host;
    const int port = target.port;
    const QString serverId = target.serverId;
    const QString countryCode = target.countryCode;
    (void)QtConcurrent::run([this, host, port, serverId, countryCode, generation]() {
        const int pingMs = measureEndpointLatencyMs(host, port, probeTimeoutMs);
        QMetaObject::invokeMethod(
                this,
                [this, serverId, countryCode, pingMs, generation]() {
                    if (generation != m_generation) {
                        return;
                    }
                    if (!countryCode.isEmpty()) {
                        const QString countryKey = countryCode.toLower();
                        if (pingMs >= 0) {
                            m_countryPingMs.insert(countryKey, pingMs);
                        } else {
                            m_countryPingMs.remove(countryKey);
                        }
                    } else if (pingMs >= 0) {
                        m_pingMs.insert(serverId, pingMs);
                    } else {
                        m_pingMs.remove(serverId);
                    }
                    --m_pending;
                    ++m_revision;
                    emit resultsChanged();
                },
                Qt::QueuedConnection);
    });
}

QString ServerLatencyController::monitorLoadText(const QString &serverId) const
{
    if (!m_monitorController || !m_monitorController->reachable() || !m_serversController) {
        return {};
    }

    QString hostName;
    QString serverName;
    const auto descriptions = m_serversController->buildServerDescriptions(false);
    for (const ServerDescription &description : descriptions) {
        if (description.serverId == serverId) {
            hostName = description.hostName;
            serverName = description.serverName;
            break;
        }
    }

    const QVariantList servers = m_monitorController->servers();
    for (const QVariant &value : servers) {
        const QVariantMap server = value.toMap();
        const QString monitorHost = server.value(QStringLiteral("host")).toString();
        const QString monitorName = server.value(QStringLiteral("name")).toString();
        const bool hostMatch = !hostName.isEmpty() && monitorHost.compare(hostName, Qt::CaseInsensitive) == 0;
        const bool nameMatch = !serverName.isEmpty() && monitorName.compare(serverName, Qt::CaseInsensitive) == 0;
        if (!hostMatch && !nameMatch) {
            continue;
        }
        const QString cpu = server.value(QStringLiteral("cpuText")).toString();
        const QString ram = server.value(QStringLiteral("ramText")).toString();
        if (cpu.isEmpty() && ram.isEmpty()) {
            return {};
        }
        if (ram.isEmpty() || ram == QLatin1String("—")) {
            return tr("load %1").arg(cpu);
        }
        if (cpu.isEmpty() || cpu == QLatin1String("—")) {
            return tr("load %1").arg(ram);
        }
        return tr("CPU %1 · RAM %2").arg(cpu, ram);
    }
    return {};
}

QString ServerLatencyController::formatPing(const int pingMs) const
{
    if (pingMs < 0) {
        return {};
    }
    return tr("%1 ms").arg(pingMs);
}

void ServerLatencyController::setVpnBusy(const bool busy)
{
    if (m_vpnBusy == busy) {
        return;
    }
    m_vpnBusy = busy;
    refresh();
}
