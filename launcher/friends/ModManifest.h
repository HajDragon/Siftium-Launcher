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
#include <QList>
#include <QString>

#include <optional>

/**
 * The list of mods a friend shares for mod sync. Only names and ids travel;
 * each launcher downloads the files itself from Modrinth or CurseForge.
 */
namespace ModManifest
{

constexpr int FORMAT = 1;
constexpr int MAX_MODS = 1000;

struct Mod
{
    QString name;      // display name
    QString file;      // file name in the mods folder, without ".disabled"
    bool enabled = true;
    QString source;    // "modrinth", "curseforge" or "manual" (no known source)
    QString project;   // Modrinth project id or CurseForge project id
    QString version;   // Modrinth version id or CurseForge file id
    QString sha1;      // of the file, when known
    QString slug;      // packwiz slug, local only, not sent

    /** Same mod on the same site, whatever the version. */
    QString key() const;
};

struct Manifest
{
    QString instance;       // instance name, shown to the friend
    QString minecraft;      // e.g. 1.21.4
    QString loader;         // "", fabric, quilt, forge or neoforge
    QString loaderVersion;
    QList<Mod> mods;
};

QJsonObject toJson(const Manifest& manifest);
/** Validates everything; nullopt when the list is malformed or too large. */
std::optional<Manifest> fromJson(const QJsonObject& json);

/**
 * Reads an instance's mods folder: mods with packwiz metadata in
 * mods/.index get their source and ids, other jars become "manual".
 */
QList<Mod> scanModsFolder(const QString& modsDir);

/** Files in the mods folder that have no metadata yet. */
QStringList filesWithoutMetadata(const QString& modsDir);

/** What turns the local mods into the friend's. */
struct Plan
{
    QList<Mod> add;         // friend has it, we don't
    QList<Mod> update;      // both have it, different version (friend's)
    QList<Mod> replaced;    // our copies of `update`, same order
    QList<Mod> disable;     // we have it enabled, friend doesn't
    QList<Mod> manual;      // friend has it, no download source
    int same = 0;           // already identical
    bool isEmpty() const
    {
        return add.isEmpty() && update.isEmpty() && disable.isEmpty() &&
               manual.isEmpty();
    }
};

/** Compares our mods with the friend's. Only the friend's enabled mods count. */
Plan compare(const QList<Mod>& local, const QList<Mod>& remote);

}  // namespace ModManifest
