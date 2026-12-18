#pragma once

#include <QObject>
#include <QString>
#include <QUrl>

#include "QObjectPtr.h"

class QNetworkAccessManager;

/*!
 * Checks the latest GitHub release and, on installed Windows builds, downloads
 * and runs its setup silently. Other builds open the release page instead.
 */
class SelfUpdater : public QObject
{
    Q_OBJECT
public:
    enum State { Idle, Checking, UpToDate, Available, Failed, Downloading };

    explicit SelfUpdater(shared_qobject_ptr<QNetworkAccessManager> nam, QObject* parent = nullptr);

    State state() const { return m_state; }
    QString latestVersion() const { return m_latest; }
    QString error() const { return m_error; }
    //! True when install() can update in place rather than open the release page.
    bool canInstallInPlace() const;

    void check();
    void install();

    // "v0.0.7" > "0.0.6"; unparsable input never counts as newer.
    static bool isNewer(const QString& candidate, const QString& current);

signals:
    void stateChanged();
    void progress(qint64 received, qint64 total);

private:
    void setState(State s, const QString& error = {});

    shared_qobject_ptr<QNetworkAccessManager> m_network;
    State m_state = Idle;
    QString m_latest;
    QString m_error;
    QUrl m_pageUrl;
    QUrl m_assetUrl;
    QString m_assetName;
    QString m_assetSha256;
};
