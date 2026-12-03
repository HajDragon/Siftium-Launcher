# Glass Accounts page and login cards – design

Date 2026-12-03. Status: awaiting approval.

## Intent

The rail's ACCOUNTS entry still opens the classic settings dialog. Replace it
with a glass page, in the same style as Library/Servers/Settings, that shows
every account with its skin head and live status, and move the three login
flows (Microsoft, Offline, Authlib Injector) into glass cards so no classic
modal dialog is needed for adding an account.

## Goals

- Card grid (layout A, chosen by the user): one glass card per account with the
  skin head, profile name, account name, type chip, status dot + text, and a
  DEFAULT chip. A final "+ Add account" card.
- Status colour: green Ready, amber Working/Unchecked, red Expired/Errored/
  Disabled/Gone, grey Offline.
- Action bar under the selected card (like the Library detail panel): Make
  default, Refresh, Upload skin, Delete skin, Remove; plus "No default".
  Enabled states exactly as `AccountListPage::updateButtonStates`.
- Add card: choose Microsoft / Offline / Authlib, then the matching form card.
  - Microsoft: shows status text, the verification link and code with
    "Open & copy code" and a countdown bar (expiresIn), Cancel.
  - Offline: username field with the same validation as `OfflineLoginDialog`
    (regex, 16-char limit, "ignore guidelines" checkbox).
  - Authlib: base URL, email, password; errors shown in red in the card.
- Keep the existing rules: `drmCheck()` gate for Offline/Authlib, Microsoft
  hidden when `SupportsMSA` is missing, macOS warning, first added account
  becomes default.

## Non-goals / anti-goals

- No change to authentication logic or the stored account data.
- Skin upload dialog, profile setup/select and edit-account dialogs stay
  native for now (file picker, rarely used); they're listed in HANDOFF.
- The classic Accounts page in global settings is untouched (still reachable
  from the classic window); no data may be shown or lost differently.

## Approaches considered

1. **Bridge talks to `AccountList` directly (chosen).** `AccountListPage`'s
   handlers are thin wrappers over `AccountList` calls, so a hidden widget page
   would add nothing; `AccountsBridge` calls the same API. Small deviation from
   the HANDOFF pattern, same behaviour.
2. Keep the hidden `AccountListPage` and trigger its QActions. They open the
   modal login dialogs, which is exactly what we want to replace, so this only
   works for Refresh/Default/Remove and would split the logic. Rejected.
3. Embed the old dialogs in the QQuickView. Not feasible with widgets.

## Design

**`ui/AccountsBridge`** (`accounts` in QML), created in
`MainWindow::setupGlassUi()` with the app's `AccountList`:
- `list` (QVariantList, rebuilt on `listChanged`/`listActivityChanged`/
  `defaultAccountChanged`): `id` (internalId), `profileName`, `name`, `type`,
  `status` (`ready|working|offline|expired|error|disabled|unknown`),
  `statusText`, `isDefault`, `busy`, `canRefresh`, `canSkin`, `rev`.
- `supportsMicrosoft`, `hasDefault`.
- Invokables: `setDefault(id)`, `clearDefault()`, `refresh(id)`,
  `remove(id)` (glass confirm in QML first), `uploadSkin(id)`, `deleteSkin(id)`
  (native dialogs, same code as the page).
- Login: properties `loginState` (`idle|working|code|error`), `loginMessage`,
  `loginUri`, `loginCode`, `loginExpires`; invokables `startMicrosoft()`,
  `addOffline(name, ignoreGuidelines)`, `addAuthlib(url, email, password)`,
  `cancelLogin()`, `openLoginUri()` (opens link, copies code),
  `validOfflineName(name, ignore)`. One shared task runner connects
  status/progress/failed/succeeded and, on success, adds the account
  (default if first). `AccountList` stays the single source of truth.
- `AccountFaceProvider` (`image://accountface/<id>/<rev>`) returns
  `getFace()`, scaled with nearest-neighbour in QML (`smooth: false`).

**QML:** `AccountsView.qml` (grid, action bar, add/login cards as overlays on
the page), loaded lazily like `ServersView`. Uses `Glass`, `PillButton`,
`Chip`, `Field` only. Fonts: Segoe UI Variable Text for names and labels,
Minecrafter only for the letter-only "ACCOUNTS" heading. Rail: ACCOUNTS gets
`page: "accounts"`; `MainView.qml` shows the new view.

## Testing

- QtTest `tests/AccountsBridge_test.cpp`: offline-name validation, status
  mapping, row data/enabled states for an `AccountList` with offline accounts,
  first-account-becomes-default, drmCheck gate. Suite must stay green (18 + 1).
- In the running app (portable test copy, not the user's real data): page
  renders, heads and status colours, set default, remove, Offline add, Microsoft
  card shows code/link/countdown and Cancel works. A real Microsoft sign-in is
  only done if the user agrees.

## Left to the builder

Card sizes/spacing and animations (follow Library), exact wording, and how
refresh status updates animate.
