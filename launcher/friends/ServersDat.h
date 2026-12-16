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

#include <QPair>
#include <QString>
#include <QList>

/**
 * Small helpers for a Minecraft instance's multiplayer server list
 * (servers.dat in the game folder), used by friend invites.
 */
namespace ServersDat
{

/** (name, address) of each entry, in order; empty if the file is missing or unreadable. */
QList<QPair<QString, QString>> read(const QString& gameRoot);

/**
 * Puts a server at the top of the list, keeping every other entry and its
 * fields. Does nothing and returns true when the address is already listed.
 * Returns false if the file exists but can't be read, or can't be written.
 */
bool addServer(const QString& gameRoot, const QString& name,
               const QString& address);

}  // namespace ServersDat
