#include "monitorSshParser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <QRegularExpression>
#include <QStringList>

namespace amnezia::monitor
{

    namespace
    {

        QString trimNumber(QString text)
        {
            if (text.contains(QLatin1Char('.'))) {
                while (text.endsWith(QLatin1Char('0')))
                    text.chop(1);
                if (text.endsWith(QLatin1Char('.')))
                    text.chop(1);
            }
            return text;
        }

        bool parseCpuLine(const QString &line, MonitorCpuSample *sample)
        {
            const QStringList parts = line.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (parts.size() < 5 || parts.first() != QLatin1String("cpu"))
                return false;

            qint64 values[8] = {};
            const int count = qMin(8, parts.size() - 1);
            for (int i = 0; i < count; ++i) {
                bool ok = false;
                values[i] = parts.at(i + 1).toLongLong(&ok);
                if (!ok)
                    return false;
            }

            qint64 total = 0;
            for (int i = 0; i < count; ++i)
                total += values[i];
            const qint64 idle = values[3] + (count > 4 ? values[4] : 0);
            sample->busy = total - idle;
            sample->total = total;
            return sample->total > 0;
        }

    }

    QVector<MonitorCpuSample> parseProcStatSamples(const QString &text)
    {
        QVector<MonitorCpuSample> samples;
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            MonitorCpuSample sample;
            if (parseCpuLine(line.trimmed(), &sample))
                samples.append(sample);
        }
        return samples;
    }

    double cpuPercentFromSamples(const QVector<MonitorCpuSample> &samples)
    {
        if (samples.size() < 2)
            return -1;
        const MonitorCpuSample &prev = samples.first();
        const MonitorCpuSample &cur = samples.last();
        const qint64 totalDelta = cur.total - prev.total;
        if (totalDelta <= 0)
            return -1;
        const double percent = double(cur.busy - prev.busy) * 100.0 / double(totalDelta);
        if (percent < 0)
            return 0;
        if (percent > 100)
            return 100;
        return percent;
    }

    double parseMemPercent(const QString &text)
    {
        qint64 totalKb = -1;
        qint64 availableKb = -1;
        qint64 freeKb = -1;
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            const QString trimmed = line.trimmed();
            if (trimmed.startsWith(QLatin1String("MemTotal:")))
                totalKb = trimmed.section(QRegularExpression(QStringLiteral("\\s+")), 1, 1).toLongLong();
            else if (trimmed.startsWith(QLatin1String("MemAvailable:")))
                availableKb = trimmed.section(QRegularExpression(QStringLiteral("\\s+")), 1, 1).toLongLong();
            else if (trimmed.startsWith(QLatin1String("MemFree:")))
                freeKb = trimmed.section(QRegularExpression(QStringLiteral("\\s+")), 1, 1).toLongLong();
        }
        if (totalKb <= 0)
            return -1;
        const qint64 unusedKb = availableKb >= 0 ? availableKb : freeKb;
        if (unusedKb < 0)
            return -1;
        const qint64 usedKb = qMax<qint64>(0, totalKb - unusedKb);
        return double(usedKb) * 100.0 / double(totalKb);
    }

    qint64 parseUptimeSeconds(const QString &text)
    {
        const QString first = text.trimmed().section(QRegularExpression(QStringLiteral("\\s+")), 0, 0);
        bool ok = false;
        const double seconds = first.toDouble(&ok);
        if (!ok || seconds < 0)
            return -1;
        return qint64(seconds);
    }

    QHash<QString, MonitorNetCounters> parseNetDev(const QString &text)
    {
        QHash<QString, MonitorNetCounters> counters;
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            const int colon = line.indexOf(QLatin1Char(':'));
            if (colon <= 0)
                continue;
            const QString iface = line.left(colon).trimmed();
            if (iface == QLatin1String("lo") || iface.startsWith(QLatin1String("veth")))
                continue;
            const QStringList fields =
                    line.mid(colon + 1).split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
            if (fields.size() < 9)
                continue;
            bool rxOk = false;
            bool txOk = false;
            MonitorNetCounters value;
            value.rxBytes = fields.at(0).toLongLong(&rxOk);
            value.txBytes = fields.at(8).toLongLong(&txOk);
            if (rxOk && txOk)
                counters.insert(iface, value);
        }
        return counters;
    }

    bool netRates(const QHash<QString, MonitorNetCounters> &previous, const QHash<QString, MonitorNetCounters> &current,
                  double elapsedSec, double *rxBytesPerSec, double *txBytesPerSec)
    {
        if (previous.isEmpty() || elapsedSec <= 0)
            return false;
        qint64 rx = 0;
        qint64 tx = 0;
        for (auto it = current.constBegin(); it != current.constEnd(); ++it) {
            if (!previous.contains(it.key()))
                continue;
            const MonitorNetCounters &before = previous.value(it.key());
            rx += qMax<qint64>(0, it.value().rxBytes - before.rxBytes);
            tx += qMax<qint64>(0, it.value().txBytes - before.txBytes);
        }
        *rxBytesPerSec = double(rx) / elapsedSec;
        *txBytesPerSec = double(tx) / elapsedSec;
        return true;
    }

    QVector<MonitorWgPeer> parseWgDump(const QString &text)
    {
        QVector<MonitorWgPeer> peers;
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            const QStringList fields = line.split(QLatin1Char('\t'));
            if (fields.size() != 9)
                continue;
            bool handshakeOk = false;
            bool rxOk = false;
            bool txOk = false;
            MonitorWgPeer peer;
            peer.publicKey = fields.at(1).trimmed();
            peer.endpoint = fields.at(3).trimmed();
            if (peer.endpoint == QLatin1String("(none)"))
                peer.endpoint.clear();
            peer.allowedIps = fields.at(4).trimmed();
            peer.handshakeSec = fields.at(5).toLongLong(&handshakeOk);
            peer.rxBytes = fields.at(6).toLongLong(&rxOk);
            peer.txBytes = fields.at(7).toLongLong(&txOk);
            if (!handshakeOk || !rxOk || !txOk || peer.publicKey.isEmpty())
                continue;
            peers.append(peer);
        }
        return peers;
    }

    QHash<QString, QString> parseClientsTable(const QByteArray &body)
    {
        QHash<QString, QString> names;
        const QJsonDocument document = QJsonDocument::fromJson(body);
        if (document.isArray()) {
            const QJsonArray array = document.array();
            for (const QJsonValue &value : array) {
                const QJsonObject object = value.toObject();
                const QString clientId = object.value(QLatin1String("clientId")).toString().trimmed();
                const QString name = object.value(QLatin1String("userData"))
                                             .toObject()
                                             .value(QLatin1String("clientName"))
                                             .toString()
                                             .trimmed();
                if (!clientId.isEmpty() && !name.isEmpty())
                    names.insert(clientId, name);
            }
            return names;
        }
        if (!document.isObject())
            return names;
        const QJsonObject object = document.object();
        for (auto it = object.constBegin(); it != object.constEnd(); ++it) {
            const QString name = it.value().toObject().value(QLatin1String("clientName")).toString().trimmed();
            if (!it.key().isEmpty() && !name.isEmpty())
                names.insert(it.key(), name);
        }
        return names;
    }

    QString formatUptime(qint64 seconds, const QString &language)
    {
        if (seconds < 0)
            return {};
        const bool russian = language.startsWith(QLatin1String("ru"), Qt::CaseInsensitive);
        const qint64 days = seconds / 86400;
        const qint64 hours = (seconds % 86400) / 3600;
        const qint64 minutes = (seconds % 3600) / 60;
        if (days > 0) {
            return russian ? QStringLiteral("%1 д %2 ч").arg(days).arg(hours)
                           : QStringLiteral("%1 d %2 h").arg(days).arg(hours);
        }
        if (hours > 0) {
            return russian ? QStringLiteral("%1 ч %2 мин").arg(hours).arg(minutes)
                           : QStringLiteral("%1 h %2 min").arg(hours).arg(minutes);
        }
        return russian ? QStringLiteral("%1 мин").arg(minutes) : QStringLiteral("%1 min").arg(minutes);
    }

    QString formatBitrate(double bytesPerSec)
    {
        if (bytesPerSec < 0)
            return {};
        const double bits = bytesPerSec * 8.0;
        if (bits < 1000.0)
            return QString::number(qRound(bits)) + QStringLiteral(" bit/s");
        if (bits < 1000.0 * 1000.0)
            return trimNumber(QString::number(bits / 1000.0, 'f', 1)) + QStringLiteral(" Kbit/s");
        return trimNumber(QString::number(bits / (1000.0 * 1000.0), 'f', 1)) + QStringLiteral(" Mbit/s");
    }

}
