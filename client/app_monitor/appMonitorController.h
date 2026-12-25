#ifndef APPMONITORCONTROLLER_H
#define APPMONITORCONTROLLER_H

#include <QAbstractListModel>
#include <QHash>
#include <QHostInfo>
#include <QSet>
#include <QTimer>
#include <QVariantList>

#include "appTrafficModel.h"
#include "core/controllers/appSplitTunnelingController.h"
#include "core/repositories/secureAppSettingsRepository.h"

class SecureQSettings;

namespace amnezia::app_monitor
{

    class AppTrafficListModel : public QAbstractListModel
    {
        Q_OBJECT
        Q_PROPERTY(int count READ count NOTIFY countChanged)

    public:
        enum Roles {
            AppIdRole = Qt::UserRole + 1,
            AppNameRole,
            ViaTunnelRole,
            DirectRole,
            BypassedRole,
            WatchedRole,
            UserWatchedRole,
            CatalogWatchedRole,
            ProbeRole,
            ActiveRole,
            DestinationsRole,
            ProbeTargetsRole,
            SearchTextRole
        };

        explicit AppTrafficListModel(QObject *parent = nullptr);

        int rowCount(const QModelIndex &parent = QModelIndex()) const override;
        QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
        QHash<int, QByteArray> roleNames() const override;
        int count() const;

        void setRows(const QVector<AppTrafficRow> &rows);
        QString appName(const QString &appId) const;

    signals:
        void countChanged();

    private:
        QVector<AppTrafficRow> m_rows;
    };

    class AppMonitorController : public QObject
    {
        Q_OBJECT
        Q_PROPERTY(bool liveMonitoring READ liveMonitoring WRITE setLiveMonitoring NOTIFY liveMonitoringChanged)
        Q_PROPERTY(bool attributionAvailable READ attributionAvailable NOTIFY snapshotChanged)
        Q_PROPERTY(QString limitation READ limitation NOTIFY snapshotChanged)
        Q_PROPERTY(bool refreshing READ refreshing NOTIFY refreshingChanged)
        Q_PROPERTY(AppTrafficListModel *apps READ apps CONSTANT)
        Q_PROPERTY(QVariantList probeLog READ probeLog NOTIFY probeLogChanged)

    public:
        explicit AppMonitorController(SecureQSettings *settings, SecureAppSettingsRepository *appSettings,
                                      AppSplitTunnelingController *splitTunneling, QObject *parent = nullptr);

        bool liveMonitoring() const;
        void setLiveMonitoring(bool enabled);
        bool attributionAvailable() const;
        QString limitation() const;
        bool refreshing() const;
        AppTrafficListModel *apps();
        QVariantList probeLog() const;

        Q_INVOKABLE void setScreenActive(bool active);
        Q_INVOKABLE void refresh();
        Q_INVOKABLE void toggleBypass(const QString &appId);
        Q_INVOKABLE void setRussiaDirect(const QString &appId);
        Q_INVOKABLE void setExternalVpn(const QString &appId);
        Q_INVOKABLE void toggleWatch(const QString &appId);

    signals:
        void liveMonitoringChanged();
        void snapshotChanged();
        void refreshingChanged();
        void probeLogChanged();
        void bypassChanged(bool enabled);

    private slots:
        void onHostLookup(const QHostInfo &info);

    private:
        struct ProbeLogEntry
        {
            QString appId;
            QString appName;
            QString target;
            qint64 epochMs = 0;
        };

        void applyTimer();
        void loadInstalledApps();
        void publish();
        QByteArray takeSnapshot();
        void noteProbes(const QVector<AppTrafficRow> &rows);
        void scheduleLookups(const QVector<AppTrafficRow> &rows, const QVector<ConnectionRecord> &connections);
        bool currentBypassed(const QString &appId) const;
        void enableBypass(const QString &appId);
        void disableBypass(const QString &appId);
        QString displayName(const QString &appId) const;
        amnezia::InstalledAppInfo infoFor(const QString &appId) const;
        int indexOfApp(const QVector<amnezia::InstalledAppInfo> &apps, const QString &appId) const;
        void addToCurrent(const QString &appId);
        void removeFromCurrent(const QString &appId);
        void addToMode(amnezia::AppsRouteMode mode, const QString &appId);
        void removeFromMode(amnezia::AppsRouteMode mode, const QString &appId);
        QStringList idsForMode(amnezia::AppsRouteMode mode) const;

        SecureQSettings *m_settings = nullptr;
        SecureAppSettingsRepository *m_appSettings = nullptr;
        AppSplitTunnelingController *m_splitTunneling = nullptr;
        AppTrafficListModel m_apps;
        QTimer m_timer;
        QVector<ConnectionRecord> m_connections;
        QStringList m_installedIds;
        QStringList m_installedNames;
        QVector<ProbeLogEntry> m_probeLog;
        QHash<QString, QString> m_hostByIp;
        QHash<int, QString> m_lookupIds;
        QSet<QString> m_lookupPending;
        bool m_live = false;
        bool m_screenActive = false;
        bool m_supported = false;
        bool m_refreshing = false;
        bool m_hasSnapshot = false;
        QString m_limitation;
        int m_serviceMisses = 0;
    };

}

#endif
