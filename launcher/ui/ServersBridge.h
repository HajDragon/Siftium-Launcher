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

#include <QHash>
#include <QObject>
#include <QPair>
#include <QVariantList>
#include <QVariantMap>

class QWidget;
class ServerManager;
class Task;

/**
 * Bridge between the liquid glass Servers page (ui/glass/ServersView.qml)
 * and ServerManager, exposed to QML as `servers`. The playit.gg and
 * create-server flows use regular dialogs on top of `dialogParent`.
 */
class ServersBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)
    Q_PROPERTY(QString pixelFont READ pixelFont CONSTANT)
    /** {state: missing|notRunning|needsLogin|ready|checking, ip, dnsName}. */
    Q_PROPERTY(QVariantMap tailscale READ tailscale NOTIFY tailscaleChanged)
    /** [{preset, ramGb, cpus, storageGb}]: lite, standard, high, ultra. */
    Q_PROPERTY(QVariantList presets READ presets CONSTANT)
    /** This PC: {ramGb, cpus}. */
    Q_PROPERTY(QVariantMap machine READ machine CONSTANT)

public:
    ServersBridge(ServerManager* manager, QWidget* dialogParent);

    /** One map per server: name, version, port, running, shared, tailscale, address,
     * resources {preset, ramGb, cpus, storageGb}, players, maxPlayers, startedAt (ms since epoch, 0 when stopped). */
    QVariantList list() const;
    QVariantMap tailscale() const
    {
        return m_tailscale;
    }
    QVariantList presets() const;
    QVariantMap machine() const;
    /** file: URL of the Minecrafter font in <data dir>/fonts, or empty. */
    QString pixelFont() const;

    Q_INVOKABLE QString log(const QString& name) const;
    Q_INVOKABLE void start(const QString& name);
    Q_INVOKABLE void stop(const QString& name);
    Q_INVOKABLE void command(const QString& name, const QString& command);
    Q_INVOKABLE void openFolder(const QString& name);
    Q_INVOKABLE void copy(const QString& text);
    Q_INVOKABLE void setShared(const QString& name, bool share);
    Q_INVOKABLE void linkAgain();
    Q_INVOKABLE void setTailscale(const QString& name, bool share);
    /** Runs `tailscale status --json` in the background. */
    Q_INVOKABLE void refreshTailscale();
    Q_INVOKABLE void setResources(const QString& name, int ramGb, int cpus,
                                  int storageGb);
    /** Size of the server's folder in GB. */
    Q_INVOKABLE double diskUsage(const QString& name) const;
    /** Returns the new server's name, empty if cancelled or failed. */
    Q_INVOKABLE QString createServer();
    /** Asks for confirmation, then deletes the server. False if cancelled. */
    Q_INVOKABLE bool removeServer(const QString& name);
    /** [{key, value}] from server.properties, empty if it doesn't exist. */
    Q_INVOKABLE QVariantList properties(const QString& name) const;
    Q_INVOKABLE bool saveProperties(const QString& name,
                                    const QVariantList& values);

signals:
    void listChanged();
    void logAppended(const QString& name, const QString& text);
    void tailscaleChanged();

private:
    bool loadVersions();
    /** Sets up playit.gg as needed; returns the public address or empty. */
    QString shareOnline(const QString& name, QString* error);
    /** Links Siftium to playit.gg, again replaces the current link. */
    bool linkPlayit(QString* error, bool again);
    /** Runs a task in a progress dialog, takes ownership of it. */
    bool runTask(Task* task, QString* error);

    ServerManager* m_manager;
    QWidget* m_parent;
    /** Release id and version JSON url, newest first. */
    QList<QPair<QString, QString>> m_versions;  // releases: id, JSON url
    QHash<QString, QString> m_otherVersions;  // snapshots etc.: id -> url
    QVariantMap m_tailscale{{"state", "checking"}};
};
