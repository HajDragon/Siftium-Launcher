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

#include <QList>
#include <QVariant>

class QWidget;

/**
 * Reads a widget form (one of Siftium's settings pages) into plain data for
 * the glass Settings page, and writes values back into the real widgets
 * through their normal setters, so the page's own logic keeps running.
 *
 * A field's id is its index in controls(); it stays valid while the page's
 * visible widgets don't change.
 */
namespace FormWalker {
/** The page's visible controls (and group boxes), in layout order. */
QList<QWidget*> controls(QWidget* page);

/**
 * Sections [{title, tab, id, checkable, checked, enabled, fields}], each
 * field {id, row, type, label, value, enabled, ...}. type is one of toggle,
 * number, choice, text, multiline, button, list, note.
 */
QVariantList walk(QWidget* page);

/** Sets a control's value. False if the id is unknown or it's disabled. */
bool set(QWidget* page, int id, const QVariant& value);

/** Clicks a button. False if the id is unknown or it's disabled. */
bool click(QWidget* page, int id);
}  // namespace FormWalker
