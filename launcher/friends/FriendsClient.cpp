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

#include "FriendsClient.h"

#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUuid>
#include <QWebSocket>

#include "Application.h"
#include "BuildConfig.h"
#include "minecraft/auth/AccountList.h"
#include "settings/SettingsObject.h"

namespace
{
constexpr int PING_MS = 45 * 1000;
constexpr int MAX_RETRY_S = 120;
constexpr qint64 RENEW_BEFORE_S = 24 * 60 * 60;  // sign in again a day early
constexpr int SESSION_FORMAT = 2;                 // 2: players are Xbox user ids

QString javaNameOf(MinecraftAccount* account)
{
    return account->hasProfile() ? account->profileName() : QString();
}
}  // namespace

FriendsClient::FriendsClient(QNetworkAccessManager* network, QObject* parent)
    : QObject(parent), m_network(network)
{
    m_ping.setInterval(PING_MS);
    connect(&m_ping, &QTimer::timeout, this,
            [this]
            {
                if (m_socket && m_state == State::Online)
                    m_socket->sendTextMessage("ping");
            });
    m_retry.setSingleShot(true);
    connect(&m_retry, &QTimer::timeout, this, &FriendsClient::restart);
    m_connectTimeout.setSingleShot(true);
    m_connectTimeout.setInterval(20 * 1000);
    connect(&m_connectTimeout, &QTimer::timeout, this,
            [this]
            {
                if (!m_everConnected)
                    socketLost(false);
            });
}

FriendsClient::~FriendsClient()
{
    // Nothing should react to the list emptying while the window closes.
    blockSignals(true);
    stop();
}

QString FriendsClient::stateName(State state)
{
    switch (state)
    {
        case State::NotConfigured:
            return "notConfigured";
        case State::NeedsMicrosoft:
            return "needsMicrosoft";
        case State::SigningIn:
            return "signingIn";
        case State::Connecting:
            return "connecting";
        case State::Online:
            return "online";
        case State::Error:
            return "error";
    }
    return "error";
}

void FriendsClient::setServerUrl(const QUrl& url)
{
    m_server = url;
}

void FriendsClient::setState(State state, const QString& error)
{
    if (m_state == state && m_errorText == error)
        return;
    m_state = state;
    m_errorText = error;
    emit stateChanged();
}

bool FriendsClient::isFriendOnline(const QString& uuid) const
{
    for (const auto& v : m_friends)
    {
        auto f = v.toMap();
        if (f["uuid"].toString() == uuid)
            return f["state"].toString() == "friend" && f["online"].toBool();
    }
    return false;
}

QString FriendsClient::nameOf(const QString& uuid) const
{
    for (const auto& v : m_friends)
        if (v.toMap()["uuid"].toString() == uuid)
            return v.toMap()["name"].toString();
    return {};
}

