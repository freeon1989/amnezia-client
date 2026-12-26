#include "monitorSshCollector.h"

#include <QDateTime>

#include "core/utils/containers/containerUtils.h"
#include "core/utils/errorCodes.h"
#include "core/utils/selfhosted/sshSession.h"
#include "core/utils/serverEndpoint.h"
#include "core/utils/tcpLatencyProbe.h"

namespace amnezia::monitor
{

    namespace
    {

        constexpr int kOnlineHandshakeSec = 180;
        constexpr int kPingTimeoutMs = 1500;

        QString runHostScript(SshSession &ssh, const ServerCredentials &credentials, const QString &script)
        {
            QString output;
            const auto collect = [&](const QString &chunk, libssh::Client &) {
                output += chunk;
                return ErrorCode::NoError;
            };
            if (ssh.runScript(credentials, script, collect) != ErrorCode::NoError)
                return {};
            return output;
        }

        QString section(const QString &text, const QString &begin, const QString &end)
        {
            const int start = text.indexOf(begin);
            if (start < 0)
                return {};
            const int from = start + begin.size();
            const int stop = end.isEmpty() ? -1 : text.indexOf(end, from);
            if (stop < 0)
                return text.mid(from);
            return text.mid(from, stop - from);
        }

        QString protocolName(DockerContainer container)
        {
            return ContainerUtils::containerTypeToProtocolString(container);
        }

        bool isPeerContainer(DockerContainer container)
        {
            return container == DockerContainer::WireGuard || ContainerUtils::isAwgContainer(container);
        }

        QString clientsTablePath(DockerContainer container)
        {
            return QStringLiteral("/opt/amnezia/%1/clientsTable").arg(ContainerUtils::containerTypeToString(container));
        }

        QString vpnAddress(const QString &allowedIps)
        {
            const QString first = allowedIps.section(QLatin1Char(','), 0, 0).trimmed();
            return first;
        }

    }

    MonitorCollectResult collectServerMonitor(const MonitorCollectTarget &target, const MonitorNetSample &previousNet,
                                              qint64 nowMs)
    {
        MonitorCollectResult result;
        result.serverId = target.serverId;
        result.server.name = target.serverName;
        result.server.host = target.hostName;

        const QString pingHost = !target.hostName.isEmpty() ? target.hostName : target.credentials.hostName;
        int pingPort = target.pingPort;
        if (pingPort <= 0) {
            const ServerEndpoint endpoint =
                    endpointFromContainer(pingHost, target.defaultContainer, target.defaultContainerConfig);
            if (endpoint.isValid())
                pingPort = endpoint.port;
        }
        if (!pingHost.isEmpty() && pingPort > 0)
            result.server.pingMs = measureTcpLatencyMs(pingHost, pingPort, kPingTimeoutMs);

        if (!target.credentials.isValid()) {
            result.server.online = result.server.pingMs >= 0;
            return result;
        }

        result.sshAttempted = true;
        SshSession ssh;
        const QString hostOutput = runHostScript(ssh, target.credentials,
                                                 QStringLiteral("echo __FREEON_STAT__\n"
                                                                "head -1 /proc/stat\n"
                                                                "sleep 1\n"
                                                                "head -1 /proc/stat\n"
                                                                "echo __FREEON_MEM__\n"
                                                                "cat /proc/meminfo\n"
                                                                "echo __FREEON_UPTIME__\n"
                                                                "cat /proc/uptime\n"
                                                                "echo __FREEON_NET__\n"
                                                                "cat /proc/net/dev\n"
                                                                "echo __FREEON_END__\n"));
        if (hostOutput.isEmpty()) {
            result.server.online = result.server.pingMs >= 0;
            return result;
        }

        result.sshOk = true;
        result.server.online = true;
        result.server.cpu = cpuPercentFromSamples(parseProcStatSamples(
                section(hostOutput, QStringLiteral("__FREEON_STAT__"), QStringLiteral("__FREEON_MEM__"))));
        result.server.ram = parseMemPercent(
                section(hostOutput, QStringLiteral("__FREEON_MEM__"), QStringLiteral("__FREEON_UPTIME__")));
        result.server.uptimeSec = parseUptimeSeconds(
                section(hostOutput, QStringLiteral("__FREEON_UPTIME__"), QStringLiteral("__FREEON_NET__")));

        const QHash<QString, MonitorNetCounters> currentNet =
                parseNetDev(section(hostOutput, QStringLiteral("__FREEON_NET__"), QStringLiteral("__FREEON_END__")));
        if (!currentNet.isEmpty()) {
            result.hasNetSample = true;
            result.netSample.counters = currentNet;
            result.netSample.collectedAtMs = nowMs;
            if (previousNet.collectedAtMs > 0) {
                double rxRate = -1;
                double txRate = -1;
                const double elapsedSec = double(nowMs - previousNet.collectedAtMs) / 1000.0;
                if (netRates(previousNet.counters, currentNet, elapsedSec, &rxRate, &txRate))
                    result.server.trafficBytesPerSec = rxRate + txRate;
            }
        }

        int peersOnline = 0;
        int peersTotal = 0;
        bool sawPeers = false;
        const qint64 nowSec = nowMs / 1000;
        for (auto it = target.containers.constBegin(); it != target.containers.constEnd(); ++it) {
            if (!isPeerContainer(it.key()))
                continue;
            const QString containerName = ContainerUtils::containerToString(it.key());
            const QString dump = runHostScript(
                    ssh, target.credentials,
                    QStringLiteral("sudo docker exec -i %1 sh -c 'awg show all dump 2>/dev/null || wg show all dump'")
                            .arg(containerName));
            const QVector<MonitorWgPeer> peers = parseWgDump(dump);
            if (dump.isEmpty() && peers.isEmpty())
                continue;

            sawPeers = true;
            QHash<QString, QString> names;
            SshSession tableSsh;
            ErrorCode tableError = ErrorCode::NoError;
            const QByteArray table = tableSsh.getTextFileFromContainer(it.key(), target.credentials,
                                                                       clientsTablePath(it.key()), tableError);
            if (tableError == ErrorCode::NoError)
                names = parseClientsTable(table);

            for (const MonitorWgPeer &peer : peers) {
                MonitorDevice device;
                device.server = target.serverName;
                device.name = names.value(peer.publicKey);
                if (device.name.isEmpty())
                    device.name = peer.publicKey.left(8);
                device.handshakeAgeSec = peer.handshakeSec > 0 ? qMax<qint64>(0, nowSec - peer.handshakeSec) : -1;
                device.online = peer.handshakeSec > 0 && device.handshakeAgeSec >= 0
                        && device.handshakeAgeSec < kOnlineHandshakeSec;
                device.rxBytes = peer.rxBytes;
                device.txBytes = peer.txBytes;
                device.hasRx = true;
                device.hasTx = true;
                device.protocol = protocolName(it.key());
                device.vpnIp = vpnAddress(peer.allowedIps);
                result.devices.append(device);
                ++peersTotal;
                if (device.online)
                    ++peersOnline;
            }
        }
        if (sawPeers) {
            result.server.peersOnline = peersOnline;
            result.server.peersTotal = peersTotal;
        }
        return result;
    }

}
