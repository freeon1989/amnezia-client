#ifndef RUTRAFFICCATALOG_H
#define RUTRAFFICCATALOG_H

#include <QStringList>

namespace amnezia::ru_bypass
{

    class RuTrafficCatalog
    {
    public:
        static const QStringList &cidrs();
        static const QStringList &domains();
        static const QStringList &domainSuffixes();
        static const QStringList &androidPackages();
        static bool isRussianDomain(const QString &host);
    };

}

#endif
