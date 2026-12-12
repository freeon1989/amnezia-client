#include "monitorResponseParser.h"

#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>

namespace amnezia::monitor
{

    namespace
    {

        QByteArray normalized(QByteArray body)
        {
            if (body.startsWith("\xEF\xBB\xBF"))
                body.remove(0, 3);
            return body.trimmed();
        }

        QJsonDocument readJson(const QByteArray &body, bool *ok)
        {
            const QByteArray data = normalized(body);
            if (data.isEmpty()) {
                *ok = false;
                return {};
            }
            QJsonParseError error;
            const QJsonDocument document = QJsonDocument::fromJson(data, &error);
            *ok = error.error == QJsonParseError::NoError && !document.isNull();
            return *ok ? document : QJsonDocument();
        }

        bool readDouble(const QJsonValue &value, double *out)
        {
            if (value.isDouble()) {
                *out = value.toDouble();
                return true;
            }
            if (value.isBool()) {
                *out = value.toBool() ? 1.0 : 0.0;
                return true;
            }
            if (value.isString()) {
                bool ok = false;
                const double number = value.toString().trimmed().toDouble(&ok);
                if (ok) {
                    *out = number;
                    return true;
                }
            }
            return false;
        }

        bool firstDouble(const QJsonObject &object, std::initializer_list<QLatin1String> keys, double *out)
        {
            for (const QLatin1String key : keys) {
                if (!object.contains(key))
                    continue;
                if (readDouble(object.value(key), out))
                    return true;
            }
            return false;
        }

        QString jsonText(const QJsonValue &value)
        {
            if (value.isString())
                return value.toString().trimmed();
            if (value.isDouble()) {
                const double number = value.toDouble();
                if (qFuzzyCompare(number + 1.0, qRound(number) + 1.0))
                    return QString::number(qint64(qRound(number)));
                return QString::number(number);
            }
            return {};
        }

        QString firstString(const QJsonObject &object, std::initializer_list<QLatin1String> keys)
        {
            for (const QLatin1String key : keys) {
                const QString value = jsonText(object.value(key));
                if (!value.isEmpty())
                    return value;
            }
            return {};
        }

        QJsonArray firstArray(const QJsonObject &object, std::initializer_list<QLatin1String> keys)
        {
            for (const QLatin1String key : keys) {
                if (object.value(key).isArray())
                    return object.value(key).toArray();
            }
            return {};
        }

        QString themeCodeOf(const QJsonObject &object)
        {
            const auto normalize = [](const QString &raw) {
                const QString code = raw.trimmed().toLower();
                if (code.size() == 2 && code.at(0).isLetter() && code.at(1).isLetter())
                    return code;
                return QString();
            };

            const QString direct = normalize(object.value(QLatin1String("theme_override")).toString());
            if (!direct.isEmpty())
                return direct;

            const QJsonObject appearance = object.value(QLatin1String("appearance")).toObject();
            const QString fromAppearance = normalize(appearance.value(QLatin1String("theme_override")).toString());
            if (!fromAppearance.isEmpty())
                return fromAppearance;

            const QJsonObject theme = object.value(QLatin1String("theme")).toObject();
            const QString fromTheme = normalize(firstString(theme, { QLatin1String("country"), QLatin1String("key") }));
            if (!fromTheme.isEmpty())
                return fromTheme;

            const QString pinned = normalize(firstString(object, { QLatin1String("country"), QLatin1String("pinned") }));
            if (!pinned.isEmpty() && !object.contains(QLatin1String("host")) && !object.contains(QLatin1String("tcp_ms")))
                return pinned;
            if (object.contains(QLatin1String("theme_override")) || object.contains(QLatin1String("pinned")))
                return pinned;
            return {};
        }

        QString blockVerdictOf(const QJsonObject &object)
        {
            const QJsonValue block = object.value(QLatin1String("block"));
            if (block.isObject())
                return block.toObject().value(QLatin1String("verdict")).toString().trimmed().toLower();
            if (block.isString())
                return block.toString().trimmed().toLower();
            return object.value(QLatin1String("verdict")).toString().trimmed().toLower();
        }

