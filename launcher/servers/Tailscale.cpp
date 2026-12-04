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

#include "Tailscale.h"

#include <QFileInfo>
#include <QHostAddress>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>

namespace Tailscale {

QString executable()
{
    auto path = QStandardPaths::findExecutable("tailscale");
    if (!path.isEmpty())
        return path;
#ifdef Q_OS_WIN
    // The Windows installer doesn't always put the CLI on PATH.
    QString fallback = "C:/Program Files/Tailscale/tailscale.exe";
#elif defined(Q_OS_MACOS)
    QString fallback = "/Applications/Tailscale.app/Contents/MacOS/Tailscale";
#else
    QString fallback;
#endif
    return !fallback.isEmpty() && QFileInfo(fallback).isExecutable() ? fallback : QString();
}

Status parseStatus(const QByteArray& json)
{
    Status status;
    auto doc = QJsonDocument::fromJson(json);
    if (!doc.isObject())
    {
        status.state = State::NotRunning;
        return status;
    }
    auto root = doc.object();
    auto backend = root.value("BackendState").toString();
    if (backend != "Running")
    {
        status.state = backend == "Stopped" ? State::NotRunning : State::NeedsLogin;
        return status;
    }
    auto self = root.value("Self").toObject();
    for (auto value : self.value("TailscaleIPs").toArray())
    {
        QHostAddress address(value.toString());
        if (address.protocol() == QAbstractSocket::IPv4Protocol)
        {
            status.ip = address.toString();
            break;
        }
    }
    status.dnsName = self.value("DNSName").toString();
    if (status.dnsName.endsWith('.'))
        status.dnsName.chop(1);
    status.state = status.ip.isEmpty() ? State::NeedsLogin : State::Ready;
    return status;
}

}  // namespace Tailscale
