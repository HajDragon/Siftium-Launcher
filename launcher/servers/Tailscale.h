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
#include <QString>

/** Reads the state of a Tailscale install. Never installs or logs in. */
namespace Tailscale {

enum class State
{
    Missing,
    NotRunning,
    NeedsLogin,
    Ready
};

struct Status
{
    State state = State::Missing;
    QString ip;       // first IPv4 tailnet address, e.g. 100.101.102.103
    QString dnsName;  // MagicDNS name without the trailing dot
};

/** The tailscale CLI, from PATH or the default install folder; empty if none. */
QString executable();

/** Parses `tailscale status --json`. Not JSON means tailscaled isn't reachable. */
Status parseStatus(const QByteArray& json);

}  // namespace Tailscale