        bool isBlockAlert(const QJsonObject &object)
        {
            if (object.value(QLatin1String("dpi")).toBool() || object.value(QLatin1String("blocked")).toBool()
                || object.value(QLatin1String("block_alert")).toBool())
                return true;
            const QString verdict = blockVerdictOf(object);
            return verdict == QLatin1String("blocked_ru") || verdict == QLatin1String("blocked")
                    || verdict == QLatin1String("dpi") || verdict == QLatin1String("down");
        }

        bool serverStatusWord(const QString &status)
        {
            return status == QLatin1String("up") || status == QLatin1String("down") || status == QLatin1String("ok")
                    || status == QLatin1String("nodata") || status == QLatin1String("stale")
                    || status == QLatin1String("healthy");
        }

        QJsonObject flattenServer(QJsonObject object)
        {
            const QJsonObject current = object.value(QLatin1String("current")).toObject();
            const QLatin1String keys[] = { QLatin1String("status"), QLatin1String("tcp_ms"), QLatin1String("ping_ms"),
                                           QLatin1String("cpu"),    QLatin1String("mem"),    QLatin1String("error") };
            for (const QLatin1String key : keys) {
                if (!object.contains(key) && current.contains(key))
                    object.insert(key, current.value(key));
            }
            return object;
        }

        bool looksLikeServer(const QJsonObject &object)
        {
            if (object.contains(QLatin1String("tcp_ms")) || object.contains(QLatin1String("ping_ms"))
                || object.contains(QLatin1String("ping")) || object.contains(QLatin1String("latency_ms"))
                || object.contains(QLatin1String("cpu")) || object.contains(QLatin1String("cpu_pct"))
                || object.contains(QLatin1String("mem")) || object.contains(QLatin1String("ram"))
                || object.contains(QLatin1String("peers_online")) || object.contains(QLatin1String("users"))
                || object.contains(QLatin1String("block")) || object.contains(QLatin1String("ssh_ok"))
                || object.contains(QLatin1String("current")))
                return true;
            return serverStatusWord(object.value(QLatin1String("status")).toString().trimmed().toLower());
        }

        bool readOnline(const QJsonObject &object)
        {
            const QJsonValue online = object.value(QLatin1String("online"));
            if (online.isBool())
                return online.toBool();
            if (object.contains(QLatin1String("online")) && online.isDouble())
                return online.toInt() != 0;

            const QString status = object.value(QLatin1String("status")).toString().trimmed().toLower();
            if (status == QLatin1String("up") || status == QLatin1String("ok") || status == QLatin1String("online")
                || status == QLatin1String("healthy"))
                return true;
            if (status == QLatin1String("down") || status == QLatin1String("offline")
                || status == QLatin1String("error") || status == QLatin1String("nodata"))
                return false;
            if (object.contains(QLatin1String("ssh_ok"))) {
                const QJsonValue ssh = object.value(QLatin1String("ssh_ok"));
                if (ssh.isBool())
                    return ssh.toBool();
                return ssh.toInt() != 0;
            }
            return false;
        }

        int readPing(const QJsonObject &object)
        {
            double number = 0;
            if (!firstDouble(object,
                             { QLatin1String("ping_ms"), QLatin1String("tcp_ms"), QLatin1String("ping"),
                               QLatin1String("latency_ms") },
                             &number))
                return -1;
            if (number < 0)
                return -1;
            return qRound(number);
        }

        double readPercent(const QJsonObject &object, std::initializer_list<QLatin1String> keys)
        {
            double number = 0;
            if (!firstDouble(object, keys, &number) || number < 0)
                return -1;
            return number;
        }

