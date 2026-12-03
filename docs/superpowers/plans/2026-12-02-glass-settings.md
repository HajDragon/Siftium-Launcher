# Glass Settings Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Show global settings and the instance `settings`/`storage` pages as liquid glass forms (layout A: page rail + section cards), driven by Siftium's real pages kept hidden.

**Architecture:** A pure `FormWalker` turns a page widget into a list of sections/fields and writes values back into the real widgets. `SettingsBridge` (QML `settingsForm`) owns the hidden pages, re-walks on change and applies on close. `SettingsView.qml` renders it; `MainView.qml` and `InstanceView.qml` host it.

**Tech Stack:** C++17, Qt 6 Widgets + Qt Quick, Qt Test, CMake/Ninja in MSYS2 UCRT64.

**Spec:** `docs/superpowers/specs/2026-12-02-glass-settings-design.md`

## Global Constraints

- New files carry the `GPL-3.0-only` header "Siftium Launcher" as in `launcher/ui/EditorBridge.h`.
- No settings logic in QML: every change goes through the real widget; saving is `BasePage::apply()` only.
- Accounts page is not shown in glass Settings; `gameoptions` stays classic.
- Labels use `Segoe UI Variable Text`; Minecrafter only for letter-only headings; never commit the Minecrafter font.
- **No git commits** – the user commits only when they ask.
- Build/test: the MSYS2 command in `HANDOFF.md` ("Build, test, install, run"); all existing tests plus the new one must pass.

## Review Focus

