#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
// _WIN32, not Q_OS_WIN: Qt defines Q_OS_WIN, and these headers must come first.
// winsock2 before iphlpapi: iphlpapi pulls in windows.h, which includes winsock.h if it comes first.
// clang-format off
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <iphlpapi.h>
// clang-format on
#endif

#include "appconnections.h"

#include <vector>

#include <QFileInfo>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStringList>
#include <QVector>

namespace
{

    QString unsupportedSnapshot(const QString &platform, const QString &limitation)
    {
        QJsonObject root;
        root.insert(QStringLiteral("supported"), false);
        root.insert(QStringLiteral("platform"), platform);
        root.insert(QStringLiteral("limitation"), limitation);
        root.insert(QStringLiteral("connections"), QJsonArray());
        return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
    }

#ifdef Q_OS_WIN

    void ensureWinsock()
    {
        static bool started = false;
        if (started)
            return;
        WSADATA data;
        WSAStartup(MAKEWORD(2, 2), &data);
        started = true;
    }

    QString ipv4String(DWORD address)
    {
        IN_ADDR in;
        in.S_un.S_addr = address;
        char buffer[INET_ADDRSTRLEN] = {};
        if (!inet_ntop(AF_INET, &in, buffer, sizeof(buffer)))
            return {};
        return QString::fromLatin1(buffer);
    }

    QString ipv6String(const UCHAR address[16])
    {
        char buffer[INET6_ADDRSTRLEN] = {};
        if (!inet_ntop(AF_INET6, address, buffer, sizeof(buffer)))
            return {};
        return QString::fromLatin1(buffer);
    }

    QString sockaddrString(const SOCKET_ADDRESS &address)
    {
        if (!address.lpSockaddr)
            return {};
        if (address.lpSockaddr->sa_family == AF_INET) {
            const auto *in = reinterpret_cast<const sockaddr_in *>(address.lpSockaddr);
            return ipv4String(in->sin_addr.S_un.S_addr);
        }
        if (address.lpSockaddr->sa_family == AF_INET6) {
            const auto *in6 = reinterpret_cast<const sockaddr_in6 *>(address.lpSockaddr);
            return ipv6String(reinterpret_cast<const UCHAR *>(&in6->sin6_addr));
        }
        return {};
    }

    bool isVpnAdapter(const QString &name, const QString &description)
    {
        const QString text = (name + QLatin1Char(' ') + description).toLower();
        static const QStringList markers = {
            QStringLiteral("freeon"),  QStringLiteral("amnezia"), QStringLiteral("wintun"), QStringLiteral("wireguard"),
            QStringLiteral("openvpn"), QStringLiteral("ovpn"),    QStringLiteral("tun2"),
        };
        for (const QString &marker : markers) {
            if (text.contains(marker))
                return true;
        }
        return false;
    }

