# Glass Accounts Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A glass Accounts page (card grid with skin heads and status) and glass Microsoft/Offline/Authlib login cards, replacing the classic Accounts dialog from the rail.

**Architecture:** New `ui/AccountsBridge` (QML name `accounts`) talks to the app's `AccountList` directly; `AccountFaceProvider` serves heads; `ui/glass/AccountsView.qml` renders them. Login runs as `AccountTask`s owned by the bridge, replacing the modal dialogs.

**Tech Stack:** Qt 6 C++/QML (QtQuick only), QtTest, MSYS2 UCRT64 build (see HANDOFF.md).

**Spec:** `docs/superpowers/specs/2026-12-03-glass-accounts-design.md`

## Global Constraints

- Only QtQuick; build controls from `Glass.qml`, `PillButton.qml`, `Chip.qml`, `Field.qml`.
- Segoe UI Variable Text for labels; Minecrafter only for the letter-only heading "ACCOUNTS". Never commit the font.
- Keep: `drmCheck()` gate for Offline/Authlib, Microsoft hidden when `SupportsMSA` missing, macOS Microsoft warning (`BuildConfig.BUILD_PLATFORM == "osx64"`), first added account becomes default.
- Offline name rule from `OfflineLoginDialog`: regex `^[a-zA-Z0-9_]{2,16}$`, unless "ignore guidelines" is on.
- Test suite is 18/18 now; must be 19/19 after. commit only when the user asks; test only in a portable copy, never in `release-stage\Siftium` or `Siftium-App` data.

## Review Focus

- Empty account list: page shows only the Add card, action bar hidden, no crash.
- Account without a profile name (fresh MSA before profile): card shows `accountDisplayString()`.
- Removing the default account: `hasDefault` becomes false, no card keeps the DEFAULT chip.
- Busy (`isActive()`) account: Remove/Default/Refresh/Skin disabled, status "working".
- Offline names: `a` and 17 chars rejected, `Steve_01` accepted, non-ASCII accepted only with ignore-guidelines.
- Cancel Microsoft login mid-flow, then start again: state returns to `idle` then `working`, no stale code, no second account.

---

### Task 1: AccountsBridge data and actions

**Files:**
- Create: `launcher/ui/AccountsBridge.h`, `launcher/ui/AccountsBridge.cpp`, `tests/AccountsBridge_test.cpp`
- Modify: `launcher/CMakeLists.txt` (add both sources next to `ui/ServersBridge.*`, ~line 837/848), `tests/CMakeLists.txt` (`add_test_wrapper(AccountsBridge)`)

**Interfaces:**
- Produces: `class AccountsBridge : public QObject`
  - `AccountsBridge(std::shared_ptr<AccountList> accounts, QWidget* dialogParent)`
  - `Q_PROPERTY(QVariantList list READ list NOTIFY listChanged)`, `bool hasDefault`, `bool supportsMicrosoft` (from `APPLICATION->capabilities()`; false when `APPLICATION` is null, for tests)
  - row map keys: `id, profileName, name, type, status, statusText, isDefault, busy, canRefresh, canSkin, rev`; `status` ∈ `ready|working|offline|expired|error|disabled|unknown` via `static QString statusKey(AccountState)` (Online→ready, Working/Queued→working, Offline→offline, Expired→expired, Errored/Gone→error, Disabled→disabled, Unchecked→unknown)
  - `Q_INVOKABLE void setDefault(id)`, `clearDefault()`, `refresh(id)`, `remove(id)`, `uploadSkin(id)`, `deleteSkin(id)` (the last two copy the `SkinUploadDialog` / `SkinDelete`+`ProgressDialog` code from `AccountListPage.cpp:321-358`)
  - `Q_INVOKABLE static bool validOfflineName(const QString&, bool ignoreGuidelines)`
  - signal `listChanged()`

