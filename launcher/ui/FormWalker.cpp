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

#include "FormWalker.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTabBar>
#include <QTabWidget>
#include <QTextEdit>
#include <QToolButton>

#include <algorithm>
#include <tuple>

namespace {

QString cleanLabel(QString text)
{
    text.replace("&&", "\x01").remove('&').replace("\x01", "&");
    text = text.trimmed();
    if (text.endsWith(':'))
        text.chop(1);
    return text.trimmed();
}

bool isControl(QWidget* w)
{
    return qobject_cast<QAbstractButton*>(w) || qobject_cast<QAbstractSpinBox*>(w) ||
           qobject_cast<QComboBox*>(w) || qobject_cast<QLineEdit*>(w) ||
           qobject_cast<QPlainTextEdit*>(w) || qobject_cast<QTextEdit*>(w) ||
           qobject_cast<QAbstractItemView*>(w);
}

QVariantMap describe(QWidget* w)
{
    QVariantMap f;
    if (auto spin = qobject_cast<QSpinBox*>(w))
    {
        f = {{"type", "number"}, {"value", spin->value()},   {"min", spin->minimum()},
             {"max", spin->maximum()}, {"step", spin->singleStep()},
             {"suffix", spin->suffix()}, {"decimals", 0}};
    }
    else if (auto dspin = qobject_cast<QDoubleSpinBox*>(w))
    {
        f = {{"type", "number"},         {"value", dspin->value()},
             {"min", dspin->minimum()},  {"max", dspin->maximum()},
             {"step", dspin->singleStep()}, {"suffix", dspin->suffix()},
             {"decimals", dspin->decimals()}};
    }
    else if (auto combo = qobject_cast<QComboBox*>(w))
    {
        QStringList items;
        for (int i = 0; i < combo->count(); i++)
            items << combo->itemText(i);
        f = {{"type", "choice"},
             {"value", combo->currentText()},
             {"items", items},
             {"editable", combo->isEditable()}};
    }
    else if (auto edit = qobject_cast<QLineEdit*>(w))
    {
        f = {{"type", "text"},
             {"value", edit->text()},
             {"password", edit->echoMode() != QLineEdit::Normal},
             {"placeholder", edit->placeholderText()}};
    }
    else if (auto plain = qobject_cast<QPlainTextEdit*>(w))
    {
        f = {{"type", "multiline"}, {"value", plain->toPlainText()}};
    }
    else if (auto rich = qobject_cast<QTextEdit*>(w))
    {
        f = {{"type", "multiline"}, {"value", rich->toPlainText()}};
    }
    else if (auto view = qobject_cast<QAbstractItemView*>(w))
    {
        QStringList items;
        if (auto model = view->model())
        {
            for (int i = 0; i < model->rowCount(view->rootIndex()); i++)
                items << model->index(i, 0, view->rootIndex()).data().toString();
        }
        f = {{"type", "list"}, {"value", view->currentIndex().row()}, {"items", items}};
    }
    else if (auto button = qobject_cast<QAbstractButton*>(w))
    {
        bool toggle = qobject_cast<QCheckBox*>(w) || qobject_cast<QRadioButton*>(w);
        if (toggle)
            f = {{"type", "toggle"},
                 {"value", button->isChecked()},
                 {"text", cleanLabel(button->text())},
                 {"radio", qobject_cast<QRadioButton*>(w) != nullptr}};
        else
            f = {{"type", "button"}, {"text", cleanLabel(button->text())}};
    }
    bool readOnly = false;
    if (auto edit = qobject_cast<QLineEdit*>(w))
        readOnly = edit->isReadOnly();
    else if (auto plain = qobject_cast<QPlainTextEdit*>(w))
        readOnly = plain->isReadOnly();
    else if (auto rich = qobject_cast<QTextEdit*>(w))
        readOnly = rich->isReadOnly();
    f["enabled"] = w->isEnabled() && !readOnly;
    return f;
}

/** One pass over the page: the controls and the sections, in layout order. */
struct Walk
{
    QWidget* page;
    QList<QWidget*> controls;
    QVariantList sections;
    QHash<QWidget*, QString> buddyLabels;

    QVariantMap section;
    QVariantList fields;
    QString tab;
    QWidget* visibleRoot;
    int nextRow = 0;
    // A plain label waiting to name the control after it on the same row.
    QString pendingLabel;
    int pendingRow = -1;