    QSet<QString> tunnelAddresses()
    {
        QSet<QString> addresses;
        ULONG size = 16 * 1024;
        std::vector<unsigned char> buffer(size);
        auto *head = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());
        const ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
        ULONG code = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, head, &size);
        if (code == ERROR_BUFFER_OVERFLOW) {
            buffer.resize(size);
            head = reinterpret_cast<IP_ADAPTER_ADDRESSES *>(buffer.data());
            code = GetAdaptersAddresses(AF_UNSPEC, flags, nullptr, head, &size);
        }
        if (code != NO_ERROR)
            return addresses;

        for (auto *adapter = head; adapter; adapter = adapter->Next) {
            if (adapter->OperStatus != IfOperStatusUp)
                continue;
            if (adapter->IfType == IF_TYPE_SOFTWARE_LOOPBACK)
                continue;
            const QString name = adapter->FriendlyName ? QString::fromWCharArray(adapter->FriendlyName) : QString();
            const QString description = adapter->Description ? QString::fromWCharArray(adapter->Description) : QString();
            if (!isVpnAdapter(name, description))
                continue;
            for (auto *unicast = adapter->FirstUnicastAddress; unicast; unicast = unicast->Next) {
                const QString ip = sockaddrString(unicast->Address).toLower();
                if (!ip.isEmpty() && ip != QLatin1String("0.0.0.0") && ip != QLatin1String("::"))
                    addresses.insert(ip);
            }
        }
        return addresses;
    }

    QString imageForPid(DWORD pid, QHash<DWORD, QString> *cache)
    {
        if (cache->contains(pid))
            return cache->value(pid);
        QString path;
        HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (process) {
            WCHAR buffer[32768];
            DWORD size = static_cast<DWORD>(sizeof(buffer) / sizeof(buffer[0]));
            if (QueryFullProcessImageNameW(process, 0, buffer, &size))
                path = QString::fromWCharArray(buffer, static_cast<int>(size));
            CloseHandle(process);
        }
        cache->insert(pid, path);
        return path;
    }

    bool skipImage(const QString &path)
    {
        const QString name = QFileInfo(path).fileName().toLower();
        return name.isEmpty() || name == QLatin1String("freeonvpn.exe") || name == QLatin1String("freeonvpn-service.exe")
                || name == QLatin1String("amneziavpn.exe") || name == QLatin1String("amneziavpn-service.exe");
    }

    bool ignoredAddress(const QString &ip)
    {
        const QString value = ip.toLower();
        return value.isEmpty() || value == QLatin1String("0.0.0.0") || value == QLatin1String("127.0.0.1")
                || value == QLatin1String("::") || value == QLatin1String("::1");
    }

    struct Flow
    {
        QString appId;
        QString appName;
        QString destination;
        bool viaTunnel = false;
        QString proto;
    };

    void appendFlow(QVector<Flow> *flows, QSet<QString> *seen, const Flow &flow)
    {
        if (flows->size() >= 400)
            return;
        const QString key = flow.appId.toLower() + QLatin1Char('|') + flow.destination.toLower() + QLatin1Char('|')
                + flow.proto + QLatin1Char('|') + (flow.viaTunnel ? QLatin1Char('1') : QLatin1Char('0'));
        if (seen->contains(key))
            return;
        seen->insert(key);
        flows->append(flow);
    }

    bool readTcp(QVector<Flow> *flows, QSet<QString> *seen, const QSet<QString> &tunnelIps,
                 QHash<DWORD, QString> *images, ULONG family)
    {
        DWORD size = 0;
        DWORD code = GetExtendedTcpTable(nullptr, &size, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0);
        if (code == NO_ERROR)
            return true;
        if (code != ERROR_INSUFFICIENT_BUFFER || size == 0)
            return false;
        std::vector<unsigned char> buffer(size);
        code = GetExtendedTcpTable(buffer.data(), &size, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0);
        if (code == ERROR_INSUFFICIENT_BUFFER) {
            buffer.resize(size);
            code = GetExtendedTcpTable(buffer.data(), &size, FALSE, family, TCP_TABLE_OWNER_PID_ALL, 0);
        }
        if (code != NO_ERROR)
            return false;

        auto consider = [&](DWORD state, const QString &local, const QString &remote, DWORD pid) {
            if (state != MIB_TCP_STATE_ESTAB && state != MIB_TCP_STATE_SYN_SENT && state != MIB_TCP_STATE_SYN_RCVD)
                return;
            if (ignoredAddress(local) || ignoredAddress(remote))
                return;
            const QString path = imageForPid(pid, images);
            if (skipImage(path))
                return;
            Flow flow;
            flow.appId = path;
            flow.appName = QFileInfo(path).fileName();
            flow.destination = remote;
            flow.viaTunnel = tunnelIps.contains(local.toLower());
            flow.proto = QStringLiteral("tcp");
            appendFlow(flows, seen, flow);
        };

        if (family == AF_INET) {
            const auto *table = reinterpret_cast<const MIB_TCPTABLE_OWNER_PID *>(buffer.data());
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                const MIB_TCPROW_OWNER_PID &row = table->table[i];
                consider(row.dwState, ipv4String(row.dwLocalAddr), ipv4String(row.dwRemoteAddr), row.dwOwningPid);
            }
        } else {
            const auto *table = reinterpret_cast<const MIB_TCP6TABLE_OWNER_PID *>(buffer.data());
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                const MIB_TCP6ROW_OWNER_PID &row = table->table[i];
                consider(row.dwState, ipv6String(row.ucLocalAddr), ipv6String(row.ucRemoteAddr), row.dwOwningPid);
            }
        }
        return true;
    }

    bool readUdp(QVector<Flow> *flows, QSet<QString> *seen, const QSet<QString> &tunnelIps,
                 QHash<DWORD, QString> *images, ULONG family)
    {
        DWORD size = 0;
        DWORD code = GetExtendedUdpTable(nullptr, &size, FALSE, family, UDP_TABLE_OWNER_PID, 0);
        if (code == NO_ERROR)
            return true;
        if (code != ERROR_INSUFFICIENT_BUFFER || size == 0)
            return false;
        std::vector<unsigned char> buffer(size);
        code = GetExtendedUdpTable(buffer.data(), &size, FALSE, family, UDP_TABLE_OWNER_PID, 0);
        if (code == ERROR_INSUFFICIENT_BUFFER) {
            buffer.resize(size);
            code = GetExtendedUdpTable(buffer.data(), &size, FALSE, family, UDP_TABLE_OWNER_PID, 0);
        }
        if (code != NO_ERROR)
            return false;

        auto consider = [&](const QString &local, DWORD pid) {
            if (ignoredAddress(local) || !tunnelIps.contains(local.toLower()))
                return;
            const QString path = imageForPid(pid, images);
            if (skipImage(path))
                return;
            Flow flow;
            flow.appId = path;
            flow.appName = QFileInfo(path).fileName();
            flow.viaTunnel = true;
            flow.proto = QStringLiteral("udp");
            appendFlow(flows, seen, flow);
        };

        if (family == AF_INET) {
            const auto *table = reinterpret_cast<const MIB_UDPTABLE_OWNER_PID *>(buffer.data());
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                const MIB_UDPROW_OWNER_PID &row = table->table[i];
                consider(ipv4String(row.dwLocalAddr), row.dwOwningPid);
            }
        } else {
            const auto *table = reinterpret_cast<const MIB_UDP6TABLE_OWNER_PID *>(buffer.data());
            for (DWORD i = 0; i < table->dwNumEntries; ++i) {
                const MIB_UDP6ROW_OWNER_PID &row = table->table[i];
                consider(ipv6String(row.ucLocalAddr), row.dwOwningPid);
            }
        }
        return true;
    }