void FriendsClient::stop()
{
    m_stopping = true;
    m_retry.stop();
    m_ping.stop();
    m_connectTimeout.stop();
    if (m_authReply)
        m_authReply->abort();
    if (m_socket)
    {
        m_socket->disconnect(this);
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_stopping = false;
    if (!m_friends.isEmpty())
    {
        m_friends.clear();
        emit friendsChanged();
    }
}

void FriendsClient::restart()
{
    stop();
    if (!m_server.isValid() || m_server.isEmpty())
    {
        setState(State::NotConfigured);
        return;
    }
    // The Minecraft access token is sent to this address: never in clear text,
    // except to a service running on this computer for testing.
    const QString host = m_server.host();
    if (m_server.scheme() != "https" &&
        !(m_server.scheme() == "http" &&
          (host == "localhost" || host == "127.0.0.1" || host == "::1")))
    {
        setState(State::NotConfigured, tr("The friends service address must start with https://."));
        return;
    }
    auto account = APPLICATION->accounts()->defaultAccount();
    if (!account || !account->isMSA())
    {
        m_accountId.clear();
        setState(State::NeedsMicrosoft);
        return;
    }
    m_accountId = account->internalId();

    // A saved session for this account skips signing in. Players are known
    // by their Xbox identity, so accounts without Java Edition work too; a
    // Java name that appeared or changed since means signing in again.
    auto saved = QJsonDocument::fromJson(
                     APPLICATION->settings()->get("FriendsSession").toString().toUtf8())
                     .object();
    qint64 now = QDateTime::currentSecsSinceEpoch();
    if (saved["v"].toInt() == SESSION_FORMAT && saved["account"].toString() == m_accountId &&
        saved["java"].toString() == javaNameOf(account.get()) &&
        saved["exp"].toInteger() > now + RENEW_BEFORE_S)
    {
        m_token = saved["token"].toString();
        m_uuid = saved["uuid"].toString();
        m_name = saved["name"].toString();
        openSocket();
        return;
    }
    signIn();
}

void FriendsClient::clearSession()
{
    m_token.clear();
    APPLICATION->settings()->set("FriendsSession", QString());
}

void FriendsClient::signIn()
{
    auto account = APPLICATION->accounts()->defaultAccount();
    if (!account || account->internalId() != m_accountId)
    {
        setState(State::NeedsMicrosoft);
        return;
    }
    setState(State::SigningIn);
    QUrl url = m_server.resolved(QUrl("/auth"));
    QNetworkRequest request(url);
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setRawHeader("User-Agent", APPLICATION->getUserAgent().toUtf8());
    // Xbox Live proves who the player is; the Minecraft token only adds the
    // Java Edition name when the account has one.
    auto data = account->accountData();
    const auto& xbox = data->xboxApiToken;
    if (xbox.token.isEmpty() || data->userToken.extra.value("uhs").toString().isEmpty() ||
        (xbox.notAfter.isValid() && xbox.notAfter < QDateTime::currentDateTimeUtc()))
    {
        // The Xbox sign-in is missing or expired: refresh the account first.
        APPLICATION->accounts()->requestRefresh(m_accountId);
        setState(State::Error, tr("Refreshing your Microsoft sign-in..."));
        scheduleRetry();
        return;
    }
    QJsonObject body{{"xboxToken", data->xboxApiToken.token},
                     {"userHash", data->userToken.extra.value("uhs").toString()}};
    if (account->hasProfile())
        body["accessToken"] = account->accessToken();
    const QString javaName = javaNameOf(account.get());
    m_authReply = m_network->post(request, QJsonDocument(body).toJson(QJsonDocument::Compact));
    auto reply = m_authReply.data();
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, javaName]
            {
                reply->deleteLater();
                if (reply->error() == QNetworkReply::OperationCanceledError)
                    return;
                int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
                auto json = QJsonDocument::fromJson(reply->readAll()).object();
                if (status == 200 && json["token"].isString())
                {
                    m_token = json["token"].toString();
                    m_uuid = json["uuid"].toString();
                    m_name = json["name"].toString();
                    QJsonObject saved{{"v", SESSION_FORMAT},
                                      {"java", javaName},
                                      {"account", m_accountId},
                                      {"uuid", m_uuid},
                                      {"name", m_name},
                                      {"token", m_token},
                                      {"exp", json["exp"]}};
                    APPLICATION->settings()->set(
                        "FriendsSession",
                        QString::fromUtf8(QJsonDocument(saved).toJson(QJsonDocument::Compact)));
                    openSocket();
                    return;
                }
                QString error = json["error"].toString();
                if (error == "invalid_xbox_token" || error == "invalid_minecraft_token")
                {
                    // The account's token went stale: refresh it, then retry.
                    APPLICATION->accounts()->requestRefresh(m_accountId);
                    setState(State::Error, tr("Refreshing your Microsoft sign-in..."));
                }
                else if (error == "account_mismatch")
                {
                    setState(State::Error, tr("Your Microsoft sign-in is out of date. Remove the "
                                              "account in Accounts and add it again."));
                    return;
                }
                else
                {
                    setState(State::Error, tr("Can't reach the friends service."));
                }
                scheduleRetry();
            });
}