    explicit Walk(QWidget* p) : page(p), visibleRoot(p)
    {
        for (auto label : page->findChildren<QLabel*>())
        {
            if (label->buddy())
                buddyLabels[label->buddy()] = cleanLabel(label->text());
        }
        begin({});
        walkLayout(page->layout());
        if (!page->layout())
        {
            for (auto child : page->findChildren<QWidget*>(Qt::FindDirectChildrenOnly))
                walkWidget(child, nextRow++);
        }
        flushPending();
        end();
    }

    void begin(const QVariantMap& header)
    {
        section = header;
        section["tab"] = tab;
        if (!section.contains("title"))
        {
            section["title"] = QString();
            section["id"] = -1;
            section["checkable"] = false;
            section["checked"] = false;
            section["enabled"] = true;
        }
        fields.clear();
    }

    void end()
    {
        if (!fields.isEmpty() || section["id"].toInt() >= 0)
        {
            section["fields"] = fields;
            sections << section;
        }
        fields.clear();
    }

    void flushPending()
    {
        if (!pendingLabel.isEmpty())
        {
            fields << QVariantMap{{"id", -1},       {"row", pendingRow},  {"type", "note"},
                                  {"label", QString()}, {"text", pendingLabel}, {"enabled", true}};
        }
        pendingLabel.clear();
        pendingRow = -1;
    }

    void addField(QWidget* w, int row, QString label)
    {
        auto f = describe(w);
        // Buttons and check boxes show their own text, not a label: a label
        // before them stays visible as a note.
        if (f["type"] == "button" || (f["type"] == "toggle" && !f["text"].toString().isEmpty()))
            flushPending();
        if (label.isEmpty() && pendingRow == row)
            label = pendingLabel;
        if (pendingRow == row)
        {
            pendingLabel.clear();
            pendingRow = -1;
        }
        flushPending();
        if (label.isEmpty())
            label = buddyLabels.value(w);
        if (f["type"] == "toggle")
        {
            // A check box names itself; a label beside it is a heading.
            if (!f["text"].toString().isEmpty())
                label = f["text"].toString();
        }
        f["label"] = label;
        f["id"] = controls.size();
        f["row"] = row;
        controls << w;
        fields << f;
    }

    void walkWidget(QWidget* w, int row, const QString& label = {})
    {
        if (!w || w->isWindow() || !w->isVisibleTo(visibleRoot))
            return;
        if (auto group = qobject_cast<QGroupBox*>(w))
        {
            flushPending();
            end();
            int id = controls.size();
            controls << group;
            begin({{"title", cleanLabel(group->title())},
                   {"id", id},
                   {"checkable", group->isCheckable()},
                   {"checked", group->isChecked()},
                   {"enabled", group->isEnabled()}});
            walkLayout(group->layout());
            flushPending();
            end();
            begin({});
            return;
        }
        if (auto tabs = qobject_cast<QTabWidget*>(w))
        {
            bool named = tabs->tabBar()->isVisibleTo(visibleRoot);
            auto outerTab = tab;
            auto outerRoot = visibleRoot;
            for (int i = 0; i < tabs->count(); i++)
            {
                if (!tabs->isTabVisible(i))
                    continue;
                flushPending();
                end();
                if (named)
                    tab = cleanLabel(tabs->tabText(i));
                begin({});
                visibleRoot = tabs->widget(i);
                walkLayout(visibleRoot->layout());
            }
            visibleRoot = outerRoot;
            flushPending();
            end();
            tab = outerTab;
            begin({});
            return;
        }
        if (auto label = qobject_cast<QLabel*>(w))
        {
            if (label->buddy() || label->text().trimmed().isEmpty())
                return;
            flushPending();
            pendingLabel = cleanLabel(label->text());
            pendingRow = row;
            return;
        }
        if (isControl(w))
        {
            addField(w, row, label);
            return;
        }
        if (auto scroll = qobject_cast<QScrollArea*>(w))
        {
            if (auto inner = scroll->widget())
            {
                auto outerRoot = visibleRoot;
                visibleRoot = inner;
                walkLayout(inner->layout());
                visibleRoot = outerRoot;
            }
            return;
        }
        walkLayout(w->layout(), row);
    }

