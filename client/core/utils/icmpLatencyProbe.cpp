#if defined(_WIN32)
    #ifndef WIN32_LEAN_AND_MEAN
        #define WIN32_LEAN_AND_MEAN
    #endif
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    // winsock2.h must be included before windows.h and iphlpapi.h.
    // clang-format off
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #include <windows.h>
    #include <iphlpapi.h>
    #include <icmpapi.h>
// clang-format on
#endif

#include "icmpLatencyProbe.h"

#ifdef Q_OS_WIN
    #include <cstring>

    #include <QByteArray>
    #include <QHostAddress>
    #include <QHostInfo>
#elif !defined(Q_OS_IOS)
    #include <QProcess>
    #include <QProcessEnvironment>
    #include <QRegularExpression>
    #include <QtGlobal>
#endif

#ifdef Q_OS_WIN
namespace
{
    QHostAddress resolveHost(const QString &host)
    {
        QHostAddress address(host);
        if (!address.isNull()) {
            return address;
        }

        const QHostInfo info = QHostInfo::fromName(host);
        const auto addresses = info.addresses();
        for (const QHostAddress &candidate : addresses) {
            if (candidate.protocol() == QAbstractSocket::IPv4Protocol) {
                return candidate;
            }
        }
        if (!addresses.isEmpty()) {
            return addresses.first();
        }
        return {};
    }

    int measureWindowsIcmpLatencyMs(const QHostAddress &address, const int timeoutMs)
    {
        if (address.protocol() == QAbstractSocket::IPv4Protocol) {
            const HANDLE icmp = IcmpCreateFile();
            if (icmp == INVALID_HANDLE_VALUE) {
                return -1;
            }

            char sendData[8] = {};
            QByteArray replyBuffer(sizeof(ICMP_ECHO_REPLY) + sizeof(sendData) + 8, 0);
            const IPAddr destination = htonl(address.toIPv4Address());
            const DWORD replies = IcmpSendEcho(icmp, destination, sendData, sizeof(sendData), nullptr, replyBuffer.data(),
                                               static_cast<DWORD>(replyBuffer.size()), static_cast<DWORD>(timeoutMs));
            IcmpCloseHandle(icmp);
            if (replies == 0) {
                return -1;
            }
            const auto *reply = reinterpret_cast<const ICMP_ECHO_REPLY *>(replyBuffer.constData());
            if (reply->Status != IP_SUCCESS) {
                return -1;
            }
            return static_cast<int>(reply->RoundTripTime);
        }

        if (address.protocol() != QAbstractSocket::IPv6Protocol) {
            return -1;
        }

        const HANDLE icmp = Icmp6CreateFile();
        if (icmp == INVALID_HANDLE_VALUE) {
            return -1;
        }

        sockaddr_in6 source {};
        source.sin6_family = AF_INET6;
        sockaddr_in6 destination {};
        destination.sin6_family = AF_INET6;
        const Q_IPV6ADDR ipv6 = address.toIPv6Address();
        memcpy(destination.sin6_addr.s6_addr, ipv6.c, sizeof(ipv6.c));

        char sendData[8] = {};
        QByteArray replyBuffer(sizeof(ICMPV6_ECHO_REPLY) + sizeof(sendData) + 8, 0);
        const DWORD replies = Icmp6SendEcho2(icmp, nullptr, nullptr, nullptr, &source, &destination, sendData,
                                             sizeof(sendData), nullptr, replyBuffer.data(),
                                             static_cast<DWORD>(replyBuffer.size()), static_cast<DWORD>(timeoutMs));
        IcmpCloseHandle(icmp);
        if (replies == 0) {
            return -1;
        }
        const auto *reply = reinterpret_cast<const ICMPV6_ECHO_REPLY *>(replyBuffer.constData());
        if (reply->Status != IP_SUCCESS) {
            return -1;
        }
        return static_cast<int>(reply->RoundTripTime);
    }
}
#elif !defined(Q_OS_IOS)
namespace
{
    int parsePingOutputMs(const QByteArray &output)
    {
        static const QRegularExpression timePattern(QStringLiteral("time[=<]([0-9]*\\.?[0-9]+)"));
        const QRegularExpressionMatch match = timePattern.match(QString::fromLocal8Bit(output));
        if (!match.hasMatch()) {
            return -1;
        }
        bool ok = false;
        const double pingMs = match.captured(1).toDouble(&ok);
        if (!ok || pingMs < 0) {
            return -1;
        }
        return qMax(0, qRound(pingMs));
    }

    int measurePingCommandLatencyMs(const QString &host, const int timeoutMs)
    {
        if (host.startsWith(QLatin1Char('-'))) {
            return -1;
        }

        QProcess process;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        environment.insert(QStringLiteral("LC_ALL"), QStringLiteral("C"));
        environment.insert(QStringLiteral("LANG"), QStringLiteral("C"));
        process.setProcessEnvironment(environment);

        QStringList arguments;
        arguments << QStringLiteral("-c") << QStringLiteral("1");
    #if defined(Q_OS_MACOS)
        arguments << QStringLiteral("-W") << QString::number(timeoutMs);
    #else
        arguments << QStringLiteral("-W") << QString::number(qMax(1, (timeoutMs + 999) / 1000));
    #endif
        arguments << host;

        process.start(QStringLiteral("ping"), arguments);
        if (!process.waitForStarted(timeoutMs) || !process.waitForFinished(timeoutMs + 500)) {
            process.kill();
            process.waitForFinished(200);
            return -1;
        }
        if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
            return -1;
        }
        return parsePingOutputMs(process.readAllStandardOutput());
    }
}
#endif

int measureIcmpLatencyMs(const QString &host, const int timeoutMs)
{
    if (host.trimmed().isEmpty() || timeoutMs <= 0) {
        return -1;
    }

#ifdef Q_OS_WIN
    const QHostAddress address = resolveHost(host.trimmed());
    if (address.isNull()) {
        return -1;
    }
    return measureWindowsIcmpLatencyMs(address, timeoutMs);
#elif defined(Q_OS_IOS)
    return -1;
#else
    return measurePingCommandLatencyMs(host.trimmed(), timeoutMs);
#endif
}
