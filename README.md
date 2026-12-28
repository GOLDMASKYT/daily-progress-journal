# Daily Progress Journal

A Geode mod for Geometry Dash 2.2091 that tracks daily progress, analyzes chokepoints and keeps a folder-based journal of your runs.

- **Mod ID:** `xgoldengd.daily-progress-journal`
- **Geode:** 6.1.0
- **GD:** 2.2091 (Windows, Android, macOS, iOS)
- **Developer:** XGOLDENGD

## Build

Requirements: Geode SDK 6.1.0, CMake 3.21+, a C++23 compiler (MSVC/Clang) and the `GEODE_SDK` environment variable pointing to the Geode SDK.

```sh
cmake -B build -G Ninja
cmake --build build
```

Or, with the Geode CLI:

```sh
geode build
```

## Project structure

```
mod.json                 Mod metadata (Geode 6.1.0, GD 2.2091, node-ids dependency)
CMakeLists.txt           CMake build script (C++23)
about.md                 Description shown in the Geode mod page
changelog.md             Version history
src/main.cpp             Loads journal.json on mod load
src/Session.hpp/.cpp     Current level session tracking
src/Journal.hpp/.cpp     Folders, daily entries, journal.json persistence, diary summary
src/hooks/PlayLayer.cpp  PlayLayer hooks (init, resetLevel, loadFromCheckpoint, destroyPlayer, levelComplete, onQuit)
src/hooks/PauseLayer.cpp PauseLayer customSetup + stats button + save confirmation flow
src/ui/StatsPopup.hpp/.cpp      Two-tab stats/journal popup
src/ui/NewFolderPopup.hpp/.cpp  Mini popup for creating a custom folder
```

## Usage

1. Start any level normally.
2. Open the pause menu and click the stats icon.
3. If you have unsaved progress, choose **Yes** to save it to the level folder and open the stats popup, or **No** to skip. The icon still opens the popup afterwards, where **Save to Folder** lets you save manually at any time.
4. Use the **Current Session** tab to inspect your heatmap, chokepoints and top runs.
5. Use **Folders & History** to browse folders, view daily saves (with per-entry delete), create a custom folder with **+ New Folder**, or delete a folder with its red X button and confirmation popup.
6. Use **Copy Journal** to copy a textual summary to the clipboard.

## Notes

- The mod is client-side and vanilla-safe: it does not change gameplay, physics, hitboxes or inputs and is inactive in the level editor.
- Journal data is saved in the Geode save directory of the mod as `journal.json`.

## Creator & Social

- [YouTube — @X_GOLDENGD](https://www.youtube.com/@X_GOLDENGD)
- [TikTok — @x_goldengd](https://www.tiktok.com/@x_goldengd)
