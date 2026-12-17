// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Siftium Launcher
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, version 3.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#pragma once

#include <QJsonObject>
#include <QList>
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include <optional>

#include "friends/ModManifest.h"

class FriendsClient;
class InstanceTask;
class Mod;
class QWidget;
class Task;

/**
 * Bridge between the liquid glass Friends page (ui/glass/FriendsView.qml)
 * and FriendsClient, exposed to QML as `friends`. Handles server invites
 * (Join adds the server to the instance's list and launches it) and mod
 * sync (ask a friend for their mod list, then download the same mods).
 */
class FriendsBridge : public QObject
{
    Q_OBJECT
    /** notConfigured, needsMicrosoft, signingIn, connecting, online, error */
    Q_PROPERTY(QString state READ state NOTIFY stateChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY stateChanged)
    Q_PROPERTY(QString myName READ myName NOTIFY stateChanged)
    Q_PROPERTY(QString myUuid READ myUuid NOTIFY stateChanged)
    /** [{uuid, name, state: friend|incoming|outgoing, online}] */
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    /** [{id, from, fromName, address, port, serverName, mcVersion, loader, expires}] */
    Q_PROPERTY(QVariantList invites READ invites NOTIFY invitesChanged)
    /** file: URL of the local profile picture, empty when none. */
    Q_PROPERTY(QString avatar READ avatar NOTIFY avatarChanged)
    Q_PROPERTY(bool shareMods READ shareMods WRITE setShareMods NOTIFY settingsChanged)
    /** Instance id friends get when they sync; empty = the one played last. */
    Q_PROPERTY(QString sharedInstance READ sharedInstance WRITE setSharedInstance NOTIFY settingsChanged)
    /**
     * The mod sync in progress: {status: idle|waiting|preview|working|done|error,
     * friend, friendName, message, instance, minecraft, loader, target,
     * add, update, disable, manual (name lists), same, warning}.
     */
    Q_PROPERTY(QVariantMap sync READ sync NOTIFY syncChanged)
    /** Last error from the service or an action, shown briefly. */
    Q_PROPERTY(QString notice READ notice NOTIFY noticeChanged)

public:
    FriendsBridge(FriendsClient* client, QWidget* dialogParent);

    QString state() const;
    QString errorText() const;
    QString myName() const;
    QString myUuid() const;
    QVariantList list() const;
    QVariantList invites() const
    {
        return m_invites;
    }
    QString avatar() const;
    bool shareMods() const;
    void setShareMods(bool share);
    QString sharedInstance() const;
    void setSharedInstance(const QString& id);
    QVariantMap sync() const
    {
        return m_sync;
    }
    QString notice() const
    {
        return m_notice;
    }

    /** [{id, name, minecraft, loader, match}] matches first, then most recently played. */
    Q_INVOKABLE QVariantList instances(const QString& minecraft = {},
                                       const QString& loader = {}) const;

    Q_INVOKABLE void reconnect();
    Q_INVOKABLE void addFriend(const QString& name);
    Q_INVOKABLE void accept(const QString& uuid);
    Q_INVOKABLE void remove(const QString& uuid);

    /** address may carry ":port". Returns false when the address is not valid. */
    Q_INVOKABLE bool invite(const QString& uuid, const QString& address,
                            const QString& serverName, const QString& minecraft,
                            const QString& loader);
    /** Adds the invite's server to the instance's server list and starts it. */
    Q_INVOKABLE void join(const QString& inviteId, const QString& instanceId);
    Q_INVOKABLE void dismissInvite(const QString& inviteId);

    Q_INVOKABLE void requestSync(const QString& uuid);
    /** "new" for a new instance, else an instance id; updates the preview. */
    Q_INVOKABLE void setSyncTarget(const QString& target);
    Q_INVOKABLE void applySync();
    Q_INVOKABLE void closeSync();

    Q_INVOKABLE void pickAvatar();
    Q_INVOKABLE void clearAvatar();

    /** Splits "host:port" / "[v6]:port"; port 25565 when absent, 0 when invalid. */
    static QPair<QString, int> splitAddress(const QString& address);

signals:
    void stateChanged();
    void listChanged();
    void invitesChanged();
    void avatarChanged();
    void settingsChanged();
    void syncChanged();
    void noticeChanged();
    /** A new instance for mod sync; MainWindow runs it like any new instance. */
    void createInstance(InstanceTask* task);

private:
    void onInvite(const QVariantMap& invite);
    void onSyncRequested(const QString& from, const QString& fromName,
                         const QString& reqId);
    void onSyncReplied(const QString& from, const QString& fromName,
                       const QString& reqId, const QJsonObject& manifest,
                       const QString& error);
    void onServiceError(const QString& code, const QString& message,
                        const QString& ref);
    void setNotice(const QString& text);
    void dropExpiredInvites();
    /** Instance whose mods friends get: the chosen one, else the one played last. */
    QString instanceToShare() const;
    void sendManifest(const QString& to, const QString& reqId,
                      const QString& instanceId);
    void updatePreview();
    void setSyncError(const QString& message);
    /** Runs a task in a progress dialog; the caller keeps ownership. */
    bool runTask(Task* task, QString* error);

    FriendsClient* m_client;
    QWidget* m_parent;
    QVariantList m_invites;
    QTimer m_expiry;
    QVariantMap m_sync{{"status", "idle"}};
    std::optional<ModManifest::Manifest> m_remote;
    QString m_notice;
    QTimer m_noticeTimer;
    int m_avatarRev = 0;
};