- [ ] **Step 1: Write failing tests** in `AccountsBridge_test.cpp` (QTEST_GUILESS_MAIN, `AccountList` with `MinecraftAccount::createOffline("Steve")` accounts added via `addAccount`): `statusKey_maps_all_states` (every `AccountState` → the key above); `validOfflineName_rules` (`"a"` false, 17×`a` false, `"Steve_01"` true, `"Ünï"` false, `"Ünï"` with ignore true, `""` false even with ignore); `rows_have_expected_fields` (two accounts, default set on first: row 0 `isDefault`, `type`, `profileName=="Steve"`, `canRefresh==false` for offline, `canSkin==false`); `remove_default_clears_flag` (remove default → `hasDefault` false, list size 1, `listChanged` emitted); `empty_list` (`list().isEmpty()`, `hasDefault==false`).
- [ ] **Step 2: Run, expect build failure/FAIL:** build command from HANDOFF (`cmake -S . -B build` first, then `ctest --test-dir build -R AccountsBridge --output-on-failure`).
- [ ] **Step 3: Implement the bridge.** Rebuild `m_list` on `AccountList::listChanged/listActivityChanged/defaultAccountChanged`; lookup accounts by `internalId()`; `rev` is an incrementing counter bumped on every rebuild so the face URL refreshes; row `profileName` falls back to `accountDisplayString()` when empty; enabled flags exactly as `AccountListPage::updateButtonStates` (`!isActive()`, plus `!isOffline()` for refresh/skin).
- [ ] **Step 4: Run tests, expect all `AccountsBridge` tests PASS.**

### Task 2: Face provider and wiring

**Files:**
- Modify: `launcher/ui/AccountsBridge.h/.cpp` (add `class AccountFaceProvider : public QQuickImageProvider`, Pixmap type), `launcher/ui/MainWindow.cpp` `setupGlassUi()` (~line 1360), `launcher/ui/LauncherBridge.cpp` (accept page `"accounts"` if `setPage` whitelists pages)
- Test: `tests/AccountsBridge_test.cpp`

**Interfaces:**
- Produces: `AccountFaceProvider(AccountsBridge*)`, registered as `image://accountface/<id>/<rev>`; context property `accounts`; `AccountsBridge::account(const QString& id) const -> MinecraftAccountPtr` (public, used by provider).

- [ ] **Step 1: Failing test** `face_provider_returns_image_for_known_id_and_empty_for_unknown`: `requestPixmap("<id>/1", &size, {})` is non-null for the offline account (getFace returns its placeholder), null for `"nope/1"`.
- [ ] **Step 2: Run, FAIL.**
- [ ] **Step 3: Implement** `requestPixmap` (id = text before first `/`) and register provider + `accounts` context property in `setupGlassUi()` using `APPLICATION->accounts()`.
- [ ] **Step 4: Run, PASS; full build still links.**

### Task 3: Login runner (Offline, Authlib, Microsoft)

**Files:**
- Modify: `launcher/ui/AccountsBridge.h/.cpp`; Test: `tests/AccountsBridge_test.cpp`

**Interfaces:**
- Produces on `AccountsBridge`: properties `loginState` (`"idle"|"working"|"code"|"error"`), `loginMessage`, `loginUri` (QString), `loginCode`, `loginExpires` (int seconds), all with one `loginChanged()` signal; invokables `startMicrosoft()`, `addOffline(const QString& name, bool ignoreGuidelines)`, `addAuthlib(url, email, password)`, `cancelLogin()`, `openLoginUri()` (`DesktopServices::openUrl` + clipboard code), `resetLogin()` (state → idle). Signal `loginSucceeded()`.
- Consumes: `MinecraftAccount::createOffline/createAuthlibInjectorFromUsername/createBlankMSA`, `login(password)`, `loginMSA()`, `AccountTask::showVerificationUriAndCode/hideVerificationUriAndCode`, `Task::status/failed/succeeded`.

