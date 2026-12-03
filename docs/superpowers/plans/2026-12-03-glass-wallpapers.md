# Glass Wallpapers Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Users pick the glass backdrop in Settings: the Siftium night sky, one of 20 bundled calm wallpapers, or their own uploaded image, with dim and blur controls.

**Architecture:** A C++ `WallpaperBridge` (context property `wallpaper`) owns the choice and the image import; `Sky.qml` renders either the existing night sky or a wallpaper image with a dim layer; Settings gets a "Backdrop" page in its glass rail. Glass slabs already refract `sky`, so nothing else changes.

**Tech Stack:** Qt 6 C++/QML (QtQuick only), QtTest, qrc resources, WebP.

**Spec:** `docs/superpowers/specs/2026-12-03-glass-wallpapers-design.md`

## Global Constraints

- QtQuick only (no Quick Controls); fonts per HANDOFF (Segoe UI Variable Text, Minecrafter only for letter-only headings, never committed).
- Never write "PolyMC" in new code or docs; say Siftium.
- Never mention Claude in commits/PRs/releases. Commit only when the user asks; ask before pushing. Use the `git-workflow` skill before any GitHub work.
- Free-licence images only (CC0, Unsplash, Pexels); each recorded in `launcher/resources/wallpapers/CREDITS.md`. Downloading needs the user's yes first (list filename, source, size).
- Bundled wallpapers: WebP, about 2560px wide; thumbnails `<id>-thumb.webp` about 320px wide. No animated wallpapers, no online gallery.
- Settings keys: `GlassWallpaper` (string, default `sky`), `GlassWallpaperDim` (0..0.8, default 0.25), `GlassWallpaperBlur` (0..1, default 0).
- Upload accepts jpg, jpeg, png, webp; rejects files over 30 MB or that fail to decode; copy lands in `<APPLICATION->root()>/wallpapers/custom.<ext>`.
- No sparkles/glows/mascot over photos; only `sky` keeps them.
- Verify in the portable copy `fabric-test`, never in `release-stage\Siftium`.

## Review Focus

- Custom image deleted from disk after being chosen: falls back to `sky`, no crash, choice reset.
- Corrupt file renamed `.jpg`: rejected with a message, previous choice kept.
- Huge image (e.g. 12000x8000): loads without freezing the UI (`sourceSize` capped, async).
- Unknown id saved in settings (e.g. from a newer version): falls back to `sky`.
- Bright photo: text on glass stays readable at default dim.

---

### Task 1: WallpaperBridge

**Files:**
- Create: `launcher/ui/WallpaperBridge.h`, `launcher/ui/WallpaperBridge.cpp`, `launcher/resources/wallpapers/wallpapers.json` (starts as `[]`), `tests/WallpaperBridge_test.cpp`
- Modify: `launcher/Application.cpp` (register the three settings next to `IconTheme`, ~line 517), `launcher/CMakeLists.txt` (sources), `tests/CMakeLists.txt` (`add_test_wrapper(WallpaperBridge)`)

**Interfaces:**
- Produces: `class WallpaperBridge : public QObject` with
  `Q_PROPERTY(QVariantList list)`, `QString current`, `QString source` (qrc or `file:///` URL, empty for sky), `double dim`, `double blur`, all NOTIFY `changed()`;
  `Q_INVOKABLE void setCurrent(const QString& id)`, `setDim(double)`, `setBlur(double)`, `Q_INVOKABLE void pickCustom()` (QFileDialog, then `importFile`), `bool importFile(const QString& path, QString* error = nullptr)`;
  constructor `WallpaperBridge(SettingsObjectPtr settings, const QString& dataRoot, QObject* parent)`; `list` rows: `id, name, author, thumb, source`, first row is `sky`, last row `custom` (only if a custom file exists).
- The bridge reads `:/wallpapers/wallpapers.json` (array of `{id,name,author,source}`) and maps id → `qrc:/wallpapers/<id>.webp` / `<id>-thumb.webp`.

- [ ] **Step 1: Write failing tests** in `tests/WallpaperBridge_test.cpp` (use a temp dir as dataRoot and an in-memory settings object): `defaults_to_sky` (`current=="sky"`, `source` empty, `dim==0.25`, `blur==0`); `dim_and_blur_are_clamped` (`setDim(2)` -> 0.8, `setDim(-1)` -> 0, `setBlur(5)` -> 1); `unknown_id_falls_back_to_sky`; `choice_persists_across_instances`; `importFile_copies_valid_image` (generate a PNG with QImage, expect `<root>/wallpapers/custom.png` exists, `current=="custom"`, `source` is a `file:///` URL); `importFile_rejects_non_image` (text file named `.jpg` -> false, error non-empty, `current` unchanged); `importFile_rejects_over_30MB`; `importing_again_replaces_old_custom` (png then jpg leaves one `custom.*`); `missing_custom_falls_back_to_sky` (delete the file, new bridge -> `current=="sky"`).
- [ ] **Step 2:** Build and run `ctest -R WallpaperBridge`; expect link failure / FAIL.
- [ ] **Step 3: Implement** the class per Interfaces. Decode check with `QImageReader` (`canRead`, `read`); remove any `custom.*` before copying; `source` of `custom` is `QUrl::fromLocalFile(path).toString()`; emit `changed()` on every mutation.
- [ ] **Step 4:** Run the whole suite (`ctest`); expect 20/20.
- [ ] **Step 5: Commit** (only when the user asks).

