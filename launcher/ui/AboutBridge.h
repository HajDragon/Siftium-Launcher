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
#include <QString>

/** Facts for the glass About page (ui/glass/AboutView.qml), exposed as `about`. */
class AboutBridge : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString name READ name CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString platform READ platform CONSTANT)
    Q_PROPERTY(QString commit READ commit CONSTANT)
    Q_PROPERTY(QString buildDate READ buildDate CONSTANT)
    Q_PROPERTY(QString channel READ channel CONSTANT)
    Q_PROPERTY(QString url READ url CONSTANT)
    Q_PROPERTY(QString copyright READ copyright CONSTANT)
    Q_PROPERTY(QString description READ description CONSTANT)
    Q_PROPERTY(QString license READ license CONSTANT)

public:
    explicit AboutBridge(QObject* parent);

    QString name() const;
    QString version() const;
    /** "Built for <platform> <arch>[ (Legacy)]" */
    QString platform() const;
    /** Empty when unknown. */
    QString commit() const;
    QString buildDate() const;
    QString channel() const;
    QString url() const;
    QString copyright() const;
    QString description() const;
    QString license() const { return licenseHtml(); }

    /** Siftium's license notice and the wallpaper credit, as rich text. */
    static QString licenseHtml();

    Q_INVOKABLE void aboutQt();
};
