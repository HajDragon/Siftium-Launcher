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
#include <QProcess>

#include "net/NetJob.h"
#include "tasks/Task.h"

class QNetworkReply;

/**
 * playit.gg tunnels for dedicated servers, ported from auto-mcs's
 * PlayitManager. Siftium keeps its own copy of the official playit agent in
 * "playit/" in the data directory: the CLI links it to a playit.gg account
 * once, and the daemon (playitd) carries the traffic while a shared server
 * runs.
 */
class PlayitManager : public QObject
{
    Q_OBJECT
public:
    explicit PlayitManager(QObject* parent = nullptr);
    ~PlayitManager() override;

    QString dir() const;
    QString secretPath() const;
    bool isInstalled() const;
    /** The agent secret key, empty until an account is linked. */
    QString secret() const;
    bool isLinked() const
    {
        return !secret().isEmpty();
    }

    /** Downloads the playit agent (daemon and CLI). */
    Task* makeInstallTask();
    /**
     * Links (again) to a playit.gg account: replaces any saved key, opens
     * playit.gg in the browser and waits for the user to approve.
     */
    Task* makeLinkTask();
    /**
     * Finds the Minecraft Java tunnel to a local port. If there is none, it
     * opens playit.gg for the user to add one and waits for it.
     */
    Task* makeTunnelTask(int port);

    void startAgent();
    void stopAgent();
    bool isAgentRunning() const;

    /** Reads the key from a secret file: bare key or `secret_key = "..."`. */
    static QString parseSecret(const QByteArray& file);
    /**
     * Address players use for the Java tunnel to this port, from a
     * tunnels/list response. Empty if there is none or it is still pending.
     */
    static QString tunnelAddress(const QJsonObject& tunnelList, int port);
    /** True if the tunnels/list response has a tunnel to this port at all. */
    static bool hasTunnel(const QJsonObject& tunnelList, int port);

private:
    QPointer<QProcess> m_agent;
};

/** Runs a few playit.gg API calls in a row, authenticated as the agent. */
class PlayitTunnelTask : public Task
{
    Q_OBJECT
public:
    PlayitTunnelTask(PlayitManager* playit, int port);

    QString address() const
    {
        return m_address;
    }

    bool canAbort() const override
    {
        return true;
    }
    bool abort() override;

protected:
    void executeTask() override;

private:
    void post(const QString& endpoint, const QJsonObject& body,
              void (PlayitTunnelTask::*next)(const QJsonObject&));
    void gotAgent(const QJsonObject& data);
    void gotTunnels(const QJsonObject& data);
    void listTunnels();

    PlayitManager* m_playit;
    int m_port;
    QString m_secret;
    QString m_agentId;
    QString m_address;
    bool m_openedSetup = false;
    int m_polls = 0;
};

/** Claims the agent for a playit.gg account through the browser. */
class PlayitLinkTask : public Task
{
    Q_OBJECT
public:
    explicit PlayitLinkTask(PlayitManager* playit);

    bool canAbort() const override
    {
        return true;
    }
    bool abort() override;

protected:
    void executeTask() override;

private:
    void setupDone(int exitCode);

    PlayitManager* m_playit;
    QPointer<QProcess> m_setup;
    QString m_output;
    QString m_url;
    bool m_startedAgent = false;
};
