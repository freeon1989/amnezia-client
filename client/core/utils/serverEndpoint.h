#ifndef SERVERENDPOINT_H
#define SERVERENDPOINT_H

#include <QJsonObject>
#include <QJsonValue>
#include <QString>

#include "core/models/containerConfig.h"
#include "core/utils/containerEnum.h"

namespace amnezia
{

    struct ServerEndpoint
    {
        QString host;
        int port = 0;

        bool isValid() const
        {
            return !host.isEmpty() && port > 0 && port <= 65535;
        }
    };

    ServerEndpoint endpointFromContainer(const QString &serverHostName, DockerContainer container,
                                         const ContainerConfig &containerConfig);
    ServerEndpoint endpointFromCountryObject(const QJsonObject &countryObject);
    ServerEndpoint endpointFromNativeConfig(const QString &nativeConfig);
    int portFromJsonValue(const QJsonValue &value);

}

#endif