        int readCount(const QJsonObject &object, std::initializer_list<QLatin1String> keys)
        {
            double number = 0;
            if (!firstDouble(object, keys, &number) || number < 0)
                return -1;
            return qRound(number);
        }

        qint64 handshakeAge(const QJsonObject &object, qint64 nowSec)
        {
            const QLatin1String ageKeys[] = { QLatin1String("handshake_age"), QLatin1String("handshakeAge"),
                                              QLatin1String("last_handshake_age") };
            for (const QLatin1String key : ageKeys) {
                if (!object.contains(key) || object.value(key).isNull())
                    continue;
                double number = 0;
                if (!readDouble(object.value(key), &number) || number <= 0)
                    return -1;
                return qint64(number);
            }

            const QLatin1String stampKeys[] = { QLatin1String("last_handshake"), QLatin1String("latest_handshake"),
                                                QLatin1String("lastHandshake"), QLatin1String("handshake") };
            for (const QLatin1String key : stampKeys) {
                if (!object.contains(key) || object.value(key).isNull())
                    continue;
                double number = 0;
                if (!readDouble(object.value(key), &number) || number <= 0)
                    return -1;
                if (number > 1000000000.0) {
                    if (nowSec <= 0)
                        return -1;
                    return qMax<qint64>(0, nowSec - qint64(number));
                }
                return qint64(number);
            }
            return -1;
        }

        bool readBytes(const QJsonObject &object, std::initializer_list<QLatin1String> keys, qint64 *out)
        {
            for (const QLatin1String key : keys) {
                if (!object.contains(key) || object.value(key).isNull())
                    continue;
                double number = 0;
                if (!readDouble(object.value(key), &number) || number < 0)
                    return false;
                *out = qint64(number);
                return true;
            }
            return false;
        }

        QString vpnAddress(const QJsonObject &object)
        {
            QString value = firstString(object,
                                        { QLatin1String("vpn_ip"), QLatin1String("vpnIp"), QLatin1String("tunnel_ip"),
                                          QLatin1String("tunnelIp"), QLatin1String("address") });
            if (value.isEmpty()) {
                const QJsonValue allowed = object.contains(QLatin1String("allowed_ips"))
                        ? object.value(QLatin1String("allowed_ips"))
                        : object.value(QLatin1String("allowedIps"));
                if (allowed.isArray() && !allowed.toArray().isEmpty())
                    value = jsonText(allowed.toArray().first());
                else
                    value = jsonText(allowed);
            }
            const int comma = value.indexOf(QLatin1Char(','));
            if (comma > 0)
                value = value.left(comma).trimmed();
            return value.trimmed();
        }

        MonitorDevice deviceFrom(const QJsonObject &object, const QString &defaultServer, qint64 nowSec)
        {
            MonitorDevice device;
            device.name = firstString(object,
                                      { QLatin1String("client"), QLatin1String("name"), QLatin1String("device"),
                                        QLatin1String("peer"), QLatin1String("user") });
            device.server = firstString(
                    object, { QLatin1String("server"), QLatin1String("server_name"), QLatin1String("serverName") });
            if (device.server.isEmpty())
                device.server = defaultServer;
            device.online = readOnline(object);
            device.handshakeAgeSec = handshakeAge(object, nowSec);
            device.hasRx = readBytes(object,
                                     { QLatin1String("down_total"), QLatin1String("down"), QLatin1String("rx_bytes"),
                                       QLatin1String("download"), QLatin1String("downloaded"), QLatin1String("rx") },
                                     &device.rxBytes);
            device.hasTx = readBytes(object,
                                     { QLatin1String("up_total"), QLatin1String("up"), QLatin1String("tx_bytes"),
                                       QLatin1String("upload"), QLatin1String("uploaded"), QLatin1String("tx") },
                                     &device.txBytes);
            device.protocol = firstString(object,
                                          { QLatin1String("protocol"), QLatin1String("container"),
                                            QLatin1String("type"), QLatin1String("vpn") });
            device.vpnIp = vpnAddress(object);
            return device;
        }

