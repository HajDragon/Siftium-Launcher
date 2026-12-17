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
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

class QNetworkAccessManager;
class QNetworkReply;
class QWebSocket;

/**
 * Connection to the Siftium friends service (cloud/friends): signs in with
 * the default Microsoft account, keeps one WebSocket open, and turns the
 * service's JSON messages into properties and signals.
 */
class FriendsClient : public QObject
{
    Q_OBJECT

public:
    /** notConfigured, needsMicrosoft, signingIn, connecting, online, error */
    enum class State
    {
        NotConfigured,
        NeedsMicrosoft,
        SigningIn,
        Connecting,
        Online,
        Error
    };

    explicit FriendsClient(QNetworkAccessManager* network, QObject* parent = nullptr);
    ~FriendsClient() override;

    /** Base URL of the service, e.g. https://siftium-friends.example.workers.dev */
    void setServerUrl(const QUrl& url);
    QUrl serverUrl() const
    {
        return m_server;
    }

    State state() const
    {
        return m_state;
    }
    static QString stateName(State state);
    QString errorText() const
    {
        return m_errorText;
    }
    QString myUuid() const
    {
        return m_uuid;
    }
    QString myName() const
    {
        return m_name;
    }
    /** [{uuid, name, state: friend|incoming|outgoing, online}] */
    QVariantList friends() const
    {
        return m_friends;
    }
    bool isFriendOnline(const QString& uuid) const;
    QString nameOf(const QString& uuid) const;

    /** (Re)starts with the current default account. */
    void restart();
    void stop();

    void addFriend(const QString& name);
    void acceptFriend(const QString& uuid);
    void removeFriend(const QString& uuid);
    void sendInvite(const QString& to, const QString& address, int port,
                    const QString& serverName, const QString& mcVersion,
                    const QString& loader);
    /** Returns the request id that the reply will carry. */
    QString requestModSync(const QString& to);
    void replyModSync(const QString& to, const QString& reqId,
                      const QJsonObject& manifest);
    void declineModSync(const QString& to, const QString& reqId,
                        const QString& errorCode);

    /** Parses one server message; public for tests. */
    void handleMessage(const QString& text);

signals:
    void stateChanged();
    void friendsChanged();
    /** {id, from, fromName, address, port, serverName, mcVersion, loader, expires} */
    void inviteReceived(const QVariantMap& invite);
    void modSyncRequested(const QString& from, const QString& fromName,
                          const QString& reqId);
    void modSyncReplied(const QString& from, const QString& fromName,
                        const QString& reqId, const QJsonObject& manifest,
                        const QString& error);
    void serviceError(const QString& code, const QString& message,
                      const QString& ref);

private:
    void setState(State state, const QString& error = {});
    void signIn();
    void openSocket();
    void scheduleRetry();
    /** The socket closed or never opened: drop it and retry later. */
    void socketLost(bool unauthorized);
    void send(const QJsonObject& message);
    void clearSession();

    QNetworkAccessManager* m_network;
    QUrl m_server;
    State m_state = State::NotConfigured;
    QString m_errorText;

    QString m_accountId;  // launcher's internal account id
    QString m_token;
    QString m_uuid;
    QString m_name;
    QVariantList m_friends;

    QWebSocket* m_socket = nullptr;
    QPointer<QNetworkReply> m_authReply;
    QTimer m_ping;
    QTimer m_retry;
    QTimer m_connectTimeout;
    int m_failures = 0;
    bool m_everConnected = false;
    bool m_stopping = false;
};
