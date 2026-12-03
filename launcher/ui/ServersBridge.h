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

public:
    ServersBridge(ServerManager* manager, QWidget* dialogParent);

    /** One map per server: name, version, port, running, shared, address,
     * players, maxPlayers, startedAt (ms since epoch, 0 when stopped). */
    QVariantList list() const;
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
};