        void appendNestedDevices(QVector<MonitorDevice> *devices, const QJsonObject &server, const QString &serverName,
                                 qint64 nowSec)
        {
            const QJsonArray list = firstArray(server,
                                               { QLatin1String("users"), QLatin1String("peers"),
                                                 QLatin1String("clients"), QLatin1String("devices") });
            for (const QJsonValue &item : list) {
                if (!item.isObject())
                    continue;
                devices->append(deviceFrom(item.toObject(), serverName, nowSec));
            }
        }

        MonitorServer serverFrom(const QJsonObject &raw)
        {
            const QJsonObject object = flattenServer(raw);
            MonitorServer server;
            server.name = firstString(object, { QLatin1String("name"), QLatin1String("server"), QLatin1String("id") });
            if (server.name.isEmpty())
                server.name = firstString(object, { QLatin1String("host"), QLatin1String("hostname") });
            server.host = firstString(object, { QLatin1String("host"), QLatin1String("hostname") });
            server.online = readOnline(object);
            server.pingMs = readPing(object);
            server.cpu = readPercent(object,
                                     { QLatin1String("cpu"), QLatin1String("cpu_pct"), QLatin1String("cpu_percent") });
            server.ram = readPercent(object,
                                     { QLatin1String("mem"), QLatin1String("mem_pct"), QLatin1String("ram"),
                                       QLatin1String("ram_pct"), QLatin1String("memory") });
            server.blockVerdict = blockVerdictOf(object);
            server.blockAlert = isBlockAlert(object);
            server.peersOnline = readCount(
                    object,
                    { QLatin1String("peers_online"), QLatin1String("peersOnline"), QLatin1String("online_peers") });
            server.peersTotal = readCount(object, { QLatin1String("peers_total"), QLatin1String("peersTotal") });
            server.themeCode = themeCodeOf(object.value(QLatin1String("theme")).toObject());
            if (server.themeCode.isEmpty())
                server.themeCode = themeCodeOf(object);
            return server;
        }

        struct ParsedDocument
        {
            QVector<MonitorServer> servers;
            QVector<MonitorDevice> devices;
        };

        void appendDeviceArray(QVector<MonitorDevice> *devices, const QJsonArray &array, const QString &defaultServer,
                               qint64 nowSec)
        {
            for (const QJsonValue &item : array) {
                if (!item.isObject())
                    continue;
                devices->append(deviceFrom(item.toObject(), defaultServer, nowSec));
            }
        }

        ParsedDocument parseDocument(const QByteArray &body, qint64 nowSec)
        {
            ParsedDocument parsed;
            bool ok = false;
            const QJsonDocument document = readJson(body, &ok);
            if (!ok)
                return parsed;

            if (document.isArray()) {
                bool anyServer = false;
                for (const QJsonValue &value : document.array()) {
                    if (value.isObject() && looksLikeServer(value.toObject())) {
                        anyServer = true;
                        break;
                    }
                }
                if (anyServer) {
                    for (const QJsonValue &value : document.array()) {
                        if (!value.isObject())
                            continue;
                        const MonitorServer server = serverFrom(value.toObject());
                        if (server.name.isEmpty())
                            continue;
                        parsed.servers.append(server);
                        appendNestedDevices(&parsed.devices, value.toObject(), server.name, nowSec);
                    }
                } else {
                    appendDeviceArray(&parsed.devices, document.array(), QString(), nowSec);
                }
                return parsed;
            }

            if (!document.isObject())
                return parsed;

            const QJsonObject root = document.object();
            QJsonArray servers = firstArray(root,
                                            { QLatin1String("servers"), QLatin1String("data"), QLatin1String("items"),
                                              QLatin1String("result") });
            const bool synthetic = servers.isEmpty() && looksLikeServer(root);
            if (synthetic)
                servers.append(root);

            for (const QJsonValue &value : servers) {
                if (!value.isObject())
                    continue;
                const MonitorServer server = serverFrom(value.toObject());
                if (server.name.isEmpty())
                    continue;
                parsed.servers.append(server);
                appendNestedDevices(&parsed.devices, flattenServer(value.toObject()), server.name, nowSec);
            }

            if (!synthetic) {
                const QJsonArray extra =
                        firstArray(root, { QLatin1String("peers"), QLatin1String("clients"), QLatin1String("devices") });
                appendDeviceArray(&parsed.devices, extra, QString(), nowSec);
                if (parsed.servers.isEmpty()) {
                    const QJsonArray users = firstArray(root, { QLatin1String("users") });
                    appendDeviceArray(&parsed.devices, users,
                                      firstString(root, { QLatin1String("name"), QLatin1String("server") }), nowSec);
                }
            }
            return parsed;
        }

