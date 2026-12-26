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

        const QJsonValue portValue = countryObject.value(QStringLiteral("port"));
        if (portValue.isDouble()) {
            endpoint.port = portValue.toInt();
        } else {
            endpoint.port = parsePort(portValue.toString());
        }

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

}
