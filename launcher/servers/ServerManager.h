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

#include <QDateTime>
#include <QHash>
#include <QSet>
#include <QJsonObject>
#include <QObject>
#include <QProcess>
#include <QStringList>

#include "java/download/JavaRuntimeTasks.h"
#include "net/NetJob.h"
#include "tasks/Task.h"

class PlayitManager;

/** RAM, CPU cores and disk space a server may use. */
struct ServerResources
{
    QString preset = "lite";  // lite, standard, high, ultra or custom
    int ramGb = 2;
    int cpus = 2;
    int storageGb = 10;
};
/** The four presets: lite, standard, high, ultra. */
QList<ServerResources> resourcePresets();
/** Resources stored in siftium-server.json; lite when unset. */
ServerResources resourcesFromMetadata(const QJsonObject& metadata);
/** Clamps the values and names the matching preset, else "custom". */
ServerResources normalizeResources(ServerResources resources);
/** JVM options for the resources: heap size and usable cores. */
QStringList resourceArgs(const ServerResources& resources);

/**
 * Dedicated Minecraft servers, a C++ port of the core of auto-mcs
 * (create, list, start, stop). Each server is a folder under "servers/" in
 * the data directory holding server.jar, eula.txt and siftium-server.json.
 */
class ServerManager : public QObject
{
    Q_OBJECT
public:
    explicit ServerManager(QObject* parent = nullptr);
    ~ServerManager() override;

    static bool isValidName(const QString& name);

    QString rootDir() const;
    QString serverDir(const QString& name) const;
    QStringList servers() const;

    bool isRunning(const QString& name) const;
    QString log(const QString& name) const;

    /** Starts the server; returns an error message, empty on success. */
    QString start(const QString& name);
    /** Asks the server to shut down cleanly. */
    void stop(const QString& name);
    void sendCommand(const QString& name, const QString& command);

    /**
     * Stops the server if it is running, then deletes its folder (world,
     * logs and all). Returns an error message, empty on success.
     */
    QString removeServer(const QString& name);

    QString propertiesPath(const QString& name) const;
    /** A value from server.properties, `fallback` if unset or missing. */
    QString property(const QString& name, const QString& key,
                     const QString& fallback = {}) const;
    /** server-port from server.properties, 25565 if unset. */
    int port(const QString& name) const;

    /** Whether the server is shared online through a playit.gg tunnel. */
    bool sharesOnline(const QString& name) const;
    void setSharesOnline(const QString& name, bool share);
    /** Whether the server's Tailscale address is shown for sharing. */
    bool sharesOnTailscale(const QString& name) const;
    void setSharesOnTailscale(const QString& name, bool share);
    ServerResources resources(const QString& name) const;
    void setResources(const QString& name, const ServerResources& resources);
    /** Bytes used by the server's folder (world, mods, logs...). */
    qint64 diskUsage(const QString& name) const;

    /** Public address while the server is shared, else empty. */
    QString publicAddress(const QString& name) const;
    /** Marks a running server as shared at this address and runs the agent. */
    void sharedAt(const QString& name, const QString& address);

    PlayitManager* playit() const
    {
        return m_playit;
    }

    /** Minecraft version the server was created with. */
    QString version(const QString& name) const;
    /** Players online, counted from the join/leave lines in the log. */
    int players(const QString& name) const;
    /** When the running server was started, invalid when stopped. */
    QDateTime startedAt(const QString& name) const;
    /** +1 for "<player> joined the game", -1 for "left the game", else 0. */
    static int playerDelta(const QString& logLine);
    /** True for the "Done (3.2s)! For help, type "help"" line a server
     * prints once it accepts players. */
    static bool isReadyLine(const QString& logLine);

    /** The server's siftium-server.json (version, javaMajor, loader...). */
    QJsonObject metadata(const QString& name) const;

signals:
    void logAppended(const QString& name, const QString& text);
    void stateChanged(const QString& name);
    /** The server finished starting up and accepts players. */
    void serverReady(const QString& name);
    /** A server that had been ready has really stopped. */
    void serverStopped(const QString& name);

private:
    void append(const QString& name, const QString& text);
    void stopped(const QString& name, QProcess* process);
    bool writeMetadata(const QString& name, const QJsonObject& metadata);

    PlayitManager* m_playit;
    QHash<QString, QString> m_addresses;
    QHash<QString, QProcess*> m_processes;
    QHash<QString, QString> m_logs;
    QHash<QString, QString> m_partialLines;
    QHash<QString, int> m_players;
    QSet<QString> m_ready;
    QHash<QString, QDateTime> m_started;
};

/** Server facts read from a Mojang version JSON. */
struct ServerDownload
{
    QString jarUrl;
    QString sha1;
    int javaMajor = 8;
};
/** Returns a download with an empty jarUrl when the version has no server. */
ServerDownload parseServerDownload(const QByteArray& versionJson);

/** Key/value pairs of a Java .properties file, in file order. */
QList<QPair<QString, QString>> parseProperties(const QString& text);
/**
 * Returns the file text with the given values set: existing keys are changed
 * in place (keeping comments and order), new keys are appended.
 */
QString updateProperties(const QString& text,
                         const QList<QPair<QString, QString>>& values);

/** Java that fits a Java major version: launcher-managed if possible. */
QString javaForMajor(int major);

/**
 * Java arguments that start the server in dir (after the heap option, before
 * nogui), by its loader. Empty if the files it needs are missing.
 */
QStringList launchArgs(const QString& dir, const QJsonObject& metadata);
/**
 * The newest installer in a Fabric (newest stable) or Quilt (first entry)
 * installer list, or empty.
 */
QString parseLatestInstaller(const QByteArray& json);
/**
 * Jar names in an instance's mods folder that a server with this loader
 * (fabric, quilt, forge, neoforge) needs, one per mod id (the newest
 * version). Fabric and Quilt mods marked client-only are left out.
 */
QStringList serverModFiles(const QString& modsDir, const QString& loader = "fabric");

/** The mod loader for a new server; an empty loader means vanilla. */
struct LoaderSetup
{
    QString loader;  // fabric, quilt, forge or neoforge
    QString loaderVersion;
    QString modsDir;  // the instance's mods folder to copy server mods from
};

/**
 * Creates a server: fetches the version JSON, downloads server.jar, makes
 * sure a fitting Java runtime is installed, installs the mod loader and
 * copies the instance's mods when asked, and accepts the EULA (the user
 * agreed in the dialog). Removes the folder again if anything fails.
 */
class CreateServerTask : public Task
{
    Q_OBJECT
public:
    CreateServerTask(QString dir, QString versionId, QString versionJsonUrl,
                     LoaderSetup loader = {});

protected:
    void executeTask() override;

private:
    void runJob(NetJob::Ptr job, void (CreateServerTask::*next)());
    void versionFetched();
    void jarDownloaded();
    void installLoader();
    void installerListFetched();
    void runInstaller();
    void copyMods();
    void finish();
    void fail(const QString& reason);

    QString m_dir;
    QString m_versionId;
    QString m_versionJsonUrl;
    LoaderSetup m_loader;
    QString m_installer;  // installer jar name in m_dir
    QProcess* m_process = nullptr;
    bool m_installerRetried = false;
    ServerDownload m_download;
    NetJob::Ptr m_job;
    shared_qobject_ptr<JavaRuntime::InstallTask> m_javaTask;
    std::shared_ptr<QByteArray> m_data = std::make_shared<QByteArray>();
};