1. `apply()` returns false (e.g. invalid Java memory) → glass stays on that page, nothing is lost, the user sees why (the page's own message box). Test: Task 2 manual step 6.
2. A control enabled/disabled by another (e.g. "Use system GLFW" enabling its path field) → glass updates immediately. Test: Task 1 `enableFollowsToggle`.
3. Number typed outside a spin box's range → clamped by the spin box, glass shows the clamped value. Test: Task 1 `setClampsSpin`.
4. Leaving Settings by clicking another rail item (not Save) → settings still applied, like closing the classic dialog. Test: Task 3 manual step 5.
5. Editable combo box (Java path, theme lists) → typed text kept, not just picked items. Test: Task 1 `setEditableCombo`.

---

### Task 1: FormWalker

**Files:**
- Create: `launcher/ui/FormWalker.h`, `launcher/ui/FormWalker.cpp`
- Modify: `launcher/CMakeLists.txt` (add both next to `ui/EditorBridge.cpp`)
- Test: `tests/FormWalker_test.cpp`, `tests/CMakeLists.txt` (`add_test_wrapper(FormWalker)`)

**Interfaces:**
- Produces (namespace `FormWalker`):
  - `QList<QWidget*> controls(QWidget* page)` – walked widgets in walk order; a field's `id` is its index here.
  - `QVariantList walk(QWidget* page)` – sections: `{title: QString, tab: QString, id: int (group box id or -1), checkable: bool, checked: bool, enabled: bool, fields: [field]}`.
  - field: `{id: int, row: int, type: QString, label: QString, value: QVariant, enabled: bool}` plus by type: `number` → `min, max, step, suffix, decimals`; `choice` → `items: QStringList, editable: bool` (value = current text); `text` → `password: bool, placeholder`; `button`/`note` → `text`; `list` → `items: QStringList` (value = selected index).
  - `type` ∈ `toggle` (QCheckBox, QRadioButton → value bool), `number` (QSpinBox, QDoubleSpinBox), `choice` (QComboBox), `text` (QLineEdit), `multiline` (QPlainTextEdit, QTextEdit), `button` (QPushButton, QToolButton), `list` (QAbstractItemView, first column of its model), `note` (QLabel that is nobody's buddy, non-empty text).
  - `bool set(QWidget* page, int id, const QVariant& value)` – false if id unknown or control disabled. Uses the widget's normal setter (`setChecked`, `setValue`, `setCurrentText`/`setEditText`, `setText`, `setPlainText`, selection model `setCurrentIndex`) so its signals fire. Group box ids accept a bool for `setChecked`.
  - `bool click(QWidget* page, int id)` – `QAbstractButton::click()`.

Walk rules (algorithm the tests don't fully pin):
- Recurse through `layout()` items in order, not `findChildren`, so order = visual order. Skip widgets not `isVisibleTo(page)`.
- `QTabWidget`: each tab page walked with `tab = tabText(i)` (skip if the tab bar is hidden, as in CustomCommandsPage – then tab stays as is).
- `QGroupBox` opens a new section (title, checkable, checked); its contents go there. Fields outside any group box go into a section with empty title for the current tab.
- `QFormLayout`: label of a row = the label item's text; `QLabel::buddy()` also gives a label. Strip `&` and trailing `:`.
- `row` = an id shared by fields inside the same `QHBoxLayout` (so browse buttons sit beside their line edit); otherwise unique.

- [ ] **Step 1: Write the failing tests** in `tests/FormWalker_test.cpp` (`QTEST_MAIN`, class `FormWalkerTest`), building a page by hand in each test:
  - `walksFormLayout`: QFormLayout row "Max &memory:" + QSpinBox(512..65536, suffix " MiB") → one section, title `""`, one field `type=="number"`, `label=="Max memory"`, `min==512`, `suffix==" MiB"`.
  - `groupBoxAndTabs`: QTabWidget tabs "Features"/"UI", "Features" holds a checkable QGroupBox "Updates" (checked) with a QCheckBox "Auto-check" → section `{tab:"Features", title:"Updates", checkable:true, checked:true}` whose field label is "Auto-check"; "UI" tab's QComboBox appears in a section with `tab=="UI"`.
  - `skipsHidden`: a hidden QLineEdit is not in `controls()`.
  - `rowsShareHBox`: QLineEdit + QPushButton "Browse" in a QHBoxLayout → same `row`.
  - `setClampsSpin`: `set(spin id, 999999)` → walk value `== 65536`.
  - `enableFollowsToggle`: checkbox `toggled` connected to `lineEdit->setEnabled`; `set(check id, true)` → line edit field `enabled==true`; before that `set(lineEdit id, "x")` returns false.
  - `setEditableCombo`: editable QComboBox items {"a","b"}; `set(id, "custom")` → value `=="custom"`.
  - `clickFiresButton`: `click(button id)` makes a counter connected to `clicked` equal 1.
  - `passwordAndList`: QLineEdit with `Password` echo → `password==true`; QListView on a QStringListModel {"en","nl"}, `set(id, 1)` → value `==1`, `items==["en","nl"]`.

- [ ] **Step 2:** Run the build command; expected: `FormWalker_test` fails to compile/link (no `FormWalker`).

- [ ] **Step 3:** Implement `FormWalker` in `launcher/ui/FormWalker.{h,cpp}` with the interfaces and walk rules above.

- [ ] **Step 4:** Run build + `ctest --test-dir build`; expected: all tests pass, including `FormWalker`.

### Task 2: SettingsBridge

**Files:**
- Create: `launcher/ui/SettingsBridge.h`, `launcher/ui/SettingsBridge.cpp`
- Modify: `launcher/Application.h` (public `std::shared_ptr<GenericPageProvider> globalSettingsProvider() const { return m_globalSettingsProvider; }`), `launcher/CMakeLists.txt`, `launcher/ui/MainWindow.cpp` (`setupGlassUi`: `rootContext()->setContextProperty("settingsForm", new SettingsBridge(this))`; connect `SettingsBridge::closedGlobal` → `MainWindow::globalSettingsClosed`)

**Interfaces:**
- Consumes: `FormWalker::walk/set/click/controls` (Task 1).
- Produces, `class SettingsBridge : public QObject, public BasePageContainer` (ctor `explicit SettingsBridge(QWidget* host)`):
  - `Q_PROPERTY(QVariantList pages ... NOTIFY pagesChanged)` – `[{id, name}]`, `shouldDisplay()` pages only, id `"accounts"` filtered out.
  - `Q_PROPERTY(QString current ... NOTIFY currentChanged)`, `Q_PROPERTY(QVariantList form ... NOTIFY formChanged)` – `FormWalker::walk(current page)`.
  - `Q_PROPERTY(bool open ... NOTIFY pagesChanged)`.
  - `Q_INVOKABLE void openGlobal(const QString& pageId)`; `Q_INVOKABLE void openInstance(const QString& instanceId, const QString& pageId)` (keeps only pages `settings` and `storage`, deletes the rest); `Q_INVOKABLE void select(const QString& pageId)`; `Q_INVOKABLE void set(int id, const QVariant& value)`; `Q_INVOKABLE void click(int id)`; `Q_INVOKABLE bool close()` – applies all pages; if any `apply()` returns false, selects that page, returns false and stays open; else deletes pages, releases lock, emits `closedGlobal()` for global.
  - BasePageContainer overrides: `selectPage` → `select`, `refreshContainer` → re-walk, `requestClose` → `close()`.
  - signal `closedGlobal()`.

- [ ] **Step 1:** Add `globalSettingsProvider()` and implement `openGlobal`/`openInstance` like `EditorBridge::open` (hidden `m_pageHost`, `setParentContainer(this)`, `opened()`/`closed()` on select). Global: `emit APPLICATION->globalSettingsAboutToOpen()` and hold `std::unique_ptr<SettingsObject::Lock>` until close.
- [ ] **Step 2:** Watch the current page: `installEventFilter` on every `FormWalker::controls()` widget for `EnabledChange`, `Show`, `Hide`; connect value signals (`toggled`, `valueChanged`, `currentTextChanged`, `textChanged`, selection `currentChanged`); all go through a 50 ms single-shot timer that emits `formChanged`. Rewatch after each re-walk (controls can appear).
- [ ] **Step 3:** Implement `close()` per the interface; call it from the destructor.
- [ ] **Step 4:** Register in `setupGlassUi`, build; expected: compiles, 18/18 tests pass, app starts without `Glass UI:` errors in `Siftium-0.log`.
- [ ] **Step 5 (Review Focus 1):** In Task 3's verification, set Java max memory below min and press Save → Siftium's warning appears, Settings stays on the Java page with the values kept.

### Task 3: SettingsView.qml and main window

**Files:**
- Create: `launcher/ui/glass/SettingsView.qml`, `launcher/ui/glass/Field.qml`
- Modify: `launcher/CMakeLists.txt` (add both to the `/glass` resources list at ~line 1108), `launcher/ui/glass/MainView.qml`

**Interfaces:**
- Consumes: `settingsForm` (Task 2); `Glass`, `PillButton`, `Chip`, `Sky` components.
- Produces: `SettingsView { property bool showRail: true }` usable from MainView and InstanceView.

- [ ] **Step 1:** `Field.qml` – one delegate keyed on `modelData.type`: toggle → glass switch; number → field + −/+ with suffix; choice → glass dropdown (editable → text input with dropdown); text → input (`echoMode` Password if `password`); multiline → TextArea; button → `PillButton`; list → selectable glass list; note → muted text. Disabled fields at 40 % opacity, non-interactive. Every edit calls `settingsForm.set(modelData.id, value)`; buttons `settingsForm.click(id)`. Fields sharing `row` go in one `RowLayout` (built in SettingsView by grouping).
- [ ] **Step 2:** `SettingsView.qml` – layout A: left glass rail of `settingsForm.pages` (selected highlighted, `settingsForm.select(id)`); right `ScrollView` of section cards (`Glass` slab per section, title heading, switch in header when `checkable` → `settingsForm.set(section.id, checked)`), tab names as small headings between groups; bottom-right `PillButton { accent: true; text: "SAVE" }` → `settingsForm.close()`, then return to the previous page only if it returned true.
- [ ] **Step 3:** `MainView.qml` – rail SETTINGS gets `page: "settings"` instead of `action: "actionSettings"`; on click `settingsForm.openGlobal("launcher-settings")` then `launcher.page = "settings"`; add a `Loader { active: launcher.page === "settings" }` with `SettingsView`. When the page changes away from `"settings"` while `settingsForm.open`, call `settingsForm.close()` (if it returns false, set `launcher.page` back to `"settings"`).
- [ ] **Step 4:** Build, install (HANDOFF commands), launch; expected: every global page (Launcher, Minecraft, Java, Language, Custom commands, Proxy, External tools, APIs) shows its controls; changing theme applies live; Java "Detect"/"Test" open their native dialogs; no `Glass UI:` errors.
- [ ] **Step 5 (Review Focus 4):** Change the "Max memory" value, click LIBRARY in the rail, reopen Settings → value kept; `siftium.cfg` has it.
- [ ] **Step 6:** Any page that renders badly (likely Java): fix in walk rules if general, else note it for a hand-made page and tell the user. Restore any setting changed while testing to its original value (check `siftium.cfg` against a copy taken before testing).

### Task 4: Instance settings and storage in glass

**Files:**
- Modify: `launcher/ui/EditorBridge.cpp` (`CLASSIC_PAGES` = `{"gameoptions"}`; `kind()` returns `"form"` for `settings` and `storage`), `launcher/ui/glass/InstanceView.qml`

**Interfaces:**
- Consumes: `settingsForm.openInstance/close`, `SettingsView { showRail: false }`.

- [ ] **Step 1:** In `InstanceView.qml`, a pane `visible: editor.kind === "form"` hosting `SettingsView { showRail: false }`; when `editor.current` becomes `settings`/`storage` call `settingsForm.openInstance(editor.instanceId, editor.current)`; when leaving, `settingsForm.close()` (stay if false). The hidden EditorBridge copy of these pages must not also `apply()` stale values: in `EditorBridge::close()` skip `apply()` for `settings`/`storage`.
- [ ] **Step 2:** Build, install, launch; expected: instance `26.3` → EDIT → Settings tab shows the instance's Java/memory/window/override sections in glass; Storage shows its sizes; toggling an override checkbox enables its group; leaving and returning keeps values; `instance.cfg` updated. Restore the instance's settings afterwards.
- [ ] **Step 3:** Run the full test suite; expected: all pass. Update `HANDOFF.md` ("Architecture", "Verified", "Next steps": Settings done → Accounts next).
