#ifndef RUSUBNETUPDATER_H
#define RUSUBNETUPDATER_H

#include <QObject>
#include <QTimer>

#include "ruSubnetList.h"

class QNetworkAccessManager;
class QNetworkReply;

namespace amnezia::ru_bypass
{

    class RuSubnetUpdater : public QObject
    {
        Q_OBJECT

    public:
        explicit RuSubnetUpdater(QObject *parent = nullptr);

        Q_PROPERTY(QString lastUpdated READ lastUpdated NOTIFY stateChanged)
        Q_PROPERTY(QString source READ source NOTIFY stateChanged)
        Q_PROPERTY(int subnetCount READ subnetCount NOTIFY stateChanged)
        Q_PROPERTY(bool autoUpdateEnabled READ autoUpdateEnabled WRITE setAutoUpdateEnabled NOTIFY autoUpdateEnabledChanged)
        Q_PROPERTY(QString updateStatus READ updateStatus NOTIFY stateChanged)
        Q_PROPERTY(bool updating READ updating NOTIFY stateChanged)

        QString lastUpdated() const;
        QString source() const;
        int subnetCount() const;
        bool autoUpdateEnabled() const;
        void setAutoUpdateEnabled(bool enabled);
        QString updateStatus() const;
        bool updating() const;

        void setCacheDirectory(const QString &directory);
        void start();
        Q_INVOKABLE void updateNow();
        bool applyDownloadedJson(const QByteArray &bytes);
        bool applyDownloadedText(const QString &text);

    signals:
        void stateChanged();
        void autoUpdateEnabledChanged();

    private:
        QString defaultCacheDirectory() const;
        void useBuiltinList();
        void loadLocal();
        void fetchJson();
        void fetchText();
        void applySelection(const RuSubnetSelection &selection);
        void finishFailure();
        QNetworkReply *get(const QString &url);

        QNetworkAccessManager *m_network = nullptr;
        QTimer m_timer;
        QString m_cacheDirectory;
        QString m_lastUpdated;
        QString m_source = QStringLiteral("builtin");
        QString m_updateStatus = QStringLiteral("idle");
        int m_subnetCount = 0;
        bool m_autoUpdate = true;
        bool m_updating = false;
    };

}

#endif
