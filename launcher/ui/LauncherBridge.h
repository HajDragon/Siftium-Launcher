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

#include <QObject>
#include <QQuickImageProvider>
#include <QVariantList>

class MainWindow;

/**
 * Bridge between the liquid glass main window (ui/glass/MainView.qml) and
 * MainWindow, exposed to QML as `launcher`. Selection and every action go
 * through MainWindow's existing (hidden) instance view and QActions, so the
 * glass UI reuses all of their logic.
 */
class LauncherBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList instances READ instances NOTIFY instancesChanged)
    Q_PROPERTY(QString selected READ selected NOTIFY selectedChanged)
    Q_PROPERTY(QString page READ page WRITE setPage NOTIFY pageChanged)
    Q_PROPERTY(QString account READ account NOTIFY accountChanged)

public:
    explicit LauncherBridge(MainWindow* window);

    /** One map per instance: id, name, group, icon, running. */
    QVariantList instances() const;
    QString selected() const
    {
        return m_selected;
    }
    QString page() const
    {
        return m_page;
    }
    void setPage(const QString& page);
    /** Default account's player name, empty when there is none. */
    QString account() const;

    Q_INVOKABLE void select(const QString& id);
    /** Triggers MainWindow's QAction with this object name, if enabled. */
    Q_INVOKABLE void trigger(const QString& actionName);
    /** description, played, lastPlayed for one instance. */
    Q_INVOKABLE QVariantMap details(const QString& id) const;

signals:
    void instancesChanged();
    void selectedChanged();
    void pageChanged();
    void accountChanged();

private:
    MainWindow* m_window;
    QString m_selected;
    QString m_page = "library";
};

/** "image://instanceicon/<key>": the launcher's instance icons for QML. */
class InstanceIconProvider : public QQuickImageProvider
{
public:
    InstanceIconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap)
    {
    }
    QPixmap requestPixmap(const QString& id, QSize* size,
                          const QSize& requestedSize) override;
};
