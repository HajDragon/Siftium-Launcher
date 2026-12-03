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

#include "EditorBridge.h"

#include <QAbstractItemView>
#include <QAction>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QTreeView>

#include "Application.h"
#include "InstanceList.h"
#include "InstancePageProvider.h"
#include "ui/pages/BasePage.h"

// The page's main list view, by the names Siftium's .ui files give them.
static const QStringList VIEW_NAMES = {"treeView", "packageView",
                                       "worldTreeView", "serversView",
                                       "listView"};
// Shown in the classic window for now.
static const QStringList CLASSIC_PAGES = {"gameoptions"};
// Forms: shown in glass by SettingsBridge, which also applies them.
static const QStringList FORM_PAGES = {"settings", "storage"};

EditorBridge::EditorBridge(QWidget* host) : QObject(host), m_host(host)
{
}

EditorBridge::~EditorBridge()
{
    close();
}

QString EditorBridge::instanceId() const
{
    return m_instance ? m_instance->id() : QString();
}

QVariantList EditorBridge::pages() const
{
    QVariantList result;
    for (auto page : m_pages)
    {
        if (page->shouldDisplay())
            result << QVariantMap{{"id", page->id()},
                                  {"name", page->displayName()}};
    }
    return result;
}

BasePage* EditorBridge::page(const QString& id) const
{
    for (auto page : m_pages)
    {
        if (page->id() == id)
            return page;
    }
    return nullptr;
}

QWidget* EditorBridge::currentWidget() const
{
    return dynamic_cast<QWidget*>(page(m_current));
}

QAbstractItemView* EditorBridge::currentView() const
{
    auto widget = currentWidget();
    if (!widget)
        return nullptr;
    for (auto& name : VIEW_NAMES)
    {
        if (auto view = widget->findChild<QAbstractItemView*>(name))
            return view;
    }
    return nullptr;
}

QString EditorBridge::kind() const
{
    if (m_current.isEmpty() || CLASSIC_PAGES.contains(m_current))
        return "classic";
    if (FORM_PAGES.contains(m_current))
        return "form";
    if (m_current == "notes")
        return "notes";
    if (m_current == "console" || m_current == "logs")
        return "text";
    return currentView() ? "list" : "classic";
}

void EditorBridge::open(const QString& instanceId, const QString& pageId)
{
    if (m_instance && m_instance->id() == instanceId)
    {
        select(pageId);
        return;
    }
    close();
    m_instance = APPLICATION->instances()->getInstanceById(instanceId);
    if (!m_instance)
        return;

    // The real pages, hidden: they do the work, QML shows them.
    m_pageHost = new QWidget(m_host);
    m_pageHost->hide();
    InstancePageProvider provider(m_instance);
    m_pages = provider.getPages();
    for (auto page : m_pages)
    {
        if (auto widget = dynamic_cast<QWidget*>(page))
            widget->setParent(m_pageHost);
        page->setParentContainer(this);
    }
    emit pagesChanged();
    select(page(pageId) ? pageId : m_pages.value(1, m_pages.value(0))->id());
}

void EditorBridge::close()
{
    for (auto& connection : m_watch)
        disconnect(connection);
    m_watch.clear();
    if (auto current = page(m_current))
        current->closed();
    for (auto page : m_pages)
    {
        // Our hidden copy of a form is stale: SettingsBridge saved it.
        if (!FORM_PAGES.contains(page->id()))
            page->apply();
    }
    m_pages.clear();
    delete m_pageHost;
    m_instance.reset();
    m_current.clear();
    emit pagesChanged();
    emit currentChanged();
    changed();
}

void EditorBridge::select(const QString& pageId)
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
    changed();
    emit textChanged();
}

void EditorBridge::watchCurrent()
{
    for (auto& connection : m_watch)
        disconnect(connection);
    m_watch.clear();
    auto widget = currentWidget();
    if (!widget)
        return;

    auto onChange = [this] { changed(); };
    if (auto view = currentView())
    {
        auto model = view->model();
        m_watch << connect(model, &QAbstractItemModel::dataChanged, this, onChange)
                << connect(model, &QAbstractItemModel::rowsInserted, this, onChange)
                << connect(model, &QAbstractItemModel::rowsRemoved, this, onChange)
                << connect(model, &QAbstractItemModel::modelReset, this, onChange)
                << connect(model, &QAbstractItemModel::layoutChanged, this, onChange)
                << connect(view->selectionModel(), &QItemSelectionModel::selectionChanged,
                           this, onChange);
    }
    for (auto action : widget->findChildren<QAction*>())
        m_watch << connect(action, &QAction::changed, this, &EditorBridge::actionsChanged);

    // Logs can scroll fast: tell QML at most four times a second.
    auto textTimer = new QTimer(m_pageHost);
    textTimer->setSingleShot(true);
    textTimer->setInterval(250);
    m_watch << connect(textTimer, &QTimer::timeout, this, &EditorBridge::textChanged);
    if (auto plain = widget->findChild<QPlainTextEdit*>("text"))
        m_watch << connect(plain, &QPlainTextEdit::textChanged, textTimer,
                           qOverload<>(&QTimer::start));
}

void EditorBridge::changed()
{
    ++m_revision;
    emit rowsChanged();
    emit actionsChanged();
}

// Columns shown as text: visible and titled. Untitled ones hold only a
// checkbox or icon, which the glass list draws itself. Lists without any
// titles (thumbnails) show all columns.
static QList<int> textColumns(QAbstractItemView* view)
{
    QList<int> titled, all;
    auto tree = qobject_cast<QTreeView*>(view);
    auto model = view->model();
    for (int c = 0; c < model->columnCount(); ++c)
    {
        if (tree && tree->isColumnHidden(c))
            continue;
        all << c;
        if (!model->headerData(c, Qt::Horizontal).toString().isEmpty())
            titled << c;
    }
    return titled.isEmpty() ? all : titled;
}