### Task 2: Render the backdrop in Sky.qml

**Files:**
- Modify: `launcher/ui/glass/Sky.qml`, `launcher/ui/MainWindow.cpp` (`setupGlassUi`: create `WallpaperBridge(APPLICATION->settings(), APPLICATION->root(), this)`, expose as `wallpaper`), `launcher/CMakeLists.txt` (qrc `wallpapers` prefix `/wallpapers` with `wallpapers.json`)

**Interfaces:**
- Consumes: `wallpaper.source`, `wallpaper.dim`, `wallpaper.blur` from Task 1.
- Produces: `Sky` shows the existing night sky when `wallpaper.source === ""`; otherwise a cropped `Image` (`asynchronous`, `sourceSize` capped at `Qt.size(width, height)`), a `MultiEffect` blur when `wallpaper.blur > 0`, and a black `Rectangle` at `opacity: wallpaper.dim`. Sparkles, glow layer and mascot are `visible` only for sky.

- [ ] **Step 1:** Wire the bridge in C++ and `Sky.qml` as above; keep the sky Items unchanged apart from `visible`.
- [ ] **Step 2:** Build; run the app from `fabric-test` with a dev-only `GlassWallpaper` value pointing at a test image written by hand in the config; confirm photo, dim and blur show behind the glass on Library, Servers, Settings, Accounts, and that text is readable.
- [ ] **Step 3:** Confirm `sky` choice looks identical to before (screenshot compare by eye) and no QML warnings in the log.

### Task 3: Backdrop page in Settings

**Files:**
- Modify: `launcher/ui/glass/SettingsView.qml` (add a "Backdrop" entry at the end of the global page rail, handled in QML, not by `settingsForm`), `launcher/CMakeLists.txt` if a new QML file `ui/glass/BackdropView.qml` is added (preferred, to keep SettingsView small)

**Interfaces:**
- Consumes: `wallpaper.list/current/dim/blur`, `wallpaper.setCurrent/setDim/setBlur/pickCustom`.
- Produces: `BackdropView.qml` with a thumbnail grid (selected one outlined in teal, tap guards as in AccountsView), an "Add your own image" tile, dim and blur sliders built from `Item`+`DragHandler`, and an error line when `importFile` fails (bridge exposes `lastError`, added in this task with a test `lastError_set_on_rejected_file`).

- [ ] **Step 1:** Add `lastError` (QString, cleared on success) to the bridge and its failing-then-passing test.
- [ ] **Step 2:** Build `BackdropView.qml`, hook it into the Settings rail.
- [ ] **Step 3:** In the running portable copy: choose each option, upload a real jpg and png, a corrupt file and a text file; confirm the choice survives a restart and a deleted custom file returns to the night sky.

### Task 4: The 20 wallpapers

**Files:**
- Create: `launcher/resources/wallpapers/<id>.webp`, `<id>-thumb.webp`, `CREDITS.md`; fill `wallpapers.json`
- Modify: `launcher/CMakeLists.txt` (list the files in the `wallpapers` resources)

- [ ] **Step 1:** Find 20 minimal, calm, restful free-licence images (soft gradients, misty water, dunes, still sky, pastel mountains, quiet forest light; no people, text or busy detail). Present the list (filename, source URL, author, licence, size) and wait for the user's yes before downloading.
- [ ] **Step 2:** Download, convert to WebP (~2560px wide, quality ~80) plus ~320px thumbnails; write `CREDITS.md` and `wallpapers.json`.
- [ ] **Step 3:** Rebuild; each wallpaper behind Library at default dim: text readable; check the biggest one for load time. Report the resulting exe size.

### Task 5: Verify and document

- [ ] **Step 1:** Run the full suite (expect all tests passing) and a clean-clone configure+build as in `verify-build`.
- [ ] **Step 2:** Update `HANDOFF.md` (wallpaper bridge, settings keys, credits file) and mention image credits in the About text.
- [ ] **Step 3:** Report what was and wasn't verified (real Minecraft launch untouched).
