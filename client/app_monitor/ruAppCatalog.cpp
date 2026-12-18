#include "ruAppCatalog.h"

#include "appTrafficModel.h"

namespace amnezia::app_monitor
{

    QStringList builtinAndroidPackages()
    {
        static const QStringList values = readListFile(QStringLiteral(":/ru_bypass/data/ru_android_packages.txt"));
        return values;
    }

    QStringList builtinWindowsProcesses()
    {
        static const QStringList values = readListFile(QStringLiteral(":/app_monitor/data/ru_windows_processes.txt"));
        return values;
    }

}
