#ifndef TCPLATENCYPROBE_H
#define TCPLATENCYPROBE_H

#include <QString>

int measureTcpLatencyMs(const QString &host, int port, int timeoutMs);

#endif
