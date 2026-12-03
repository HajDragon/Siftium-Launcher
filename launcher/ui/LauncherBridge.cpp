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

#include "LauncherBridge.h"

#include <QAction>
#include <QDateTime>
#include <QLocale>

#include "Application.h"
#include "InstanceList.h"
#include "MMCTime.h"
#include "icons/IconList.h"
#include "minecraft/auth/AccountList.h"
#include "ui/MainWindow.h"

LauncherBridge::LauncherBridge(MainWindow* window)
    : QObject(window), m_window(window)
{
    // Instances are discovered after startup too; follow every list change.
    auto list = APPLICATION->instances().get();
    auto changed = [this] { emit instancesChanged(); };
    connect(list, &QAbstractItemModel::rowsInserted, this, changed);
    connect(list, &QAbstractItemModel::rowsRemoved, this, changed);
    connect(list, &QAbstractItemModel::dataChanged, this, changed);
    connect(list, &QAbstractItemModel::modelReset, this, changed);
    connect(list, &InstanceList::instancesChanged, this, changed);

    auto accounts = APPLICATION->accounts().get();
    connect(accounts, &AccountList::defaultAccountChanged, this,
            &LauncherBridge::accountChanged);
    connect(accounts, &AccountList::listChanged, this,
            &LauncherBridge::accountChanged);
}

QVariantList LauncherBridge::instances() const
{
    QVariantList result;
    auto list = APPLICATION->instances();
    for (int i = 0; i < list->count(); ++i)
    {
        auto instance = list->at(i);
        result << QVariantMap{
            {"id", instance->id()},
            {"name", instance->name()},
            {"group", list->getInstanceGroup(instance->id())},
            {"icon", instance->iconKey()},
            {"running", instance->isRunning()},
        };
    }
    return result;
}

void LauncherBridge::setPage(const QString& page)
{
    if (page == m_page)
        return;
    m_page = page;
    emit pageChanged();
}

QString LauncherBridge::account() const
{
    auto account = APPLICATION->accounts()->defaultAccount();
    return account ? account->profileName() : QString();
}

void LauncherBridge::select(const QString& id)
{
    m_window->setSelectedInstanceById(id);
    if (id == m_selected)
        return;
    m_selected = id;
    emit selectedChanged();
}

void LauncherBridge::trigger(const QString& actionName)
{
    auto action = m_window->findChild<QAction*>(actionName);
    if (!action)
    {
        qWarning() << "Glass UI: no action" << actionName;
        return;
    }
    if (action->isEnabled())
        action->trigger();
}

QVariantMap LauncherBridge::details(const QString& id) const
{
    auto instance = APPLICATION->instances()->getInstanceById(id);
    if (!instance)
        return {};
    auto lastLaunch = instance->lastLaunch();
    return {
        {"description", instance->getStatusbarDescription()},
        {"played", instance->totalTimePlayed() > 0
                       ? Time::prettifyDuration(instance->totalTimePlayed())
                       : tr("Never")},
        {"lastPlayed", lastLaunch > 0
                           ? QLocale().toString(
                                 QDateTime::fromMSecsSinceEpoch(lastLaunch),
                                 QLocale::ShortFormat)
                           : tr("Never")},
    };
}

QPixmap InstanceIconProvider::requestPixmap(const QString& id, QSize* size,
                                            const QSize& requestedSize)
{
    QSize wanted = requestedSize.isValid() ? requestedSize : QSize(128, 128);
    auto pixmap = APPLICATION->icons()->getIcon(id).pixmap(wanted);
    if (size)
        *size = pixmap.size();
    return pixmap;
}
