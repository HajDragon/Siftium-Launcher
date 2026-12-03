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

#include "PlayitManager.h"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QTimer>

#include "Application.h"
#include "BuildConfig.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "net/Download.h"

static const QString API = "https://api.playit.gg/";
static const QString RELEASES =
    "https://github.com/playit-cloud/playit-agent/releases/latest/download/";
// shortcut: Windows x64 agent only, add the other platforms' assets when
// Siftium servers are tested there.
static const QString DAEMON_ASSET = "playitd-windows-x86_64-signed.exe";
static const QString CLI_ASSET = "playit-windows-x86_64-signed.exe";
static const QString DAEMON = "playitd.exe";
static const QString CLI = "playit.exe";
// Agent keys can't create tunnels; like the official playit app, we send the
// user to this page to add one for the agent.
static const QString NEW_TUNNEL =
    "https://playit.gg/account/setup/new-tunnel?agent_id=%1";
// Our own pipe, so we never talk to a system-wide playit service.
static const QString PLAYIT_SOCKET = R"(\\.\pipe\siftium-playitd)";

PlayitManager::PlayitManager(QObject* parent) : QObject(parent)
{
}

PlayitManager::~PlayitManager()
{
    stopAgent();
}

QString PlayitManager::dir() const
{
    return QDir("playit").absolutePath();
}

QString PlayitManager::secretPath() const
{
    return FS::PathCombine(dir(), "playit.toml");
}

bool PlayitManager::isInstalled() const
{
    return QFile::exists(FS::PathCombine(dir(), DAEMON)) &&
           QFile::exists(FS::PathCombine(dir(), CLI));
}

QString PlayitManager::secret() const
{
    QFile file(secretPath());
    if (!file.open(QIODevice::ReadOnly))
        return {};
    return parseSecret(file.readAll());
}

QString PlayitManager::parseSecret(const QByteArray& file)
{
    for (auto line : QString::fromUtf8(file).split('\n'))
    {
        line = line.trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        // playitd rewrites the file as the bare key, older files are TOML.
        if (line.contains('='))
        {
            if (line.section('=', 0, 0).trimmed() != "secret_key")
                continue;
            line = line.section('=', 1).trimmed();
        }
        line.remove('"').remove('\'');
        if (!line.isEmpty())
            return line;
    }
    return {};
}

static QJsonArray tunnelsOf(const QJsonObject& tunnelList)
{
    return tunnelList.value("data").toObject().value("tunnels").toArray();
}

static bool isTunnelFor(const QJsonObject& tunnel, int port, bool onlyJava)
{
    if (tunnel.value("tunnel_type").toString() != "minecraft-java")
        return false;
    auto local = tunnel.value("origin")
                     .toObject()
                     .value("data")
                     .toObject()
                     .value("local_port");
    if (!local.isUndefined() && !local.isNull())
        return local.toInt() == port;
    // Without a local port, the agent's only Java tunnel is the one.
    return onlyJava;
}

static QList<QJsonObject> tunnelsFor(const QJsonObject& tunnelList, int port)
{
    QList<QJsonObject> java;
    for (const auto& value : tunnelsOf(tunnelList))
    {
        if (value.toObject().value("tunnel_type").toString() == "minecraft-java")
            java << value.toObject();
    }
    QList<QJsonObject> result;
    for (auto& tunnel : java)
    {
        if (isTunnelFor(tunnel, port, java.size() == 1))
            result << tunnel;
    }
    return result;
}

QString PlayitManager::tunnelAddress(const QJsonObject& tunnelList, int port)
{
    for (auto& tunnel : tunnelsFor(tunnelList, port))
    {
        auto alloc = tunnel.value("alloc").toObject();
        if (alloc.value("status").toString() == "pending")
            continue;
        auto domain =
            alloc.value("data").toObject().value("assigned_domain").toString();
        if (!domain.isEmpty())
            return domain;
    }
    return {};
}

bool PlayitManager::hasTunnel(const QJsonObject& tunnelList, int port)
{
    return !tunnelsFor(tunnelList, port).isEmpty();
}

