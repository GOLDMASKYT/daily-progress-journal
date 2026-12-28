# Daily Progress Journal

**Track your daily Geometry Dash progress, analyze your chokepoints, and organize your runs into custom folders — directly from the pause menu.**

Daily Progress Journal is a 100% vanilla-safe, client-side utility mod for Geometry Dash 2.2091. It only observes your normal gameplay inside `PlayLayer` and never modifies physics, hitboxes, inputs, or level data. It never runs in the editor.

## Features

- **Automatic session tracking** in every level you play: best percent of the day, total and valid attempts (any run gaining at least 1%, even mini-runs like `0% -> 4%`), every significant run (for example `0% -> 41%`, `0% -> 89%`, or StartPos / Practice runs like `45% -> 92%`), a 0–99% death map, and the most critical gamemode.
- **Pause menu button** with the official stats icon. When you have unsaved progress, it asks whether to save your session; choose **Yes** to store it and open the stats popup, or **No** to skip saving for now.
- **Smart daily folders**: progress is automatically associated with a folder matching the level ID or exact level name. If the folder does not exist yet, it is created for you.
- **Two-tab Stats Popup**:
  - **Current Session**: level name, today's best, a green → yellow → red death-density heatmap bar (0–100%), valid attempts, critical gamemode, Top 3 Chokepoints, Today's Top Runs, and a manual **Save to Folder** button.
  - **Folders & History**: browse all saved folders, see save counts and folder bests, open a folder to view its daily saves newest → oldest, delete single entries, delete entire folders with the red X button and a confirmation popup, create custom folders with the **+ New Folder** button (optionally saving the current session there immediately), and go back to the folder list with **Back**.
- **Copy Journal**: copy a complete textual summary of your current session and journal folders to the clipboard.
- **Offline & local**: everything is stored in `journal.json` inside the mod's save directory.

## Creator & Social

- [YouTube — @X_GOLDENGD](https://www.youtube.com/@X_GOLDENGD)
- [TikTok — @x_goldengd](https://www.tiktok.com/@x_goldengd)
