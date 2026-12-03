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

#include "SettingsBridge.h"

#include <QAbstractItemView>
#include <QAbstractButton>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QGroupBox>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QSpinBox>
#include <QTextEdit>
#include <QTimer>

#include "Application.h"
#include "InstanceList.h"
#include "InstancePageProvider.h"
#include "ui/FormWalker.h"
#include "ui/pages/BasePage.h"
#include "ui/pages/BasePageProvider.h"

static const QStringList INSTANCE_FORMS = {"settings", "storage"};

SettingsBridge::SettingsBridge(QWidget* host) : QObject(host), m_host(host)
{
    // Coalesce bursts of widget changes into one re-walk.
    m_changed = new QTimer(this);
    m_changed->setSingleShot(true);
    m_changed->setInterval(50);
    connect(m_changed, &QTimer::timeout, this, [this] {
        watchCurrent();
        refresh();
    });
    // shortcut: labels have no change signal (Storage fills in sizes later),
    // so look once a second; replace with per-label hooks if this shows up.
    m_poll = new QTimer(this);
    m_poll->setInterval(1000);
    connect(m_poll, &QTimer::timeout, this, [this] {
        auto widget = currentWidget();
        if (widget && FormWalker::walk(widget) != m_shown)
            refresh();
    });
}

SettingsBridge::~SettingsBridge()
{
    // The window is going away: save what was changed, but tell nobody
    // (MainWindow is half destroyed when its children are deleted).
    blockSignals(true);
    for (auto page : m_pages)
        page->apply();
    discard();
}

QVariantList SettingsBridge::pages() const
{
    QVariantList result;
    for (auto page : m_pages)
    {
        if (page->shouldDisplay())
            result << QVariantMap{{"id", page->id()}, {"name", page->displayName()}};
    }
    return result;
}

BasePage* SettingsBridge::page(const QString& id) const
{
    for (auto page : m_pages)
    {
        if (page->id() == id)
            return page;
    }
    return nullptr;
}

QWidget* SettingsBridge::currentWidget() const
{
    return dynamic_cast<QWidget*>(page(m_current));
}

void SettingsBridge::refresh()
{
    auto widget = currentWidget();
    m_shown = widget ? FormWalker::walk(widget) : QVariantList();
    emit formChanged();
}

void SettingsBridge::openGlobal(const QString& pageId)
{
    if (!close())  // Keep what the user changed on the open pages.
        return;
    auto provider = APPLICATION->globalSettingsProvider();
    if (!provider)
        return;
    emit APPLICATION->globalSettingsAboutToOpen();
    m_lock = std::make_unique<SettingsObject::Lock>(APPLICATION->settings());
    QList<BasePage*> pages;
    for (auto page : provider->getPages())
    {
        if (page->id() == "accounts")  // Accounts get their own glass page.
            delete page;
        else
            pages << page;
    }
    adopt(pages, pageId);
}

void SettingsBridge::openInstance(const QString& instanceId, const QString& pageId)
{
    if (!close())  // Keep what the user changed on the open pages.
        return;
    auto instance = APPLICATION->instances()->getInstanceById(instanceId);
    if (!instance)
        return;
    InstancePageProvider provider(instance);
    QList<BasePage*> pages;
    for (auto page : provider.getPages())
    {
        if (INSTANCE_FORMS.contains(page->id()))
            pages << page;
        else
            delete page;
    }
    adopt(pages, pageId);
}

void SettingsBridge::adopt(QList<BasePage*> pages, const QString& pageId)
{
    // The real pages, hidden: they do the work, QML shows them.
    m_pageHost = new QWidget(m_host);
    m_pageHost->hide();
    m_pages = pages;
    for (auto page : m_pages)
    {
        if (auto widget = dynamic_cast<QWidget*>(page))
            widget->setParent(m_pageHost);
        page->setParentContainer(this);
    }
    emit pagesChanged();
    select(page(pageId) ? pageId : m_pages.value(0) ? m_pages.value(0)->id() : QString());
    m_poll->start();
}

