#ifndef MONITOR_APP_STORE_H
#define MONITOR_APP_STORE_H

#include <QString>
#include <QVector>

#include "monitorSshCollector.h"

namespace amnezia::monitor
{

    QString monitorAppDatabasePath();
    bool monitorAppDatabaseAvailable();
    QVector<MonitorCollectResult> readMonitorAppStore(const QString &databasePath, qint64 nowMs);

}

#endif
