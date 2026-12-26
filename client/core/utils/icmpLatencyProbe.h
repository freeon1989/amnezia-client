#ifndef ICMPLATENCYPROBE_H
#define ICMPLATENCYPROBE_H

#include <QString>

int measureIcmpLatencyMs(const QString &host, int timeoutMs);

#endif
