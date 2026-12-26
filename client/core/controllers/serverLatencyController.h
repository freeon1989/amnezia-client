#ifndef SERVERLATENCYCONTROLLER_H
#define SERVERLATENCYCONTROLLER_H

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QString>

class ConnectionController;
class ServersController;

namespace amnezia::monitor
{
    class MonitorController;
}

class ServerLatencyController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(int revision READ revision NOTIFY resultsChanged)

public:
    explicit ServerLatencyController(ServersController *serversController, ConnectionController *connectionController,
                                     amnezia::monitor::MonitorController *monitorController, QObject *parent = nullptr);

    int revision() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE QString pingTextForServer(const QString &serverId) const;
    Q_INVOKABLE QString loadTextForServer(const QString &serverId) const;
    Q_INVOKABLE QString pingTextForCountry(const QString &countryCode) const;
    Q_INVOKABLE QString summaryForServer(const QString &serverId) const;

public slots:
    void setVpnBusy(bool busy);

signals:
    void resultsChanged();

private:
    struct ProbeTarget
    {
        QString serverId;
        QString countryCode;
        QString host;
        int port = 0;
    };

    void startProbe(const ProbeTarget &target, int generation);
    QString apiServerIdForCountry(const QString &countryCode) const;
    QJsonObject countryObject(const QString &serverId, const QString &countryCode) const;
    QString monitorLoadText(const QString &serverId) const;
    QString formatPing(int pingMs) const;

    ServersController *m_serversController = nullptr;
    ConnectionController *m_connectionController = nullptr;
    amnezia::monitor::MonitorController *m_monitorController = nullptr;
    QHash<QString, int> m_pingMs;
    QHash<QString, int> m_countryPingMs;
    int m_revision = 0;
    int m_generation = 0;
    int m_pending = 0;
    bool m_vpnBusy = false;
};

#endif