        void dropServerDevices(QVector<MonitorDevice> *devices, const QString &server)
        {
            if (server.isEmpty())
                return;
            QVector<MonitorDevice> kept;
            kept.reserve(devices->size());
            for (const MonitorDevice &device : *devices) {
                if (device.server.compare(server, Qt::CaseInsensitive) != 0)
                    kept.append(device);
            }
            *devices = kept;
        }

        void applyBest(MonitorBundle *bundle, const QByteArray &overview)
        {
            bool ok = false;
            const QJsonDocument document = readJson(overview, &ok);
            if (!ok || !document.isObject())
                return;
            const QJsonObject root = document.object();
            const QJsonValue best = root.value(QLatin1String("best"));
            if (best.isObject()) {
                bundle->bestName = firstString(best.toObject(), { QLatin1String("name"), QLatin1String("server") });
                bundle->bestText = best.toObject().value(QLatin1String("text")).toString().trimmed();
            } else if (best.isString()) {
                bundle->bestName = best.toString().trimmed();
            }
            if (bundle->bestName.isEmpty())
                bundle->bestName = firstString(root, { QLatin1String("best_server"), QLatin1String("recommendation") });
            if (bundle->themeCode.isEmpty())
                bundle->themeCode = themeCodeOf(root);
        }

        void recommendBest(MonitorBundle *bundle)
        {
            int winner = -1;
            bool winnerMissingLatency = true;
            double winnerLatency = 0;
            double winnerLoad = 0;
            int winnerPenalty = 0;
            QString winnerName;
            for (int index = 0; index < bundle->servers.size(); ++index) {
                const MonitorServer &server = bundle->servers.at(index);
                if (!server.online)
                    continue;
                if (server.blockVerdict == QLatin1String("blocked_ru") || server.blockVerdict == QLatin1String("down"))
                    continue;
                const bool missingLatency = server.pingMs < 0;
                const double latency = missingLatency ? 0 : server.pingMs;
                double load = -1;
                if (server.cpu >= 0)
                    load = server.cpu;
                if (server.ram >= 0)
                    load = load < 0 ? server.ram : qMax(load, server.ram);
                const double rankedLoad = load < 0 ? 101.0 : load;
                const int penalty = server.blockVerdict.isEmpty() || server.blockVerdict == QLatin1String("ok")
                                || server.blockVerdict == QLatin1String("unknown")
                                || server.blockVerdict == QLatin1String("unverifiable")
                        ? 0
                        : 1;
                const bool better = winner < 0 || missingLatency < winnerMissingLatency
                        || (missingLatency == winnerMissingLatency && latency < winnerLatency)
                        || (missingLatency == winnerMissingLatency && qFuzzyCompare(latency + 1.0, winnerLatency + 1.0)
                            && rankedLoad < winnerLoad)
                        || (missingLatency == winnerMissingLatency && qFuzzyCompare(latency + 1.0, winnerLatency + 1.0)
                            && qFuzzyCompare(rankedLoad + 1.0, winnerLoad + 1.0) && penalty < winnerPenalty)
                        || (missingLatency == winnerMissingLatency && qFuzzyCompare(latency + 1.0, winnerLatency + 1.0)
                            && qFuzzyCompare(rankedLoad + 1.0, winnerLoad + 1.0) && penalty == winnerPenalty
                            && QString::compare(server.name, winnerName, Qt::CaseInsensitive) < 0);
                if (!better)
                    continue;
                winner = index;
                winnerMissingLatency = missingLatency;
                winnerLatency = latency;
                winnerLoad = rankedLoad;
                winnerPenalty = penalty;
                winnerName = server.name;
            }
            if (winner < 0)
                return;
            bundle->bestName = bundle->servers.at(winner).name;
        }