void SettingsBridge::select(const QString& pageId)
{
    auto next = page(pageId);
    if (!next || pageId == m_current)
        return;
    if (auto previous = page(m_current))
        previous->closed();
    m_current = pageId;
    next->opened();
    watchCurrent();
    emit currentChanged();
    refresh();
}

void SettingsBridge::set(int id, const QVariant& value)
{
    if (auto widget = currentWidget())
    {
        FormWalker::set(widget, id, value);
        m_changed->start();
    }
}

void SettingsBridge::click(int id)
{
    if (auto widget = currentWidget())
    {
        FormWalker::click(widget, id);
        m_changed->start();
    }
}

bool SettingsBridge::close()
{
    if (!isOpen())
        return true;
    for (auto page : m_pages)
    {
        if (!page->apply())
        {
            select(page->id());
            return false;
        }
    }
    bool global = m_lock != nullptr;
    discard();
    if (global)
        emit APPLICATION->globalSettingsClosed();
    return true;
}

void SettingsBridge::discard()
{
    for (auto& connection : m_watch)
        disconnect(connection);
    m_watch.clear();
    m_watched.clear();
    if (auto current = page(m_current))
        current->closed();
    m_poll->stop();
    m_pages.clear();
    delete m_pageHost;
    // Releasing the lock saves the settings file once.
    m_lock.reset();
    m_current.clear();
    emit pagesChanged();
    emit currentChanged();
    refresh();
}

void SettingsBridge::watchCurrent()
{
    for (auto& connection : m_watch)
        disconnect(connection);
    m_watch.clear();
    for (auto& w : m_watched)
    {
        if (w)
            w->removeEventFilter(this);
    }
    m_watched.clear();
    auto widget = currentWidget();
    if (!widget)
        return;

    auto later = [this] { m_changed->start(); };
    // Every widget, not only the walked ones: a hidden one may appear.
    for (auto w : widget->findChildren<QWidget*>())
    {
        w->installEventFilter(this);
        m_watched << w;
        if (auto b = qobject_cast<QAbstractButton*>(w))
            m_watch << connect(b, &QAbstractButton::toggled, this, later);
        else if (auto s = qobject_cast<QSpinBox*>(w))
            m_watch << connect(s, &QSpinBox::valueChanged, this, later);
        else if (auto d = qobject_cast<QDoubleSpinBox*>(w))
            m_watch << connect(d, &QDoubleSpinBox::valueChanged, this, later);
        else if (auto c = qobject_cast<QComboBox*>(w))
            m_watch << connect(c, &QComboBox::currentTextChanged, this, later);
        else if (auto e = qobject_cast<QLineEdit*>(w))
            m_watch << connect(e, &QLineEdit::textChanged, this, later);
        else if (auto g = qobject_cast<QGroupBox*>(w))
            m_watch << connect(g, &QGroupBox::toggled, this, later);
        else if (auto v = qobject_cast<QAbstractItemView*>(w); v && v->selectionModel())
            m_watch << connect(v->selectionModel(), &QItemSelectionModel::currentChanged, this, later);
    }
}

bool SettingsBridge::eventFilter(QObject* watched, QEvent* event)
{
    switch (event->type())
    {
        case QEvent::EnabledChange:
        case QEvent::ShowToParent:
        case QEvent::HideToParent:
            m_changed->start();
            break;
        default:
            break;
    }
    return QObject::eventFilter(watched, event);
}

bool SettingsBridge::selectPage(QString pageId)
{
    if (!page(pageId))
    {
        // Later: switching tabs deletes the page that is asking.
        QTimer::singleShot(0, this, [this, pageId] { emit pageRequested(pageId); });
        return true;
    }
    select(pageId);
    return true;
}

void SettingsBridge::refreshContainer()
{
    m_changed->start();
}

bool SettingsBridge::requestClose()
{
    return close();
}
