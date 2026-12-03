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

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QString>

#include <memory>
#include <vector>

#include "net/NetJob.h"

/** One optimisation mod and, once resolved, the file to install. */
struct PerformanceMod
{
    QString slug;       // Modrinth project slug
    QString name;
    QString about;      // one line: what it speeds up
    bool available = false;  // a build exists for the chosen version + loader
    QString versionName;
    QString url;
    QString filename;
    QByteArray sha512;  // raw bytes
};

/**
 * The optimisation mods Siftium offers (rendering, game logic, memory,
 * chunk generation). Only the list of projects is fixed: which file to
 * install is asked of Modrinth for the Minecraft version and loader the
 * user picked, so nothing here names a version.
 */
class PerformanceMods : public QObject
{
    Q_OBJECT
public:
    explicit PerformanceMods(QObject* parent = nullptr) : QObject(parent) {}

    /** The built-in projects for a loader ("fabric", "forge" or "neoforge"), none available yet. */
    static QList<PerformanceMod> catalog(const QString& loader);

    /** The built-in list minus `removed` slugs, plus the user's `added` mods. */
    static QList<PerformanceMod> edited(const QString& loader, const QList<PerformanceMod>& added,
                                        const QStringList& removed);

    /** Modrinth search reply -> name, slug and one-line summary of each hit. */
    static QList<PerformanceMod> parseSearch(const QByteArray& reply);

    /**
     * Picks the newest release (else beta, else alpha) of a Modrinth
     * `/project/<slug>/version` reply that is for `mcVersion` and `loader`,
     * and fills the file fields of `mod`. False when there is none.
     */
    static bool resolve(const QByteArray& reply, const QString& mcVersion,
                        const QString& loader, PerformanceMod& mod);

    /** Asks Modrinth about every mod. A newer call replaces a running one. */
    void load(const QString& mcVersion, const QString& loader,
              const QList<PerformanceMod>& added = {}, const QStringList& removed = {});

    /** Looks mods up on Modrinth by name; the answer comes with searched(). */
    void search(const QString& text);
    const QList<PerformanceMod>& hits() const { return m_hits; }
    bool searching() const { return m_searching; }

    const QList<PerformanceMod>& mods() const { return m_mods; }
    bool loading() const { return m_loading; }
    QString error() const { return m_error; }

signals:
    void changed();
    void searched();

private:
    QList<PerformanceMod> m_mods;
    bool m_loading = false;
    QString m_error;
    int m_generation = 0;
    NetJob::Ptr m_job;
    QList<PerformanceMod> m_hits;
    bool m_searching = false;
    int m_searchGeneration = 0;
    NetJob::Ptr m_searchJob;
};
