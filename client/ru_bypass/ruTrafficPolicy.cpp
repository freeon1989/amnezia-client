#include "ruTrafficPolicy.h"

#include "ruTrafficCatalog.h"

#include <QHostAddress>
#include <QSet>
#include <QVector>

#include <algorithm>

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
            QSet<QString> seen;
            result.reserve(values.size());
            seen.reserve(values.size());
            for (const QString &value : values) {
                const QString trimmed = value.trimmed();
                if (trimmed.isEmpty() || seen.contains(trimmed))
                    continue;
                seen.insert(trimmed);
                result.append(trimmed);
            }
            return result;
        }

        struct Ipv4Prefix
        {
            quint32 network = 0;
            int length = 32;
        };

        void appendCanonical(QVector<Ipv4Prefix> &out, quint64 start, quint64 endExclusive)
        {
            while (start < endExclusive) {
                const quint64 remaining = endExclusive - start;
                const quint64 alignment = start == 0 ? 0x100000000ull : (start & (0ull - start));
                quint64 size = 1;
                while (size < remaining && size < alignment && size <= (quint64 { 1 } << 63)) {
                    const quint64 doubled = size << 1;
                    if (doubled > remaining || doubled > alignment)
                        break;
                    size = doubled;
                }

                int log = 0;
                for (quint64 probe = size; probe > 1; probe >>= 1)
                    ++log;
                out.append({ static_cast<quint32>(start), 32 - log });
                start += size;
            }
        }

        QStringList collapseIpv4Cidrs(const QStringList &cidrs)
        {
            struct Range
            {
                quint64 start = 0;
                quint64 end = 0;
            };

            QVector<Ipv4Prefix> prefixes;
            prefixes.reserve(cidrs.size());
            for (const QString &cidr : cidrs) {
                quint32 network = 0;
                int length = 0;
                if (!parseCidr(cidr, network, length))
                    continue;
                prefixes.append({ network, length });
            }
            if (prefixes.isEmpty())
                return {};

            std::sort(prefixes.begin(), prefixes.end(), [](const Ipv4Prefix &left, const Ipv4Prefix &right) {
                if (left.network != right.network)
                    return left.network < right.network;
                return left.length < right.length;
            });

            QVector<Range> ranges;
            ranges.reserve(prefixes.size());
            for (const Ipv4Prefix &prefix : prefixes) {
                const quint64 size = 1ull << (32 - prefix.length);
                const quint64 start = prefix.network;
                const quint64 end = start + size - 1;
                if (ranges.isEmpty() || start > ranges.last().end + 1)
                    ranges.append({ start, end });
                else if (end > ranges.last().end)
                    ranges.last().end = end;
            }

            QVector<Ipv4Prefix> collapsed;
            collapsed.reserve(prefixes.size());
            for (const Range &range : ranges)
                appendCanonical(collapsed, range.start, range.end + 1);

            QStringList result;
            result.reserve(collapsed.size());
            for (const Ipv4Prefix &prefix : collapsed)
                result.append(formatCidr(prefix.network, prefix.length));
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
            QSet<QString> seen(base.cbegin(), base.cend());
            result.reserve(base.size() + extra.size());
            for (const QString &value : extra) {
                if (seen.contains(value))
                    continue;
                seen.insert(value);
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
                    result.append(cidr);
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
        const QStringList cidrs = collapseIpv4Cidrs(RuTrafficCatalog::cidrs());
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

    bool ruBypassNeedsConnectedRouteRewrite(bool tunnelOwnsExclusionRoutes)
    {
        return !tunnelOwnsExclusionRoutes;
    }

}
