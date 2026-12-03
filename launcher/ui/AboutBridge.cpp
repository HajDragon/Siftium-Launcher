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

#include "AboutBridge.h"

#include <QApplication>

#include "BuildConfig.h"

AboutBridge::AboutBridge(QObject* parent) : QObject(parent) {}

QString AboutBridge::name() const
{
    return BuildConfig.LAUNCHER_NAME;
}

QString AboutBridge::version() const
{
    return BuildConfig.printableVersionString();
}

QString AboutBridge::platform() const
{
    const QString legacy = BuildConfig.LEGACY_BUILD ? tr(" (Legacy)") : "";
    return tr("Built for %1 %2%3")
        .arg(BuildConfig.BUILD_PLATFORM, BuildConfig.BUILD_ARCHITECTURE.join(','),
             legacy);
}

QString AboutBridge::commit() const
{
    return BuildConfig.GIT_COMMIT;
}

QString AboutBridge::buildDate() const
{
    return BuildConfig.BUILD_DATE;
}

QString AboutBridge::channel() const
{
    return BuildConfig.VERSION_CHANNEL;
}

QString AboutBridge::url() const
{
    return BuildConfig.LAUNCHER_GIT;
}

QString AboutBridge::copyright() const
{
    return QString("© 2021-2024 %1").arg(BuildConfig.LAUNCHER_COPYRIGHT);
}

QString AboutBridge::description() const
{
    return tr("A custom launcher that makes managing Minecraft easier by "
              "allowing you to have multiple instances of Minecraft at once.");
}

void AboutBridge::aboutQt()
{
    QApplication::aboutQt();
}

QString AboutBridge::licenseHtml()
{
    return QString(
               "<h3>%1</h3>"
               "<p>Siftium Launcher is free software: you can redistribute it "
               "and/or modify it under the terms of the GNU General Public "
               "License as published by the Free Software Foundation, version "
               "3.</p>"
               "<p>This program is distributed in the hope that it will be "
               "useful, but WITHOUT ANY WARRANTY; without even the implied "
               "warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR "
               "PURPOSE. See the GNU General Public License for more "
               "details.</p>"
               "<p>You should have received a copy of the GNU General Public "
               "License along with this program. If not, see "
               "<a href='https://www.gnu.org/licenses/gpl-3.0.html'>"
               "https://www.gnu.org/licenses/gpl-3.0.html</a>.</p>"
               "<p>Minecraft is a trademark of Mojang AB. Siftium Launcher is "
               "not affiliated with Mojang or Microsoft.</p>"
               "<p>The bundled wallpapers are photos from "
               "<a href='https://www.pexels.com/license/'>Pexels</a>, free to "
               "use. Photographers are credited in "
               "launcher/resources/wallpapers/CREDITS.md.</p>")
        .arg(QObject::tr("Siftium Launcher license"));
}