- [ ] **Step 1: Failing tests:** `addOffline_adds_account_and_becomes_default_when_first` (list size 1, `hasDefault`, `loginSucceeded` emitted — use `QSignalSpy::wait`); `addOffline_second_does_not_change_default`; `addOffline_invalid_name_sets_error_and_adds_nothing` (`"a"` → `loginState=="error"`, message non-empty, list unchanged); `cancel_then_restart_resets_state` (`startMicrosoft` can't run headless, so drive the runner through an internal `setLoginState` seam: after `cancelLogin()` state is `idle` and `loginCode` empty).
- [ ] **Step 2: Run, FAIL.**
- [ ] **Step 3: Implement.** One private `runLogin(MinecraftAccountPtr, shared_qobject_ptr<AccountTask>)` connects status→`loginMessage`, failed→state error with reason, succeeded→`addAccount` (+`setDefaultAccount` if `count()==1`), `loginSucceeded`; Microsoft code signal sets state `code`, `loginUri/Code/Expires`, and the hide signal returns to `working`. `cancelLogin()` disconnects and drops the task, state `idle`. Offline name check reuses `validOfflineName`; Offline/Authlib first check `m_accounts->drmCheck()` and set the same error text as the page ("You must add a Microsoft account that owns Minecraft before you can add an offline account…"). Microsoft on `osx64` sets the macOS error text from `AccountListPage.cpp:191`.
- [ ] **Step 4: Run, PASS.**

### Task 4: AccountsView.qml – grid, status, action bar, rail

**Files:**
- Create: `launcher/ui/glass/AccountsView.qml`
- Modify: `launcher/ui/glass/MainView.qml` (rail entry `{ label: "ACCOUNTS", glyph: "☺", page: "accounts" }` at line 83; add a `Loader` like servers at line ~459 with `active: launcher.page === "accounts"`; make `page === "accounts"` leave Settings/instance the same way as the others), `launcher/CMakeLists.txt` (add `ui/glass/AccountsView.qml` to the qrc list near line 1116)

**Interfaces:** consumes `accounts.list`, `accounts.hasDefault`, actions from Task 1. Produces `signal addRequested()` handled in Task 5.

- [ ] **Step 1: Build the view** as in the spec: `GridView`-like flow of `Glass` cards (same sizing/hover feel as Library cards), head `Image { source: "image://accountface/" + id + "/" + rev; smooth: false }`, name, account name, type `Chip`, status dot + text coloured per status key (green Ready, amber working/unknown, red expired/error/disabled, grey offline), DEFAULT `Chip`; trailing "+ Add account" card; selection highlights a card; action bar `PillButton`s (Make default, Refresh, Upload skin, Delete skin, Remove with a glass confirm, No default) enabled from `busy/canRefresh/canSkin`; empty list → only Add card. Heading "ACCOUNTS" in the pixel font.
- [ ] **Step 2: Build, launch a portable test copy** (see HANDOFF; copy `fabric-test`, never real data), screenshot the page with offline accounts added via the old dialog or `siftium.cfg`/`accounts.json` fixtures in the test copy; check `Siftium-0.log` has no `Glass UI:` errors.
- [ ] **Step 3: Verify** each Review Focus line about the list (empty, no profile, remove default, busy) in the running app.

### Task 5: Add-account and login cards

**Files:** Modify `launcher/ui/glass/AccountsView.qml` (overlay cards inside the file; split into `AccountLogin.qml` only if the file passes ~500 lines, then add it to the qrc list)

- [ ] **Step 1: Implement** the overlay: chooser card (Microsoft hidden when `!accounts.supportsMicrosoft`, Offline, Authlib) → Microsoft card (state/message, `loginUri` as selectable text, "Open & copy code" → `accounts.openLoginUri()`, countdown bar from `loginExpires`, Cancel → `cancelLogin()`); Offline card (`Field` for name, "Ignore username guidelines" check, Add disabled until `validOfflineName`); Authlib card (URL, email, password with echo hidden). Errors show red from `loginMessage` while `loginState==="error"`; `loginSucceeded` closes the overlay; closing the overlay always calls `resetLogin()`.
- [ ] **Step 2: Verify in the test copy:** add an Offline account (name rules, becomes default when first), Authlib with a bogus URL shows a red error and stays open, Microsoft card shows code/link/countdown and Cancel works then restart gives a fresh code. Do not complete a real Microsoft sign-in unless the user agrees.

### Task 6: Full check and HANDOFF

- [ ] **Step 1:** Run the HANDOFF build + `ctest --test-dir build`; expect **19/19**.
- [ ] **Step 2:** Update `HANDOFF.md`: Accounts done (AccountsBridge, face provider, AccountsView), what was verified, gaps (skin upload/delete, profile dialogs native; real Microsoft sign-in untested unless done), next step is item 3 (new instance dialog and browsers).
- [ ] **Step 3:** Tell the user what changed; commit only when asked.
