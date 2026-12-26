#include "endpointLatencyProbe.h"

#include "core/utils/icmpLatencyProbe.h"
#include "core/utils/tcpLatencyProbe.h"

int measureEndpointLatencyMs(const QString &host, const int port, const int timeoutMs)
{
    if (host.trimmed().isEmpty() || port <= 0 || port > 65535 || timeoutMs <= 0) {
        return -1;
    }

    const int icmpMs = measureIcmpLatencyMs(host, timeoutMs);
    if (icmpMs >= 0) {
        return icmpMs;
    }
    return measureTcpLatencyMs(host, port, timeoutMs);
}
