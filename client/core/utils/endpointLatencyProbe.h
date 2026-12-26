#ifndef ENDPOINTLATENCYPROBE_H
#define ENDPOINTLATENCYPROBE_H

#include <QString>

int measureEndpointLatencyMs(const QString &host, int port, int timeoutMs);

#endif
