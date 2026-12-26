#ifndef MONITOR_SSH_COLLECTOR_H
#define MONITOR_SSH_COLLECTOR_H

#include <QHash>
#include <QMap>
#include <QString>
#include <QVector>

#include "core/models/containerConfig.h"
#include "core/utils/commonStructs.h"
#include "core/utils/containerEnum.h"
#include "monitorResponseParser.h"
#include "monitorSshParser.h"

namespace amnezia::monitor
{

    struct MonitorCollectTarget
    {
        QString serverId;
        QString serverName;
        QString hostName;
        ServerCredentials credentials;
        DockerContainer defaultContainer = DockerContainer::None;
        ContainerConfig defaultContainerConfig;
        QMap<DockerContainer, ContainerConfig> containers;
        int pingPort = 0;
    };

    struct MonitorNetSample
    {
        QHash<QString, MonitorNetCounters> counters;
        qint64 collectedAtMs = 0;
    };

    struct MonitorCollectResult
    {
        QString serverId;
        MonitorServer server;
        QVector<MonitorDevice> devices;
        MonitorNetSample netSample;
        bool sshAttempted = false;
        bool sshOk = false;
        bool fromAppStore = false;
        bool hasNetSample = false;
    };

    MonitorCollectResult collectServerMonitor(const MonitorCollectTarget &target, const MonitorNetSample &previousNet,
                                              qint64 nowMs);

}

#endif
