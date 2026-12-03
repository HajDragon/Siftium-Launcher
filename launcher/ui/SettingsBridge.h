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
#include <QPointer>
#include <QVariantList>
#include <memory>

#include "settings/SettingsObject.h"
#include "ui/pages/BasePageContainer.h"

class BasePage;
class QTimer;
class QWidget;

/**
 * Bridge between the glass Settings page (SettingsView.qml) and Siftium's
 * settings pages, exposed to QML as `settingsForm`. The real pages are
 * created hidden; FormWalker shows their controls to QML and writes
 * changes back into them, and closing applies them like PageDialog does.
 */
class SettingsBridge : public QObject, public BasePageContainer
{
    Q_OBJECT
    Q_PROPERTY(bool open READ isOpen NOTIFY pagesChanged)
    Q_PROPERTY(QVariantList pages READ pages NOTIFY pagesChanged)
    Q_PROPERTY(QString current READ current NOTIFY currentChanged)
    Q_PROPERTY(QVariantList form READ form NOTIFY formChanged)

public:
    explicit SettingsBridge(QWidget* host);
    ~SettingsBridge() override;

    bool isOpen() const
    {
        return !m_pages.isEmpty();
    }
    /** [{id, name}] of the open pages. */
    QVariantList pages() const;
    QString current() const
    {
        return m_current;
    }
    /** FormWalker::walk() of the current page. */
    QVariantList form() const
    {
        return m_shown;
    }

    /** The launcher's global settings (without Accounts). */
    Q_INVOKABLE void openGlobal(const QString& pageId);
    /** An instance's `settings` and `storage` pages. */
    Q_INVOKABLE void openInstance(const QString& instanceId, const QString& pageId);
    Q_INVOKABLE void select(const QString& pageId);
    Q_INVOKABLE void set(int id, const QVariant& value);
    Q_INVOKABLE void click(int id);
    /**
     * Applies every page and closes them. If a page refuses (invalid
     * values), shows that page, stays open and returns false.
     */
    Q_INVOKABLE bool close();

    // BasePageContainer
    bool selectPage(QString pageId) override;
    void refreshContainer() override;
    bool requestClose() override;

    bool eventFilter(QObject* watched, QEvent* event) override;

signals:
    void pagesChanged();
    void currentChanged();
    void formChanged();
    /** A page asked to show a page that isn't one of ours (e.g. "mods"). */
    void pageRequested(const QString& pageId);

private:
    void adopt(QList<BasePage*> pages, const QString& pageId);
    void discard();
    BasePage* page(const QString& id) const;
    QWidget* currentWidget() const;
    void watchCurrent();
    /** Walks the current page once and tells QML. */
    void refresh();

    QWidget* m_host;
    QPointer<QWidget> m_pageHost;
    QList<BasePage*> m_pages;
    QString m_current;
    std::unique_ptr<SettingsObject::Lock> m_lock;
    QList<QMetaObject::Connection> m_watch;
    QList<QPointer<QWidget>> m_watched;
    QTimer* m_changed;
    QTimer* m_poll;
    QVariantList m_shown;
};
