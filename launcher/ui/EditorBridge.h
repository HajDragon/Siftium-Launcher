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
#include <QQuickImageProvider>
#include <QVariantList>

#include "BaseInstance.h"
#include "ui/pages/BasePageContainer.h"

class BasePage;
class QAbstractItemView;
class QWidget;

/**
 * Bridge between the liquid glass instance editor (InstanceView.qml) and
 * Siftium's instance pages, exposed to QML as `editor`. The real pages are
 * created hidden and keep all their logic; this class is their container
 * and shows their list, actions and text to QML.
 */
class EditorBridge : public QObject, public BasePageContainer
{
    Q_OBJECT
    Q_PROPERTY(QString instanceId READ instanceId NOTIFY pagesChanged)
    Q_PROPERTY(QVariantList pages READ pages NOTIFY pagesChanged)
    Q_PROPERTY(QString current READ current NOTIFY currentChanged)
    Q_PROPERTY(QString kind READ kind NOTIFY currentChanged)
    Q_PROPERTY(QStringList columns READ columns NOTIFY rowsChanged)
    Q_PROPERTY(QVariantList rows READ rows NOTIFY rowsChanged)
    Q_PROPERTY(QVariantList actions READ actions NOTIFY actionsChanged)
    Q_PROPERTY(QString text READ text NOTIFY textChanged)
    Q_PROPERTY(int revision READ revision NOTIFY rowsChanged)

public:
    explicit EditorBridge(QWidget* host);
    ~EditorBridge() override;

    QString instanceId() const;
    /** [{id, name}] of the instance's pages, in Siftium's order. */
    QVariantList pages() const;
    QString current() const
    {
        return m_current;
    }
    /** "list", "text", "notes", "form" or "classic" for the current page. */
    QString kind() const;
    QStringList columns() const;
    /** [{cells: [...], checked: -1|0|1, selected}] of the current list. */
    QVariantList rows() const;
    /** [{name, text, enabled}] of the current page's actions. */
    QVariantList actions() const;
    QString text() const;
    int revision() const
    {
        return m_revision;
    }

    Q_INVOKABLE void open(const QString& instanceId, const QString& pageId);
    /** Applies and closes the pages (notes are saved here). */
    Q_INVOKABLE void close();
    Q_INVOKABLE void select(const QString& pageId);
    Q_INVOKABLE void setSelection(const QVariantList& rows);
    Q_INVOKABLE void setChecked(int row, bool checked);
    Q_INVOKABLE void trigger(const QString& actionName);
    Q_INVOKABLE void activate(int row);
    Q_INVOKABLE void setNotes(const QString& text);
    /** Opens the current page in the classic window. */
    Q_INVOKABLE void openClassic();

    /** Decoration (thumbnail/icon) of a row of the current list. */
    QPixmap rowPixmap(int row, const QSize& size) const;
    /** Icon of a page. */
    QPixmap pageIcon(const QString& pageId, const QSize& size) const;

    // BasePageContainer
    bool selectPage(QString pageId) override;
    void refreshContainer() override;
    bool requestClose() override;

signals:
    void pagesChanged();
    void currentChanged();
    void rowsChanged();
    void actionsChanged();
    void textChanged();

private:
    BasePage* page(const QString& id) const;
    QWidget* currentWidget() const;
    QAbstractItemView* currentView() const;
    void watchCurrent();
    void changed();

    QWidget* m_host;
    QPointer<QWidget> m_pageHost;
    InstancePtr m_instance;
    QList<BasePage*> m_pages;
    QString m_current;
    QList<QMetaObject::Connection> m_watch;
    int m_revision = 0;
};

/** "image://editor/row/<n>" and "image://editor/page/<id>". */
class EditorImageProvider : public QQuickImageProvider
{
public:
    explicit EditorImageProvider(EditorBridge* editor)
        : QQuickImageProvider(QQuickImageProvider::Pixmap), m_editor(editor)
    {
    }
    QPixmap requestPixmap(const QString& id, QSize* size,
                          const QSize& requestedSize) override;

private:
    EditorBridge* m_editor;
};
