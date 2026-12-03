# Glass wallpapers and the remaining pages (design)

## Intent
The liquid glass UI should rest on a calm backdrop the user chooses. Today the
backdrop is fixed: the animated Siftium night sky (`ui/glass/Sky.qml`). Users
get 20 bundled calm wallpapers, can upload their own, and can keep the night
sky. Afterwards the pages that are still classic Qt widgets move to glass.

## Goals
- Backdrop picker in Settings: "Siftium night sky" (current look, unchanged),
  20 bundled wallpapers, "Your image".
- Upload: native file dialog, copy into the launcher data folder
  (`wallpapers/custom.<ext>`), so deleting the original does not break it.
- Dim and blur sliders so text on glass stays readable on bright images.
- 20 wallpapers that are minimal, calm and restful; free licences only (CC0,
  Unsplash, Pexels), each with source and author recorded in
  `launcher/resources/wallpapers/CREDITS.md`.
- Bundled in the exe (user decision), about 2560px wide, compressed.
- Then port the classic pages to glass, one per spec cycle, in this order:
  new instance, mod/modpack browsers, import/export, copy instance, icon
  picker, setup wizard, About, small dialogs.

## Non-goals / anti-goals
- No animated or video wallpapers. No online gallery or downloads.
- A wallpaper must never make text unreadable or the UI busy or noisy.
- No sparkles, glows or mascot on top of photos: only the night sky has them.

## Approaches
1. **Sky.qml takes a wallpaper source** (chosen). One `WallpaperBridge` (C++,
   context property `wallpaper`) holds the choice, dim and blur; `Sky.qml`
   shows either the existing night sky or an `Image` plus a dim layer. All
   glass slabs already refract `sky`, so they pick up any backdrop for free.
2. A separate wallpaper layer under `Sky`: needs the sky hidden anyway and a
   second item for glass to refract; more code, no gain.
3. Set the wallpaper in the C++ window, behind the QQuickView: glass could not
   refract it, which breaks the design.

## Design
- Settings (SettingsObject): `GlassWallpaper` (string: `sky`, a bundled id,
  or `custom`), `GlassWallpaperDim` (0..0.8, default 0.25),
  `GlassWallpaperBlur` (0..1, default 0).
- `ui/WallpaperBridge.{h,cpp}`: `list` (id, name, thumbnail url), `current`,
  `source` (qrc or file URL, empty for sky), `dim`, `blur`, `setCurrent`,
  `setDim`, `setBlur`, `pickCustom()` (QFileDialog; accepts jpg, png, webp;
  rejects files over 30 MB or that fail to decode; copies; sets `custom`).
  A missing custom file falls back to `sky`.
- Images: `launcher/resources/wallpapers/<id>.webp` (+ small `<id>-thumb.webp`
  for the picker), resource prefix `/wallpapers`, `Image` with
  `asynchronous: true`, `fillMode: PreserveAspectCrop`, `sourceSize` capped to
  the window size.
- Settings page: a "Backdrop" card with a thumbnail grid, "Add your own
  image", dim and blur sliders. Built as part of `SettingsView.qml`, not a
  hidden classic page, since it is glass-only.
- Tests (QtTest, `tests/WallpaperBridge_test.cpp`): list contents, fallback
  when custom is missing, clamping of dim/blur, rejection of non-images and
  oversized files, copy to the data folder, persisted choice.

## Constraints
- QtQuick only (no Quick Controls). Fonts as in HANDOFF.
- Release zip grows by about 8 to 15 MB. `COPYING`/credits for the images ship
  in `CREDITS.md` and the About text.
- Downloading images needs the user's yes per batch (filenames, sources,
  sizes listed first).

## Left to the builder
Exact picking of the 20 images within the calm/minimal brief; thumbnail size;
slider look; wording.
