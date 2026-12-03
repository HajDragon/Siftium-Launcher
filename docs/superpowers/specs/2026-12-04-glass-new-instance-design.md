# Glass New Instance (and the pack browsers) (design)

## Intent
"New instance" and "Import" still open the classic Qt `NewInstanceDialog`. Move
them into the glass UI, together with the modpack browsers inside them
(Modrinth, CurseForge, FTB, ATLauncher, Technic, legacy FTB), so creating an
instance never leaves the glass design. The mod/resource browsers (the
"Download mods" dialogs) are the next spec, after this one.

## Goals
- A glass "New instance" page opened from NEW INSTANCE and IMPORT (IMPORT starts
  on the Import source). Left: source list. Right: that source's content.
  Bottom bar: name, group, icon, CREATE / CANCEL.
- Sources: Vanilla (Minecraft version + loader), Import (URL or zip), and the
  five pack platforms (search, sort, list with logo, description, version).
- Same behaviour as today: placeholder name from the chosen pack/version, icon
  and group choices, the same `InstanceTask`s, same progress and error handling.
- Works with `siftium://`-style import URLs the dialog already accepts.

## Non-goals
- No change to how instances are created, to the platform APIs, or caches.
- The classic dialog stays in the code as the fallback (not deleted).
- The mod/resource downloaders are not part of this spec.

## Approaches
1. **Keep the classic pages alive but hidden; a bridge reads them** (chosen).
   `NewInstanceDialog` is built hidden as the machinery (like the hidden
   Settings pages). Every pack page has the same widgets (`packView`,
   `searchEdit`, `sortByBox`, `versionSelectionBox`, `packDescription`; Vanilla
   has `versionList`/`loaderVersionList` and filters). A `NewInstanceBridge`
   exposes each page's model, search, sort, version choices and description to
   QML, and calls the same slots (`suggestCurrent`, `setSuggestedPack`).
   Smallest rewrite, all platform logic reused, 7000 lines untouched.
2. Rewrite each platform's models in new C++ bridges: cleaner, but re-implements
   every API client and is risky for a launcher that already works.
3. Embed the Qt widget dialog in the glass window: not glass; rejected.

## Design
- `ui/NewInstanceBridge.{h,cpp}` (`newInstance`): owns the hidden
  `NewInstanceDialog`; `sources` (id, name, kind), `currentSource`, per-source
  `rows` (name, icon via `image://packlogo/...`, subtitle), `select(row)`,
  `search(text)`, `sortOptions/setSort`, `versions/setVersion`, `description`,
  `name/placeholder/group/groups/icon`, `canCreate`, `create()`, `cancel()`.
  Vanilla: version list with release/snapshot/etc filters and the loader
  choice. Import: URL field and browse button.
- Create runs `NewInstanceDialog::accept()` machinery (`extractTask`) through the
  existing `MainWindow::on_actionAddInstance_triggered` path, so progress dialogs
  and errors stay the same until the progress dialog itself is ported.
- QML: `NewInstanceView.qml` (page "newinstance" in `MainView`), reusing Glass,
  PillButton, Field and the icon picker tiles.
- Tests (QtTest): source list contents; Vanilla version filter and selection;
  Import URL validation; `create()` blocked without a selection; a fake pack
  page proves the bridge forwards search/sort/version/description.

## Constraints
- QtQuick only; fonts as in HANDOFF; no PolyMC in new code.
- Network-backed pages can't be tested offline: the real platforms are verified
  by hand in the portable copy, per platform.
- Order inside this spec: Vanilla + Import first (commit-sized), then each
  platform page, one at a time, each verified before the next.

## Left to the builder
List layout (grid vs rows), logo caching (reuse `LogoCache`), keyboard focus.