void FriendsClient::openSocket()
{
    setState(State::Connecting);
    m_everConnected = false;
    m_socket = new QWebSocket(QString(), QWebSocketProtocol::VersionLatest, this);
    QUrl url = m_server.resolved(QUrl("/ws"));
    url.setScheme(url.scheme() == "http" ? "ws" : "wss");
    QNetworkRequest request(url);
    request.setRawHeader("Authorization", "Bearer " + m_token.toUtf8());
    request.setRawHeader("User-Agent", APPLICATION->getUserAgent().toUtf8());

    connect(m_socket, &QWebSocket::connected, this,
            [this]
            {
                m_everConnected = true;
                m_connectTimeout.stop();
                m_failures = 0;
                m_ping.start();
                setState(State::Online);
            });
    connect(m_socket, &QWebSocket::textMessageReceived, this,
            &FriendsClient::handleMessage);
    connect(m_socket, &QWebSocket::disconnected, this,
            [this] { socketLost(false); });
    // A refused handshake reports an error but may never disconnect.
#if QT_VERSION >= QT_VERSION_CHECK(6, 5, 0)
    connect(m_socket, &QWebSocket::errorOccurred, this,
#else
    connect(m_socket, qOverload<QAbstractSocket::SocketError>(&QWebSocket::error), this,
#endif
            [this]
            {
                if (!m_everConnected)
                    socketLost(m_socket && m_socket->errorString().contains("401"));
            });
    m_connectTimeout.start();
    m_socket->open(request);
}

void FriendsClient::socketLost(bool unauthorized)
{
    if (m_stopping || !m_socket)
        return;
    m_ping.stop();
    m_connectTimeout.stop();
    // Refused at the door: the session expired or was revoked. Sign in
    // afresh next time.
    if (unauthorized)
        clearSession();
    m_socket->disconnect(this);
    m_socket->abort();
    m_socket->deleteLater();
    m_socket = nullptr;
    if (!m_friends.isEmpty())
    {
        m_friends.clear();
        emit friendsChanged();
    }
    setState(State::Error, tr("Disconnected from the friends service."));
    scheduleRetry();
}

void FriendsClient::scheduleRetry()
{
    m_failures = std::min(m_failures + 1, 8);
    int seconds = std::min(MAX_RETRY_S, 2 << (m_failures - 1));
    m_retry.start(seconds * 1000);
}

void FriendsClient::send(const QJsonObject& message)
{
    if (!m_socket || m_state != State::Online)
    {
        emit serviceError("offline", tr("You're not connected to the friends service."),
                          message["reqId"].toString());
        return;
    }
    m_socket->sendTextMessage(
        QString::fromUtf8(QJsonDocument(message).toJson(QJsonDocument::Compact)));
}

void FriendsClient::addFriend(const QString& name)
{
    send({{"t", "friend.add"}, {"name", name.trimmed()}});
}

void FriendsClient::acceptFriend(const QString& uuid)
{
    send({{"t", "friend.accept"}, {"uuid", uuid}});
}

void FriendsClient::removeFriend(const QString& uuid)
{
    send({{"t", "friend.remove"}, {"uuid", uuid}});
}

void FriendsClient::sendInvite(const QString& to, const QString& address,
                               int port, const QString& serverName,
                               const QString& mcVersion, const QString& loader)
{
    send({{"t", "invite"},
          {"to", to},
          {"address", address},
          {"port", port},
          {"serverName", serverName.left(64)},
          {"mcVersion", mcVersion},
          {"loader", loader}});
}

QString FriendsClient::requestModSync(const QString& to)
{
    QString reqId = QUuid::createUuid().toString(QUuid::Id128);
    send({{"t", "modsync.request"}, {"to", to}, {"reqId", reqId}});
    return reqId;
}

void FriendsClient::replyModSync(const QString& to, const QString& reqId,
                                 const QJsonObject& manifest)
{
    send({{"t", "modsync.reply"}, {"to", to}, {"reqId", reqId}, {"manifest", manifest}});
}

void FriendsClient::declineModSync(const QString& to, const QString& reqId,
                                   const QString& errorCode)
{
    send({{"t", "modsync.reply"}, {"to", to}, {"reqId", reqId}, {"error", errorCode}});
}

void FriendsClient::handleMessage(const QString& text)
{
    if (text == "pong")
        return;
    auto msg = QJsonDocument::fromJson(text.toUtf8()).object();
    auto type = msg["t"].toString();
    if (type == "hello")
    {
        m_uuid = msg["uuid"].toString();
        m_name = msg["name"].toString();
    }
    else if (type == "friends")
    {
        m_friends.clear();
        for (const auto& v : msg["friends"].toArray())
        {
            auto f = v.toObject();
            m_friends.append(QVariantMap{{"uuid", f["uuid"].toString()},
                                         {"name", f["name"].toString()},
                                         {"state", f["state"].toString()},
                                         {"online", f["online"].toBool()}});
        }
        emit friendsChanged();
    }
    else if (type == "presence")
    {
        auto uuid = msg["uuid"].toString();
        for (auto& v : m_friends)
        {
            auto f = v.toMap();
            if (f["uuid"].toString() != uuid)
                continue;
            f["online"] = msg["online"].toBool();
            v = f;
            emit friendsChanged();
            break;
        }
    }
    else if (type == "invite")
    {
        emit inviteReceived(msg.toVariantMap());
    }
    else if (type == "modsync.request")
    {
        emit modSyncRequested(msg["from"].toString(), msg["fromName"].toString(),
                              msg["reqId"].toString());
    }
    else if (type == "modsync.reply")
    {
        emit modSyncReplied(msg["from"].toString(), msg["fromName"].toString(),
                            msg["reqId"].toString(), msg["manifest"].toObject(),
                            msg["error"].toString());
    }
    else if (type == "error")
    {
        emit serviceError(msg["code"].toString(), msg["message"].toString(),
                          msg["ref"].toString());
    }
}
