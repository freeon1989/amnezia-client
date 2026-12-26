#ifndef WINDOWSSIDEBYSIDENAMES_H
#define WINDOWSSIDEBYSIDENAMES_H

namespace windows_side_by_side
{

    inline constexpr char kProductName[] = "FreeonVPN";
    inline constexpr char kServiceName[] = "FreeonVPN-service";
    inline constexpr char kSplitTunnelServiceName[] = "FreeonVPNSplitTunnel";
    inline constexpr char kSplitTunnelDisplayName[] = "FreeonVPN Split Tunnel Service";
    inline constexpr char kTunnelServiceName[] = "AmneziaWGTunnel$FreeonVPN";
    inline constexpr char kInterfaceName[] = "FreeonVPN";
    inline constexpr char kIpcUrl[] = "local:FreeonVPNService";
    inline constexpr char kInstanceServerName[] = "FreeonVPNInstance";
    inline constexpr char kTunnelPipe[] = "\\\\.\\pipe\\ProtectedPrefix\\Administrators\\AmneziaWG\\FreeonVPN";
    inline constexpr char kDaemonPipe[] = "\\\\.\\pipe\\FreeonVPN";
    inline constexpr char kForeignDaemonPipe[] = "\\\\.\\pipe\\amneziavpn";

    inline constexpr char kForeignProductName[] = "AmneziaVPN";
    inline constexpr char kForeignServiceName[] = "AmneziaVPN-service";
    inline constexpr char kForeignSplitTunnelServiceName[] = "AmneziaVPNSplitTunnel";
    inline constexpr char kForeignTunnelServiceName[] = "AmneziaWGTunnel$AmneziaVPN";
    inline constexpr char kMullvadServiceName[] = "MullvadVPN";
    inline constexpr char kMullvadSplitTunnelServiceName[] = "mullvad-split-tunnel";

    inline constexpr char kSharedSplitTunnelDevice[] = "MULLVADSPLITTUNNEL";
    inline constexpr char kSharedSplitTunnelDriverFile[] = "mullvad-split-tunnel.sys";

    inline bool splitTunnelDeviceBlockedByForeignOwner(bool devicePresent, bool ourServiceInstalled,
                                                       bool foreignSplitTunnelRunning, bool mullvadPresent)
    {
        if (mullvadPresent)
            return true;
        if (!devicePresent)
            return false;
        if (foreignSplitTunnelRunning)
            return true;
        return !ourServiceInstalled;
    }

}

#endif