Task* PlayitManager::makeInstallTask()
{
    auto job = new NetJob(tr("playit.gg agent"), APPLICATION->network());
    job->addNetAction(Net::Download::makeFile(
        QUrl(RELEASES + DAEMON_ASSET), FS::PathCombine(dir(), DAEMON)));
    job->addNetAction(Net::Download::makeFile(QUrl(RELEASES + CLI_ASSET),
                                              FS::PathCombine(dir(), CLI)));
    return job;
}

Task* PlayitManager::makeLinkTask()
{
    return new PlayitLinkTask(this);
}

Task* PlayitManager::makeTunnelTask(int port)
{
    return new PlayitTunnelTask(this, port);
}

void PlayitManager::startAgent()
{
    if (isAgentRunning())
        return;
    m_agent = new QProcess(this);
    m_agent->setWorkingDirectory(dir());
    // The daemon logs to its own file; we only need it to stay alive.
    m_agent->setStandardOutputFile(QProcess::nullDevice());
    m_agent->setStandardErrorFile(FS::PathCombine(dir(), "playitd-err.log"));
    connect(m_agent, &QProcess::finished, m_agent, &QObject::deleteLater);
    m_agent->start(FS::PathCombine(dir(), DAEMON),
                   {"--secret-path", secretPath(), "--socket-path", PLAYIT_SOCKET,
                    "--log-path", FS::PathCombine(dir(), "playitd.log")});
}

void PlayitManager::stopAgent()
{
    if (!m_agent)
        return;
    m_agent->disconnect(this);
    m_agent->kill();
    m_agent->waitForFinished(5000);
    delete m_agent;
}

bool PlayitManager::isAgentRunning() const
{
    return m_agent && m_agent->state() != QProcess::NotRunning;
}

PlayitTunnelTask::PlayitTunnelTask(PlayitManager* playit, int port)
    : m_playit(playit), m_port(port)
{
}

void PlayitTunnelTask::executeTask()
{
    m_secret = m_playit->secret();
    if (m_secret.isEmpty())
    {
        emitFailed(tr("No playit.gg account is linked."));
        return;
    }
    // Run the agent now so playit.gg sees it online while the user sets up.
    m_playit->startAgent();
    setStatus(tr("Connecting to playit.gg..."));
    post("agents/rundata", {}, &PlayitTunnelTask::gotAgent);
}

void PlayitTunnelTask::post(const QString& endpoint, const QJsonObject& body,
                            void (PlayitTunnelTask::*next)(const QJsonObject&))
{
    QNetworkRequest request(QUrl(API + endpoint));
    request.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    request.setHeader(QNetworkRequest::UserAgentHeader, BuildConfig.USER_AGENT);
    request.setRawHeader("Authorization", ("agent-key " + m_secret).toUtf8());
    request.setTransferTimeout(15000);
    auto reply =
        APPLICATION->network()->post(request, QJsonDocument(body).toJson());
    connect(reply, &QNetworkReply::finished, this,
            [this, reply, endpoint, next]
            {
                reply->deleteLater();
                if (!isRunning())
                    return;
                auto data = QJsonDocument::fromJson(reply->readAll()).object();
                if (data.value("status").toString() != "success")
                {
                    // playit.gg's own reason (e.g. InvalidAgentKey) is in the
                    // body even when Qt reports an HTTP error.
                    auto detail = data.isEmpty()
                                      ? reply->errorString()
                                      : QString::fromUtf8(
                                            QJsonDocument(data).toJson(
                                                QJsonDocument::Compact));
                    emitFailed(tr("playit.gg request '%1' failed: %2")
                                   .arg(endpoint, detail));
                    return;
                }
                (this->*next)(data);
            });
}

void PlayitTunnelTask::gotAgent(const QJsonObject& data)
{
    m_agentId =
        data.value("data").toObject().value("agent_id").toString();
    if (m_agentId.isEmpty())
    {
        emitFailed(tr("playit.gg did not return an agent id."));
        return;
    }
    setStatus(tr("Looking for a tunnel..."));
    listTunnels();
}

void PlayitTunnelTask::listTunnels()
{
    if (!isRunning())
        return;
    post("tunnels/list", {{"agent_id", m_agentId}},
         &PlayitTunnelTask::gotTunnels);
}

