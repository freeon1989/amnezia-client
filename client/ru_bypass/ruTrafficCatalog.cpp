#include "ruTrafficCatalog.h"

#include "core/utils/stringListUnique.h"

#include <QFile>
#include <QMutex>
#include <QMutexLocker>
#include <QString>

#include <utility>

namespace amnezia::ru_bypass
{

    namespace
    {

        QStringList loadLines(const QString &path)
        {
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly | QIODevice::Text))
                return {};

            QStringList lines;
            while (!file.atEnd()) {
                const QString line = QString::fromUtf8(file.readLine()).trimmed();
                if (line.isEmpty() || line.startsWith(QLatin1Char('#')))
                    continue;
                lines.append(line);
            }
            return uniquePreservingOrder(lines);
        }

        QStringList filterSuffixes(const QStringList &domains)
        {
            QStringList suffixes;
            for (const QString &domain : domains) {
                if (domain.startsWith(QLatin1Char('.')))
                    suffixes.append(domain.toLower());
            }
            return suffixes;
        }

        QStringList filterHosts(const QStringList &domains)
        {
            QStringList hosts;
            for (const QString &domain : domains) {
                if (!domain.startsWith(QLatin1Char('.')))
                    hosts.append(domain.toLower());
            }
            return hosts;
        }

        QMutex &cidrMutex()
        {
            static QMutex mutex;
            return mutex;
        }

        QStringList &cidrOverride()
        {
            static QStringList values;
            return values;
        }

        bool &cidrOverrideActive()
        {
            static bool active = false;
            return active;
        }

    }

    QStringList RuTrafficCatalog::builtinCidrs()
    {
        static const QStringList values = loadLines(QStringLiteral(":/ru_bypass/data/ru_cidrs.txt"));
        return values;
    }

    QStringList RuTrafficCatalog::cidrs()
    {
        QMutexLocker locker(&cidrMutex());
        if (cidrOverrideActive())
            return cidrOverride();
        return builtinCidrs();
    }

    void RuTrafficCatalog::replaceCidrs(QStringList cidrs)
    {
        if (cidrs.isEmpty())
            return;

        QMutexLocker locker(&cidrMutex());
        cidrOverride() = std::move(cidrs);
        cidrOverrideActive() = true;
    }

    void RuTrafficCatalog::clearCidrOverride()
    {
        QMutexLocker locker(&cidrMutex());
        cidrOverride().clear();
        cidrOverrideActive() = false;
    }

    const QStringList &RuTrafficCatalog::domains()
    {
        static const QStringList values = filterHosts(loadLines(QStringLiteral(":/ru_bypass/data/ru_domains.txt")));
        return values;
    }

    const QStringList &RuTrafficCatalog::domainSuffixes()
    {
        static const QStringList values = filterSuffixes(loadLines(QStringLiteral(":/ru_bypass/data/ru_domains.txt")));
        return values;
    }

    const QStringList &RuTrafficCatalog::androidPackages()
    {
        static const QStringList values = loadLines(QStringLiteral(":/ru_bypass/data/ru_android_packages.txt"));
        return values;
    }

    bool RuTrafficCatalog::isRussianDomain(const QString &host)
    {
        const QString normalized = host.trimmed().toLower();
        if (normalized.isEmpty())
            return false;

        for (const QString &suffix : domainSuffixes()) {
            if (normalized.size() > suffix.size() && normalized.endsWith(suffix))
                return true;
        }
        for (const QString &domain : domains()) {
            if (normalized == domain || normalized.endsWith(QLatin1Char('.') + domain))
                return true;
        }
        return false;
    }

}