    /** row >= 0: everything in this layout shares that row. */
    void walkLayout(QLayout* layout, int row = -1)
    {
        if (!layout)
            return;
        if (auto form = qobject_cast<QFormLayout*>(layout))
        {
            for (int r = 0; r < form->rowCount(); r++)
            {
                int formRow = row >= 0 ? row : nextRow++;
                QString label;
                if (auto item = form->itemAt(r, QFormLayout::LabelRole); item && item->widget())
                {
                    if (auto l = qobject_cast<QLabel*>(item->widget()); l && l->isVisibleTo(visibleRoot))
                        label = cleanLabel(l->text());
                }
                for (auto role : {QFormLayout::FieldRole, QFormLayout::SpanningRole})
                {
                    auto item = form->itemAt(r, role);
                    if (!item)
                        continue;
                    if (!label.isEmpty())
                    {
                        flushPending();
                        pendingLabel = label;
                        pendingRow = formRow;
                    }
                    walkItem(item, formRow);
                }
            }
            return;
        }
        if (auto grid = qobject_cast<QGridLayout*>(layout))
        {
            // Items come in insertion order; walk them by row, then column.
            QList<std::tuple<int, int, int>> cells;
            for (int i = 0; i < grid->count(); i++)
            {
                int r, c, rs, cs;
                grid->getItemPosition(i, &r, &c, &rs, &cs);
                cells << std::make_tuple(r, c, i);
            }
            std::sort(cells.begin(), cells.end());
            QHash<int, int> rows;
            for (auto [r, c, i] : cells)
            {
                if (!rows.contains(r))
                    rows[r] = row >= 0 ? row : nextRow++;
                walkItem(grid->itemAt(i), rows[r]);
            }
            return;
        }
        bool horizontal = false;
        if (auto box = qobject_cast<QBoxLayout*>(layout))
            horizontal = box->direction() == QBoxLayout::LeftToRight ||
                         box->direction() == QBoxLayout::RightToLeft;
        int shared = row >= 0 ? row : (horizontal ? nextRow++ : -1);
        for (int i = 0; i < layout->count(); i++)
            walkItem(layout->itemAt(i), shared >= 0 ? shared : nextRow++);
    }

    void walkItem(QLayoutItem* item, int row)
    {
        if (auto w = item->widget())
            walkWidget(w, row);
        else if (auto l = item->layout())
            walkLayout(l, qobject_cast<QFormLayout*>(l) || qobject_cast<QGridLayout*>(l) ? -1 : row);
    }
};

QWidget* control(QWidget* page, int id)
{
    auto list = FormWalker::controls(page);
    if (id < 0 || id >= list.size())
        return nullptr;
    auto w = list[id];
    return w->isEnabled() ? w : nullptr;
}

}  // namespace

namespace FormWalker {

QList<QWidget*> controls(QWidget* page)
{
    return Walk(page).controls;
}

QVariantList walk(QWidget* page)
{
    return Walk(page).sections;
}

bool set(QWidget* page, int id, const QVariant& value)
{
    auto w = control(page, id);
    if (!w)
        return false;
    if (auto group = qobject_cast<QGroupBox*>(w))
    {
        if (!group->isCheckable())
            return false;
        group->setChecked(value.toBool());
    }
    else if (auto spin = qobject_cast<QSpinBox*>(w))
        spin->setValue(value.toInt());
    else if (auto dspin = qobject_cast<QDoubleSpinBox*>(w))
        dspin->setValue(value.toDouble());
    else if (auto combo = qobject_cast<QComboBox*>(w))
    {
        int index = combo->findText(value.toString());
        if (index >= 0)
            combo->setCurrentIndex(index);
        else if (combo->isEditable())
            combo->setEditText(value.toString());
        else
            return false;
    }
    else if (auto edit = qobject_cast<QLineEdit*>(w))
    {
        if (edit->isReadOnly())
            return false;
        edit->setText(value.toString());
    }
    else if (auto plain = qobject_cast<QPlainTextEdit*>(w))
    {
        if (plain->isReadOnly())
            return false;
        plain->setPlainText(value.toString());
    }
    else if (auto rich = qobject_cast<QTextEdit*>(w))
    {
        if (rich->isReadOnly())
            return false;
        rich->setPlainText(value.toString());
    }
    else if (auto view = qobject_cast<QAbstractItemView*>(w))
    {
        auto model = view->model();
        if (!model || value.toInt() < 0 || value.toInt() >= model->rowCount(view->rootIndex()))
            return false;
        view->setCurrentIndex(model->index(value.toInt(), 0, view->rootIndex()));
    }
    else if (auto button = qobject_cast<QAbstractButton*>(w); button && button->isCheckable())
        button->setChecked(value.toBool());
    else
        return false;
    return true;
}

bool click(QWidget* page, int id)
{
    auto button = qobject_cast<QAbstractButton*>(control(page, id));
    if (!button)
        return false;
    button->click();
    return true;
}

}  // namespace FormWalker