void PlayitTunnelTask::gotTunnels(const QJsonObject& data)
{
    m_address = PlayitManager::tunnelAddress(data, m_port);
    if (!m_address.isEmpty())
    {
        emitSucceeded();
        return;
    }

    if (!PlayitManager::hasTunnel(data, m_port))
    {
        if (!m_openedSetup)
        {
            m_openedSetup = true;
            DesktopServices::openUrl(QUrl(NEW_TUNNEL.arg(m_agentId)));
        }
        // shortcut: waits 10 minutes for the user, add a "check again"
        // button if people need longer.
        if (++m_polls > 200)
        {
            emitFailed(tr("No playit.gg tunnel was added."));
            return;
        }
        setStatus(tr("One more step on playit.gg (opened in your browser):\n"
                     "add a Minecraft Java tunnel for the agent \"Siftium\" "
                     "to local port %1.\n"
                     "Siftium continues as soon as the tunnel exists.\n\n"
                     "No browser? Visit: %2")
                      .arg(m_port)
                      .arg(NEW_TUNNEL.arg(m_agentId)));
        QTimer::singleShot(3000, this, &PlayitTunnelTask::listTunnels);
        return;
    }

    // The tunnel exists but playit.gg is still assigning its address.
    if (++m_polls > 260)
    {
        emitFailed(tr("playit.gg did not assign an address in time."));
        return;
    }
    setStatus(tr("Waiting for playit.gg to assign an address..."));
    QTimer::singleShot(1000, this, &PlayitTunnelTask::listTunnels);
}

bool PlayitTunnelTask::abort()
{
    emitAborted();
    return true;
}

PlayitLinkTask::PlayitLinkTask(PlayitManager* playit) : m_playit(playit)
{
}

void PlayitLinkTask::executeTask()
{
    // Linking again replaces the old key, which playit.gg may have revoked.
    QFile::remove(m_playit->secretPath());
    m_startedAgent = !m_playit->isAgentRunning();
    m_playit->startAgent();
    setStatus(tr("Waiting for playit.gg..."));

    // `playit setup` asks the running daemon for a claim link and returns
    // once the user approved it and the daemon saved its new key.
    m_setup = new QProcess(this);
    m_setup->setWorkingDirectory(m_playit->dir());
    m_setup->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_setup, &QProcess::readyRead, this,
            [this]
            {
                m_output += QString::fromUtf8(m_setup->readAll());
                static const QRegularExpression claim(
                    R"(https://playit\.gg/claim/\S+)");
                auto match = claim.match(m_output);
                if (!match.hasMatch() || !m_url.isEmpty())
                    return;
                m_url = match.captured();
                DesktopServices::openUrl(QUrl(m_url));
                setStatus(tr("Approve Siftium on playit.gg in your browser.\n"
                             "If no browser opened, visit: %1")
                              .arg(m_url));
            });
    connect(m_setup, &QProcess::finished, this, &PlayitLinkTask::setupDone);
    // On errors `playit setup` waits for Enter; closed input lets it exit.
    connect(m_setup, &QProcess::started, m_setup,
            [this] { m_setup->closeWriteChannel(); });
    // Give the daemon a moment to open its socket.
    QTimer::singleShot(1500, this,
                       [this]
                       {
                           if (!m_playit->isAgentRunning())
                           {
                               QFile log(FS::PathCombine(m_playit->dir(),
                                                         "playitd-err.log"));
                               log.open(QIODevice::ReadOnly);
                               emitFailed(tr("The playit agent did not start: %1")
                                              .arg(QString::fromUtf8(
                                                  log.readAll().trimmed())));
                               return;
                           }
                           if (m_setup)
                               m_setup->start(
                                   FS::PathCombine(m_playit->dir(), CLI),
                                   {"--socket-path", PLAYIT_SOCKET, "setup"});
                       });
}

void PlayitLinkTask::setupDone(int exitCode)
{
    if (!isRunning())
        return;
    if (exitCode != 0 || !m_playit->isLinked())
    {
        if (m_startedAgent)
            m_playit->stopAgent();
        emitFailed(tr("playit.gg linking did not finish:\n%1")
                       .arg(m_output.trimmed()));
        return;
    }
    emitSucceeded();
}

bool PlayitLinkTask::abort()
{
    if (m_setup)
    {
        m_setup->disconnect(this);
        m_setup->kill();
    }
    if (m_startedAgent)
        m_playit->stopAgent();
    emitAborted();
    return true;
}
