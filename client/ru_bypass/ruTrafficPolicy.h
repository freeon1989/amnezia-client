#ifndef RUTRAFFICPOLICY_H
#define RUTRAFFICPOLICY_H

#include <QString>
#include <QStringList>

#include "ruTrafficMode.h"

namespace amnezia::ru_bypass
{

    struct RuSplitTunnelRequest
    {
        RuTrafficMode mode = RuTrafficMode::Bypass;
        int routeMode = 0;
        QStringList sites;
        int appsRouteMode = 0;
        QStringList apps;
        bool allowSiteSplit = true;
        bool mergeAndroidPackages = false;
        bool excludeCidrsWhenStrict = true;
        QString vpnEndpoint;
    };

    struct RuSplitTunnelResult
    {
        int routeMode = 0;
        QStringList sites;
        int appsRouteMode = 0;
        QStringList apps;
        QStringList bypassCidrs;
        QStringList blockCidrs;
    };

    bool cidrContains(const QString &cidr, const QString &address);
    QStringList strictBlockCidrs(const QString &vpnEndpoint = QString());
    RuSplitTunnelResult applyRuTraffic(const RuSplitTunnelRequest &request);
    bool ruBypassNeedsConnectedRouteRewrite(bool tunnelOwnsExclusionRoutes);

}

#endif
