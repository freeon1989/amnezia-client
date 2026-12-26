#include "serverEndpoint.h"

#include <QJsonValue>
#include <QStringList>

#include "core/models/protocols/awgProtocolConfig.h"
#include "core/models/protocols/ikev2ProtocolConfig.h"
#include "core/models/protocols/openVpnProtocolConfig.h"
#include "core/models/protocols/wireGuardProtocolConfig.h"
#include "core/models/protocols/xrayProtocolConfig.h"
#include "core/utils/containers/containerUtils.h"

namespace amnezia
{
    namespace
    {

        int parsePort(const QString &value)
        {
            bool ok = false;
            const int port = value.toInt(&ok);
            return ok ? port : 0;
        }

        void applyNativeEndpoint(ServerEndpoint &endpoint, const QString &nativeConfig)
        {
            if (endpoint.isValid() || nativeConfig.isEmpty()) {
                return;
            }
            const ServerEndpoint nativeEndpoint = endpointFromNativeConfig(nativeConfig);
            if (endpoint.host.isEmpty()) {
                endpoint.host = nativeEndpoint.host;
            }
            if (endpoint.port <= 0) {
                endpoint.port = nativeEndpoint.port;
            }
        }

        QString firstHost(const QString &preferred, const QString &fallback)
        {
            return preferred.isEmpty() ? fallback : preferred;
        }

    }

    ServerEndpoint endpointFromContainer(const QString &serverHostName, DockerContainer container,
                                         const ContainerConfig &containerConfig)
    {
        ServerEndpoint endpoint;
        endpoint.host = serverHostName;

        if (container == DockerContainer::Awg || ContainerUtils::isAwgContainer(container)) {
            if (const AwgProtocolConfig *awg = containerConfig.getAwgProtocolConfig()) {
                if (awg->hasClientConfig()) {
                    endpoint.host = firstHost(awg->clientConfig->hostName, serverHostName);
                    endpoint.port = awg->clientConfig->port;
                    applyNativeEndpoint(endpoint, awg->clientConfig->nativeConfig);
                }
                if (endpoint.port <= 0) {
                    endpoint.port = parsePort(awg->serverConfig.port);
                }
            }
            return endpoint;
        }

        if (container == DockerContainer::WireGuard) {
            if (const WireGuardProtocolConfig *wireGuard = containerConfig.getWireGuardProtocolConfig()) {
                if (wireGuard->hasClientConfig()) {
                    endpoint.host = firstHost(wireGuard->clientConfig->hostName, serverHostName);
                    endpoint.port = wireGuard->clientConfig->port;
                    applyNativeEndpoint(endpoint, wireGuard->clientConfig->nativeConfig);
                }
                if (endpoint.port <= 0) {
                    endpoint.port = parsePort(wireGuard->serverConfig.port);
                }
            }
            return endpoint;
        }

        if (container == DockerContainer::OpenVpn) {
            if (const OpenVpnProtocolConfig *openVpn = containerConfig.getOpenVpnProtocolConfig()) {
                endpoint.port = parsePort(openVpn->serverConfig.port);
            }
            return endpoint;
        }

        if (container == DockerContainer::Xray || container == DockerContainer::SSXray) {
            if (const XrayProtocolConfig *xray = containerConfig.getXrayProtocolConfig()) {
                endpoint.port = parsePort(xray->serverConfig.port);
            }
            return endpoint;
        }

        if (container == DockerContainer::Ipsec) {
            if (const Ikev2ProtocolConfig *ikev2 = containerConfig.getIkev2ProtocolConfig()) {
                if (ikev2->hasClientConfig()) {
                    endpoint.host = firstHost(ikev2->clientConfig->hostName, serverHostName);
                } else {
                    endpoint.host = firstHost(ikev2->serverConfig.hostName, serverHostName);
                }
                endpoint.port = 500;
            }
            return endpoint;
        }

        return endpoint;
    }

    ServerEndpoint endpointFromCountryObject(const QJsonObject &countryObject)
    {
        ServerEndpoint endpoint;
        const QStringList hostKeys { QStringLiteral("hostName"), QStringLiteral("hostname"), QStringLiteral("host"),
                                     QStringLiteral("ip"), QStringLiteral("address") };
        for (const QString &key : hostKeys) {
            const QString host = countryObject.value(key).toString().trimmed();
            if (!host.isEmpty()) {
                endpoint.host = host;
                break;
            }
        }

        endpoint.port = portFromJsonValue(countryObject.value(QStringLiteral("port")));

        const QString endpointValue = countryObject.value(QStringLiteral("endpoint")).toString().trimmed();
        if (!endpointValue.isEmpty()) {
            const int separatorIndex = endpointValue.lastIndexOf(QLatin1Char(':'));
            if (separatorIndex > 0 && separatorIndex < endpointValue.size() - 1) {
                if (endpoint.host.isEmpty()) {
                    endpoint.host = endpointValue.left(separatorIndex);
                }
                if (endpoint.port <= 0) {
                    endpoint.port = parsePort(endpointValue.mid(separatorIndex + 1));
                }
            } else if (endpoint.host.isEmpty()) {
                endpoint.host = endpointValue;
            }
        }

        return endpoint;
    }

    int portFromJsonValue(const QJsonValue &value)
    {
        if (value.isDouble()) {
            return value.toInt();
        }
        return parsePort(value.toString());
    }

    ServerEndpoint endpointFromNativeConfig(const QString &nativeConfig)
    {
        ServerEndpoint endpoint;
        const QStringList lines = nativeConfig.split(QLatin1Char('\n'));
        for (const QString &rawLine : lines) {
            const QString line = rawLine.trimmed();
            if (!line.startsWith(QLatin1String("Endpoint"), Qt::CaseInsensitive)) {
                continue;
            }
            const int separator = line.indexOf(QLatin1Char('='));
            if (separator < 0) {
                continue;
            }
            const QString endpointValue = line.mid(separator + 1).trimmed();
            if (endpointValue.startsWith(QLatin1Char('['))) {
                const int closing = endpointValue.indexOf(QLatin1Char(']'));
                if (closing > 1 && closing + 2 < endpointValue.size()
                    && endpointValue.at(closing + 1) == QLatin1Char(':')) {
                    endpoint.host = endpointValue.mid(1, closing - 1);
                    endpoint.port = parsePort(endpointValue.mid(closing + 2));
                }
                break;
            }
            const int colon = endpointValue.lastIndexOf(QLatin1Char(':'));
            if (colon > 0 && colon < endpointValue.size() - 1) {
                endpoint.host = endpointValue.left(colon);
                endpoint.port = parsePort(endpointValue.mid(colon + 1));
            }
            break;
        }
        return endpoint;
    }

}