        void fillBestMetrics(MonitorBundle *bundle)
        {
            for (const MonitorServer &server : bundle->servers) {
                if (server.name.compare(bundle->bestName, Qt::CaseInsensitive) != 0)
                    continue;
                bundle->bestPingMs = server.pingMs;
                bundle->bestCpu = server.cpu;
                bundle->bestRam = server.ram;
                return;
            }
        }

        void sortDevices(QVector<MonitorDevice> *devices)
        {
            std::sort(devices->begin(), devices->end(), [](const MonitorDevice &left, const MonitorDevice &right) {
                const int server = QString::compare(left.server, right.server, Qt::CaseInsensitive);
                if (server != 0)
                    return server < 0;
                if (left.online != right.online)
                    return left.online && !right.online;
                return QString::compare(left.name, right.name, Qt::CaseInsensitive) < 0;
            });
        }

        QString trimNumber(QString text)
        {
            if (!text.contains(QLatin1Char('.')))
                return text;
            while (text.endsWith(QLatin1Char('0')))
                text.chop(1);
            if (text.endsWith(QLatin1Char('.')))
                text.chop(1);
            return text;
        }

    }

    MonitorHealth parseHealth(const QByteArray &body)
    {
        MonitorHealth health;
        bool ok = false;
        const QJsonDocument document = readJson(body, &ok);
        if (!ok || !document.isObject())
            return health;
        const QJsonObject object = document.object();
        if (object.contains(QLatin1String("ok"))) {
            health.recognized = true;
            health.ok = object.value(QLatin1String("ok")).toBool();
            return health;
        }
        const QString status = object.value(QLatin1String("status")).toString().trimmed().toLower();
        if (status == QLatin1String("ok") || status == QLatin1String("up") || status == QLatin1String("online")
            || status == QLatin1String("healthy")) {
            health.recognized = true;
            health.ok = true;
            return health;
        }
        if (status == QLatin1String("down") || status == QLatin1String("error") || status == QLatin1String("offline")) {
            health.recognized = true;
            health.ok = false;
            return health;
        }
        const QString app = object.value(QLatin1String("app")).toString();
        if (app.contains(QLatin1String("amnezia"), Qt::CaseInsensitive)) {
            health.recognized = true;
            health.ok = true;
        }
        return health;
    }

    QString parseThemeCode(const QByteArray &body)
    {
        bool ok = false;
        const QJsonDocument document = readJson(body, &ok);
        if (!ok)
            return {};
        if (document.isObject())
            return themeCodeOf(document.object());
        return {};
    }

    QString formatTrafficBytes(qint64 bytes)
    {
        if (bytes < 0)
            bytes = 0;
        const double value = double(bytes);
        if (value < 1024.0)
            return QString::number(bytes) + QStringLiteral(" B");
        if (value < 1024.0 * 1024.0)
            return trimNumber(QString::number(value / 1024.0, 'f', 1)) + QStringLiteral(" KB");
        if (value < 1024.0 * 1024.0 * 1024.0)
            return trimNumber(QString::number(value / (1024.0 * 1024.0), 'f', 1)) + QStringLiteral(" MB");
        return trimNumber(QString::number(value / (1024.0 * 1024.0 * 1024.0), 'f', 2)) + QStringLiteral(" GB");
    }