QStringList EditorBridge::columns() const
{
    QStringList result;
    auto view = currentView();
    if (!view)
        return result;
    for (int c : textColumns(view))
        result << view->model()->headerData(c, Qt::Horizontal).toString();
    return result;
}

QVariantList EditorBridge::rows() const
{
    QVariantList result;
    auto view = currentView();
    if (!view)
        return result;
    auto model = view->model();
    auto selection = view->selectionModel();
    auto shown = textColumns(view);
    for (int r = 0; r < model->rowCount(); ++r)
    {
        QStringList cells;
        int checked = -1;
        for (int c = 0; c < model->columnCount(); ++c)
        {
            auto index = model->index(r, c);
            auto check = model->data(index, Qt::CheckStateRole);
            if (check.isValid() && checked < 0)
                checked = check.toInt() == Qt::Checked ? 1 : 0;
            if (shown.contains(c))
                cells << model->data(index).toString();
        }
        result << QVariantMap{
            {"cells", cells},
            {"checked", checked},
            {"selected", selection && selection->isRowSelected(r, {})},
        };
    }
    return result;
}

QVariantList EditorBridge::actions() const
{
    QVariantList result;
    auto widget = currentWidget();
    if (!widget)
        return result;
    // The page's own actions (its toolbar, WideBar, wraps them in buttons),
    // in the order the page declares them.
    for (auto action : widget->findChildren<QAction*>())
    {
        auto text = action->text().remove('&');
        if (!action->objectName().startsWith("action") || text.isEmpty() ||
            action->isSeparator() || !action->isVisible())
            continue;
        result << QVariantMap{{"name", action->objectName()},
                              {"text", text},
                              {"enabled", action->isEnabled()}};
    }
    return result;
}

QString EditorBridge::text() const
{
    auto widget = currentWidget();
    if (!widget)
        return {};
    if (auto notes = widget->findChild<QTextEdit*>("noteEditor"))
        return notes->toPlainText();
    if (auto plain = widget->findChild<QPlainTextEdit*>("text"))
        return plain->toPlainText();
    return {};
}

void EditorBridge::setSelection(const QVariantList& rows)
{
    auto view = currentView();
    if (!view)
        return;
    auto model = view->model();
    QItemSelection selection;
    for (auto& row : rows)
    {
        int r = row.toInt();
        selection.select(model->index(r, 0),
                         model->index(r, model->columnCount() - 1));
    }
    view->selectionModel()->select(selection,
                                   QItemSelectionModel::ClearAndSelect);
    if (!rows.isEmpty())
        view->selectionModel()->setCurrentIndex(
            model->index(rows.last().toInt(), 0),
            QItemSelectionModel::NoUpdate);
}

void EditorBridge::setChecked(int row, bool checked)
{
    auto view = currentView();
    if (!view)
        return;
    auto model = view->model();
    for (int c = 0; c < model->columnCount(); ++c)
    {
        auto index = model->index(row, c);
        if (model->data(index, Qt::CheckStateRole).isValid())
        {
            model->setData(index, checked ? Qt::Checked : Qt::Unchecked,
                           Qt::CheckStateRole);
            return;
        }
    }
}

void EditorBridge::trigger(const QString& actionName)
{
    auto widget = currentWidget();
    auto action = widget ? widget->findChild<QAction*>(actionName) : nullptr;
    if (action && action->isEnabled())
        action->trigger();
}

void EditorBridge::activate(int row)
{
    auto view = currentView();
    if (!view)
        return;
    auto index = view->model()->index(row, 0);
    emit view->doubleClicked(index);
    emit view->activated(index);
}

void EditorBridge::setNotes(const QString& text)
{
    auto widget = currentWidget();
    if (auto notes = widget ? widget->findChild<QTextEdit*>("noteEditor") : nullptr)
    {
        if (notes->toPlainText() != text)
            notes->setPlainText(text);
    }
}

void EditorBridge::openClassic()
{
    if (m_instance)
        APPLICATION->showInstanceWindow(m_instance, m_current);
}

QPixmap EditorBridge::rowPixmap(int row, const QSize& size) const
{
    auto view = currentView();
    if (!view)
        return {};
    auto decoration = view->model()->data(view->model()->index(row, 0),
                                          Qt::DecorationRole);
    if (decoration.canConvert<QIcon>())
        return decoration.value<QIcon>().pixmap(size);
    if (decoration.canConvert<QPixmap>())
        return decoration.value<QPixmap>().scaled(size, Qt::KeepAspectRatio,
                                                  Qt::SmoothTransformation);
    return {};
}

QPixmap EditorBridge::pageIcon(const QString& pageId, const QSize& size) const
{
    auto p = page(pageId);
    return p ? p->icon().pixmap(size) : QPixmap();
}

bool EditorBridge::selectPage(QString pageId)
{
    select(pageId);
    return true;
}

void EditorBridge::refreshContainer()
{
    emit pagesChanged();
}

bool EditorBridge::requestClose()
{
    close();
    return true;
}

QPixmap EditorImageProvider::requestPixmap(const QString& id, QSize* size,
                                           const QSize& requestedSize)
{
    QSize wanted = requestedSize.isValid() ? requestedSize : QSize(128, 128);
    auto parts = id.split('/');
    QPixmap pixmap;
    if (parts.value(0) == "row")
        pixmap = m_editor->rowPixmap(parts.value(1).toInt(), wanted);
    else if (parts.value(0) == "page")
        pixmap = m_editor->pageIcon(parts.value(1), wanted);
    if (size)
        *size = pixmap.size();
    return pixmap;
}
