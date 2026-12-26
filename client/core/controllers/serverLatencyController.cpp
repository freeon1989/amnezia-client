#include "serverLatencyController.h"

#include <QMetaObject>
#include <QVariantMap>
#include <QVector>
#include <QtConcurrent/QtConcurrentRun>

#include "core/controllers/connectionController.h"
#include "core/controllers/serversController.h"
#include "core/models/containerConfig.h"
#include "core/protocols/vpnProtocol.h"
#include "core/utils/serverEndpoint.h"
#include "core/utils/tcpLatencyProbe.h"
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
        if (!endpoint.isValid()) {
            continue;
        }
        targets.append({ serverId, endpoint.host, endpoint.port });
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
    const QString serverId = m_serversController->getDefaultServerId();
    const auto apiV2 = m_serversController->apiV2Config(serverId);
    if (!apiV2.has_value()) {
        return {};
    }
    if (apiV2->apiConfig.serverCountryCode.compare(countryCode, Qt::CaseInsensitive) != 0) {
        return {};
    }
    return pingTextForServer(serverId);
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
    (void)QtConcurrent::run([this, host, port, serverId, generation]() {
        const int pingMs = measureTcpLatencyMs(host, port, probeTimeoutMs);
        QMetaObject::invokeMethod(
                this,
                [this, serverId, pingMs, generation]() {
                    if (generation != m_generation) {
                        return;
                    }
                    if (pingMs >= 0) {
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
