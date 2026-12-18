package org.amnezia.vpn.util.net

object AndroidRouteBudget {
    const val maxLegacyIncludeRoutes = 4096

    fun legacyExpansionFits(routeCount: Int): Boolean = routeCount in 0..maxLegacyIncludeRoutes
}
