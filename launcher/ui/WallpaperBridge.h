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
#include <QVariantList>

#include "settings/SettingsObject.h"

/**
 * The backdrop behind the liquid glass, exposed to QML as `wallpaper`:
 * the Siftium night sky ("sky"), a bundled wallpaper (id from
 * wallpapers.json) or the user's own image ("custom").
 */
class WallpaperBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList list READ list NOTIFY changed)
    Q_PROPERTY(QString current READ current NOTIFY changed)
    Q_PROPERTY(QString source READ source NOTIFY changed)
    Q_PROPERTY(double dim READ dim NOTIFY changed)
    Q_PROPERTY(double blur READ blur NOTIFY changed)
    Q_PROPERTY(QString lastError READ lastError NOTIFY changed)

public:
    WallpaperBridge(SettingsObjectPtr settings, const QString& dataRoot,
                    QObject* parent);

    /** Rows: id, name, author, thumb, source. "sky" first, "custom" last. */
    QVariantList list() const;
    QString current() const;
    /** qrc or file URL of the image; empty for the night sky. */
    QString source() const;
    double dim() const;
    double blur() const;
    QString lastError() const { return m_lastError; }

    Q_INVOKABLE void setCurrent(const QString& id);
    Q_INVOKABLE void setDim(double value);
    Q_INVOKABLE void setBlur(double value);
    /** Asks for an image file and imports it. */
    Q_INVOKABLE void pickCustom();
    /** Deletes the user's own image (the copy in the data folder). */
    Q_INVOKABLE void removeCustom();
    bool importFile(const QString& path, QString* error = nullptr);

signals:
    void changed();

private:
    QString customPath() const;
    QVariantMap row(const QString& id) const;

    SettingsObjectPtr m_settings;
    QString m_dir;
    QVariantList m_bundled;
    QString m_lastError;
};
