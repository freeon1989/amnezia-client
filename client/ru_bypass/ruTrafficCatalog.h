#ifndef RUTRAFFICCATALOG_H
#define RUTRAFFICCATALOG_H

#include <QStringList>

namespace amnezia::ru_bypass
{

    class RuTrafficCatalog
    {
    public:
        static QStringList cidrs();
        static QStringList builtinCidrs();
        static void replaceCidrs(QStringList cidrs);
        static void clearCidrOverride();
        static const QStringList &domains();
        static const QStringList &domainSuffixes();
        static const QStringList &androidPackages();
        static bool isRussianDomain(const QString &host);
    };

}

#endif
