# Glass Settings – design

## Why

Every page of Siftium Launcher gets the liquid glass look. Settings is next
after the instance editor. Today the rail's SETTINGS button opens Siftium's
classic `PageDialog`, and the instance editor sends `settings` / `storage`
to the classic window.

## Goals

- Global settings (Launcher, Minecraft, Java, Language, Custom commands,
  Proxy, External tools, APIs) shown as a glass page inside the main window.
- Instance `settings` and `storage` pages shown in glass inside
  `InstanceView.qml`.
- All existing behaviour kept: validation, enable/disable rules, Java
  detect/test, file pickers, theme/language switching, save semantics.

## Non-goals

- Accounts (next step, has its own dialogs). Stays in the rail as today.
- `gameoptions` instance page (a table) – stays classic.
- Restyling the native dialogs pages open (file picker, Java version list,
  Java test). They open as today.

## Anti-goals

- A second copy of settings logic in QML that can drift from Siftium's.
- A setting that changes in glass but isn't saved, or saved differently
  than the classic dialog would.

## Approaches (user picked layout A)

Layout:
- **A. Rail + sections (picked):** page list on the left, one glass card per
  section on the right, Save at the bottom. Matches Library and the
  instance editor.
- B. One search-first scrolling sheet – fast for experts, busy.
- C. Tile grid that opens pages – launcher-like, extra click per change.

Build (my call):
- **Widget bridge (chosen):** keep the real pages alive and hidden, read
  their controls generically, write changes back into the widgets, save
  with the page's own `apply()`. Same pattern as `EditorBridge`; one bridge
  covers every form page.
- Generic schema over `SettingsObject` – would rewrite all page logic.
- Hand-written QML per page – most polish, most work; kept as the escape
  hatch for a page the generic form renders badly.

## Design

**`ui/SettingsBridge` (QML name `settingsForm`)**, a `BasePageContainer`
like `EditorBridge`:
- `open(provider)`: global → `APPLICATION`'s global settings provider
  (needs a getter), takes `SettingsObject::Lock` and emits
  `globalSettingsAboutToOpen`; instance → the `settings` and `storage`
  pages of `InstancePageProvider`.
- `pages`: `[{id, name}]` (Accounts filtered out of the global list).
- `form` of the current page, built by walking its widget tree in layout
  order:
  - `QTabWidget` tab → heading; `QGroupBox` → section card (checkable
    group box → card with a switch).
  - Fields: `QCheckBox`/`QRadioButton` → toggle, `QSpinBox`/
    `QDoubleSpinBox` → number (min, max, suffix), `QComboBox` → choice
    (items, index, editable), `QLineEdit` → text (password mode kept),
    `QPlainTextEdit`/`QTextEdit` → multiline, `QPushButton` → button,
    `QAbstractItemView` → selectable list (Language page),
    plain `QLabel` → note. Label = form-layout label / buddy / own text.
  - Each field: `{id, type, label, value, enabled, visible, ...}`; `id` is
    its index in the walk, stable while the page lives.
- `set(id, value)` / `click(id)` write into the real widget through its
  normal setter so its own signals fire (enable rules, live previews);
  the bridge watches those widgets and rebuilds the form on change.
- `close()` applies every page (`BasePage::apply()`, same as `PageDialog`
  closing), releases the lock, emits `globalSettingsClosed` so
  `MainWindow` refreshes as today.

**QML**
- `SettingsView.qml`: glass rail of pages (left), scrolling column of
  section cards (right), one `Field` delegate per type, Save pill.
- `MainView.qml`: rail SETTINGS opens page `settings` (SettingsView on
  the global provider) instead of `actionSettings`.
- `InstanceView.qml`: `settings`/`storage` tabs show SettingsView on the
  instance instead of opening classic; remove them from `CLASSIC_PAGES`.
- Fonts as elsewhere: Segoe UI Variable Text for labels, Minecrafter only
  for letter-only headings.

## Left to the builder

- Exact walk rules for odd layouts (Java page's memory row, External tools
  browse buttons beside line edits → put button in the same row).
- If a page renders badly, give it its own QML (escape hatch above).
- Tests: a unit test for the widget walk on a small hand-built form.
