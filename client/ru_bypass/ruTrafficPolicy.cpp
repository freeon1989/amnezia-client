#include "ruTrafficPolicy.h"

#include "ruTrafficCatalog.h"

#include <QHostAddress>

namespace amnezia::ru_bypass
{

    namespace
    {

        constexpr int VpnAllSites = 0;
        constexpr int VpnOnlyForwardSites = 1;
        constexpr int VpnAllExceptSites = 2;

        bool parseIpv4(const QString &text, quint32 &address)
        {
            const QString host = text.section(QLatin1Char('/'), 0, 0).trimmed();
            const QHostAddress parsed(host);
            if (parsed.protocol() != QAbstractSocket::IPv4Protocol)
                return false;
            address = parsed.toIPv4Address();
            return true;
        }

        bool parseCidr(const QString &cidr, quint32 &network, int &prefix)
        {
            const QStringList parts = cidr.trimmed().split(QLatin1Char('/'));
            if (parts.isEmpty() || parts.size() > 2)
                return false;
            if (!parseIpv4(parts.at(0), network))
                return false;

            prefix = 32;
            if (parts.size() == 2) {
                bool ok = false;
                prefix = parts.at(1).toInt(&ok);
                if (!ok || prefix < 0 || prefix > 32)
                    return false;
            }

            const quint32 mask = prefix == 0 ? 0u : (0xFFFFFFFFu << (32 - prefix));
            network &= mask;
            return true;
        }

        QString formatCidr(quint32 network, int prefix)
        {
            return QStringLiteral("%1/%2").arg(QHostAddress(network).toString()).arg(prefix);
        }

        QStringList normalized(const QStringList &values)
        {
            QStringList result;
            for (const QString &value : values) {
                const QString trimmed = value.trimmed();
                if (!trimmed.isEmpty() && !result.contains(trimmed))
                    result.append(trimmed);
            }
            return result;
        }

        bool coveredBy(const QString &site, const QStringList &cidrs)
        {
            for (const QString &cidr : cidrs) {
                if (site == cidr || cidrContains(cidr, site))
                    return true;
            }
            return false;
        }

        QStringList subtractCovered(const QStringList &sites, const QStringList &cidrs)
        {
            QStringList kept;
            for (const QString &site : sites) {
                if (!coveredBy(site, cidrs))
                    kept.append(site);
            }
            return kept;
        }

        QStringList unite(const QStringList &base, const QStringList &extra)
        {
            QStringList result = base;
            for (const QString &value : extra) {
                if (!result.contains(value))
                    result.append(value);
            }
            return result;
        }

        QStringList punchEndpoint(const QStringList &cidrs, const QString &endpoint)
        {
            quint32 endpointAddress = 0;
            if (!parseIpv4(endpoint, endpointAddress))
                return cidrs;

            QStringList result;
            for (const QString &cidr : cidrs) {
                quint32 network = 0;
                int prefix = 0;
                if (!parseCidr(cidr, network, prefix))
                    continue;

                const quint32 mask = prefix == 0 ? 0u : (0xFFFFFFFFu << (32 - prefix));
                if ((endpointAddress & mask) != network) {
                    result.append(formatCidr(network, prefix));
                    continue;
                }
                if (prefix == 32)
                    continue;

                quint32 base = network;
                int length = prefix;
                while (length < 32) {
                    const int childLength = length + 1;
                    const quint32 bit = 1u << (32 - childLength);
                    const quint32 lower = base;
                    const quint32 upper = base | bit;
                    const quint32 childMask = 0xFFFFFFFFu << (32 - childLength);
                    if ((endpointAddress & childMask) == lower) {
                        result.append(formatCidr(upper, childLength));
                        base = lower;
                    } else {
                        result.append(formatCidr(lower, childLength));
                        base = upper;
                    }
                    length = childLength;
                }
            }
            return normalized(result);
        }

        void mergeExclude(int &routeMode, QStringList &sites, const QStringList &cidrs)
        {
            if (routeMode == VpnOnlyForwardSites) {
                sites = subtractCovered(sites, cidrs);
                if (sites.isEmpty()) {
                    routeMode = VpnAllExceptSites;
                    sites = cidrs;
                }
                return;
            }

            routeMode = VpnAllExceptSites;
            sites = unite(sites, cidrs);
        }

        void removeFromRules(int &routeMode, QStringList &sites, const QStringList &cidrs, int allMode)
        {
            if (routeMode == VpnOnlyForwardSites || routeMode == VpnAllExceptSites)
                sites = subtractCovered(sites, cidrs);
            if (routeMode == VpnAllExceptSites && sites.isEmpty())
                routeMode = allMode;
        }

    }

    bool cidrContains(const QString &cidr, const QString &address)
    {
        quint32 network = 0;
        int prefix = 0;
        quint32 host = 0;
        if (!parseCidr(cidr, network, prefix) || !parseIpv4(address, host))
            return false;
        const quint32 mask = prefix == 0 ? 0u : (0xFFFFFFFFu << (32 - prefix));
        return (host & mask) == network;
    }

    QStringList strictBlockCidrs(const QString &vpnEndpoint)
    {
        const QStringList cidrs = RuTrafficCatalog::cidrs();
        return punchEndpoint(cidrs, vpnEndpoint);
    }

    RuSplitTunnelResult applyRuTraffic(const RuSplitTunnelRequest &request)
    {
        RuSplitTunnelResult result;
        result.routeMode = request.routeMode;
        result.sites = normalized(request.sites);
        result.appsRouteMode = request.appsRouteMode;
        result.apps = normalized(request.apps);

        if (request.mode == RuTrafficMode::Off)
            return result;

        const QStringList cidrs = strictBlockCidrs(request.vpnEndpoint);
        const QStringList packages = request.mergeAndroidPackages ? RuTrafficCatalog::androidPackages() : QStringList();

        if (request.mode == RuTrafficMode::StrictBlock && !request.excludeCidrsWhenStrict) {
            result.blockCidrs = cidrs;
            if (request.allowSiteSplit)
                removeFromRules(result.routeMode, result.sites, cidrs, VpnAllSites);
            if (request.mergeAndroidPackages)
                removeFromRules(result.appsRouteMode, result.apps, packages, VpnAllSites);
            return result;
        }

        if (request.allowSiteSplit && !cidrs.isEmpty()) {
            mergeExclude(result.routeMode, result.sites, cidrs);
            result.bypassCidrs = cidrs;
        }
        if (request.mergeAndroidPackages && !packages.isEmpty())
            mergeExclude(result.appsRouteMode, result.apps, packages);

        if (request.mode == RuTrafficMode::StrictBlock)
            result.blockCidrs = cidrs;

        return result;
    }

}
