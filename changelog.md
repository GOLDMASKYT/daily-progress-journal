# Changelog

## v1.2.0
* Rewritten from scratch as three focused modules: `main.cpp`, `Journal` (session tracking and `journal.json` persistence) and `JournalPopup` (UI)
* All added nodes use `_spr` node IDs; `JournalPopup` is laid out with `RowLayout`, `ColumnLayout` and `AnchorLayout` instead of fixed positions
* Pause menu button is added only to `right-button-menu` and positioned through `menu->updateLayout()`
* Simplified settings to `min-valid-percent`, `ask-on-pause` and `auto-save-on-complete`
* New 420x260 journal popup with Current Session (best %, valid attempts, death map, top runs) and Folders views (search, chronological saves, delete confirmation)

## v1.1.0
* **Subfolders & Move Folder system**: organize level folders inside parent category folders with hierarchical navigation in *Folders & History*, subfolder indicators (`N folders | M saves`), nested folder creation with **+ New Folder**, and a **Move** button on every folder row opening a destination picker (including **Main Root (Top Level)** for nested folders)
* **Ignore Practice Mode** setting: optionally skip runs, deaths and attempts made in Practice Mode from session stats
* **Show Unsaved Progress Dot** setting: toggle the green notification dot on the pause menu mod icon when you have unsaved progress
* **Max Runs Saved per Entry** setting: configure how many top runs are saved and displayed inside each journal entry (1 to 15, default 5)

## v1.0.1
* Live **Search Bar** in *Folders & History* to filter level folders instantly
* **Multi-Select & Select All** mode for both folders and saved entries, plus confirmation popups for single and bulk deletions
* High-contrast **Saves & Best %** folder badges and reordered action buttons
* Scrollable **Current Session** view with **Advanced Analytics** (Consistency Score over last 20 valid attempts, Effective Session Playtime, and Gamemode Death Breakdown)
* Golden **100% (COMPLETED)** badge for completed runs in history
* Configurable **Mod Settings** (Minimum Valid Run %, Ask to Save on Pause, Auto-Save on 100%) and official GitHub source link

## v1.0.0
* Initial release for Geometry Dash 2.2091 (Geode v6.x)
* Daily progress tracking with automatic folder organization and death heatmaps