    QString formatHandshakeAge(qint64 ageSeconds, bool online, const QString &language)
    {
        const bool russian = language.startsWith(QLatin1String("ru"), Qt::CaseInsensitive);
        const auto offline = [&]() { return russian ? QStringLiteral("офлайн") : QStringLiteral("offline"); };
        const auto justNow = [&]() { return russian ? QStringLiteral("только что") : QStringLiteral("just now"); };
        if (ageSeconds < 0)
            return online ? justNow() : offline();
        if (!online && ageSeconds >= 180)
            return offline();
        if (ageSeconds < 5)
            return justNow();
        if (ageSeconds < 60)
            return russian ? QStringLiteral("%1 сек назад").arg(ageSeconds)
                           : QStringLiteral("%1 sec ago").arg(ageSeconds);
        if (ageSeconds < 3600) {
            const qint64 minutes = ageSeconds / 60;
            return russian ? QStringLiteral("%1 мин назад").arg(minutes) : QStringLiteral("%1 min ago").arg(minutes);
        }
        if (ageSeconds < 86400) {
            const qint64 hours = ageSeconds / 3600;
            return russian ? QStringLiteral("%1 ч назад").arg(hours) : QStringLiteral("%1 h ago").arg(hours);
        }
        if (!online)
            return offline();
        const qint64 days = ageSeconds / 86400;
        return russian ? QStringLiteral("%1 дн назад").arg(days) : QStringLiteral("%1 d ago").arg(days);
    }

    MonitorBundle parseMonitorBundle(const MonitorParseInput &input)
    {
        MonitorBundle bundle;
        const MonitorHealth health = parseHealth(input.health);
        if (!input.transportOk || !health.ok)
            return bundle;

        bundle.reachable = true;
        const ParsedDocument servers = parseDocument(input.servers, input.nowSec);
        bundle.servers = servers.servers;
        bundle.devices = servers.devices;

        for (const QByteArray &detail : input.serverDetails) {
            const ParsedDocument parsed = parseDocument(detail, input.nowSec);
            QString serverName;
            if (!parsed.servers.isEmpty())
                serverName = parsed.servers.first().name;
            else if (!parsed.devices.isEmpty())
                serverName = parsed.devices.first().server;
            dropServerDevices(&bundle.devices, serverName);
            bundle.devices += parsed.devices;
            if (parsed.servers.isEmpty())
                continue;
            bool known = false;
            for (const MonitorServer &server : bundle.servers) {
                if (server.name.compare(parsed.servers.first().name, Qt::CaseInsensitive) == 0) {
                    known = true;
                    break;
                }
            }
            if (!known)
                bundle.servers += parsed.servers;
        }

        if (bundle.devices.isEmpty() && !input.peers.isEmpty())
            bundle.devices += parseDocument(input.peers, input.nowSec).devices;

        applyBest(&bundle, input.overview);
        if (bundle.bestName.isEmpty())
            recommendBest(&bundle);
        fillBestMetrics(&bundle);

        if (!input.theme.isEmpty())
            bundle.themeCode = parseThemeCode(input.theme);
        if (bundle.themeCode.isEmpty()) {
            for (const MonitorServer &server : bundle.servers) {
                if (!bundle.bestName.isEmpty() && server.name.compare(bundle.bestName, Qt::CaseInsensitive) != 0)
                    continue;
                if (!server.themeCode.isEmpty()) {
                    bundle.themeCode = server.themeCode;
                    break;
                }
            }
        }
        if (bundle.themeCode.isEmpty()) {
            for (const MonitorServer &server : bundle.servers) {
                if (server.themeCode.isEmpty())
                    continue;
                bundle.themeCode = server.themeCode;
                break;
            }
        }

        for (const MonitorServer &server : bundle.servers) {
            if (server.blockAlert) {
                bundle.blockAlert = true;
                break;
            }
        }
        sortDevices(&bundle.devices);
        return bundle;
    }

}