#endif

}

QString collectAppConnectionSnapshot()
{
#ifdef Q_OS_WIN
    ensureWinsock();
    const QSet<QString> tunnelIps = tunnelAddresses();
    QHash<DWORD, QString> images;
    QVector<Flow> flows;
    QSet<QString> seen;
    const bool tcp4 = readTcp(&flows, &seen, tunnelIps, &images, AF_INET);
    const bool tcp6 = readTcp(&flows, &seen, tunnelIps, &images, AF_INET6);
    const bool udp4 = readUdp(&flows, &seen, tunnelIps, &images, AF_INET);
    const bool udp6 = readUdp(&flows, &seen, tunnelIps, &images, AF_INET6);
    if (!tcp4 && !tcp6 && !udp4 && !udp6)
        return unsupportedSnapshot(QStringLiteral("windows"), QStringLiteral("windows-tables"));

    QJsonArray connections;
    for (const Flow &flow : flows) {
        QJsonObject object;
        object.insert(QStringLiteral("appId"), flow.appId);
        object.insert(QStringLiteral("appName"), flow.appName);
        object.insert(QStringLiteral("destination"), flow.destination);
        object.insert(QStringLiteral("viaTunnel"), flow.viaTunnel);
        object.insert(QStringLiteral("proto"), flow.proto);
        connections.append(object);
    }
    QJsonObject root;
    root.insert(QStringLiteral("supported"), true);
    root.insert(QStringLiteral("platform"), QStringLiteral("windows"));
    root.insert(QStringLiteral("connections"), connections);
    return QString::fromUtf8(QJsonDocument(root).toJson(QJsonDocument::Compact));
#elif defined(Q_OS_MACOS)
    return unsupportedSnapshot(QStringLiteral("macos"), QStringLiteral("desktop"));
#elif defined(Q_OS_LINUX)
    return unsupportedSnapshot(QStringLiteral("linux"), QStringLiteral("desktop"));
#else
    return unsupportedSnapshot(QStringLiteral("desktop"), QStringLiteral("desktop"));
#endif
}
