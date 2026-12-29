# Map editor and TCMAP 1

## Make a skirmish

Open **Skirmish** with **F2**. Select one of the six landscape cards and choose the match size. Click **Map editor** or press **E**. The map uses a top-down view with north at the top and the coordinate origin at the center. The gameplay camera keeps its regular perspective.

![Tools and sector preview](../preview/Editor.png)

1. Rename the copy in **Map name**. The editor accepts up to 22 display characters from the game's font.
2. Select a tool, click a marker and click its destination. The green ring shows a valid move. A red ring means the position is blocked. Positions snap to the ten-metre grid. Right-click cancels a move and **Ctrl+Z** undoes up to 64 map edits.
3. Switch between **1 vs 1** and **3 – 8** to edit the two ore layouts. Both use the same starting pads, drills and city. Switching layers keeps the chosen player count in Skirmish.
4. Choose **Save as new**. The game returns to setup with the copy selected. Choose the teams and press **Enter** to deploy. To try the map again with the same settings, use **Restart**.
5. The left and right arrows beside the map name cycle through the stock maps followed by the user library. From Pier 07, one step left opens the last custom file. A numbered landscape card always returns to its stock version. **Ctrl+S** makes a copy of a template or saves changes to a user map.

| Key | Tool | Effect |
|---|---|---|
| 1 | Starting positions | Move the eight deployment pads. Numbers and colors identify active commanders. A dash marks an inactive pad. |
| 2 | Drills | Move the five lettered income objectives. The game recalculates sensor sectors from the new positions. |
| 3 | Minerals | Move one of 24 deposit centers for the chosen layer. The simulation grows each patch into available ground cells at deployment. |
| 4 | Rich minerals | Click a deposit to switch between ordinary ore and high-value ore. Purple rings mark rich fields. |
| 5 | City blocks | Click a light building to switch between an intact structure and rubble. Click either end of a bridge to switch between a broken crossing and an open one. Red marks changed sites. |

The editor keeps each landscape's elevation, coast, roads, fixed lot footprints and decorative geometry. These tools change the playable layout inside a template. Freehand terrain sculpting, arbitrary mesh placement and mission triggers are outside version 1. The checks reject water starts, overlapping pads and many blocked placements. Playtest income, path lengths and room to expand for every intended team size.

## Share a map

Send the saved `.tcmap` file. Put received maps in the profile's `maps` directory and reopen **Skirmish**. The user library reads up to 256 valid maps. Keep a distinct filename for each copy.

| Platform | Folder |
|---|---|
| Windows | `%LOCALAPPDATA%\TitanCommand\maps` |
| macOS | `~/Library/Application Support/TitanCommand/maps` |

The game keeps the six [stock templates](../assets/maps) under `assets/maps` and uses the built-in layout if a stock file is missing or invalid. User saves never change those files. Display names do not form part of a path. Saves use a temporary sibling file and rename it after the write succeeds.

## Format

Use UTF-8 plain text without a byte order mark. The maximum file size is 16 KiB. See [Pier 07](../assets/maps/pier.tcmap) for a complete example. A map contains only data. It cannot reference scripts or external asset paths.

| Order | Count | Record |
|---|---|---|
| 1 | 1 | `TCMAP 1 pier` selects the version and landscape. Available codes are `pier`, `canyon`, `polar`, `jungle`, `wind` and `desert`. |
| 2 | 1 | `name Pier 07 II` gives the display name to the end of the line. The UI localizes the stock names separately. |
| 3 | 8 | `start X Z` gives the eight pad positions in deployment order. Duels use pads 1 and 5. |
| 4 | 5 | `drill X Z` places objectives A through E. |
| 5 | 24 | `duel X Z R` defines two-player ore centers. R is 1 for rich ore or 0 for ordinary ore. |
| 6 | 24 | `squad X Z R` defines ore centers for 3 to 8 players. |
| 7 | 0 or more | `alter N` references a zero-based residential lot or the western half of a bridge in this landscape. Each ID can appear once. |
| 8 | 1 | `end` terminates the file. Only whitespace may follow. |

X and Z are in metres, within ±600. Z increases southward. The lot order, placement generator and template codes are part of the compatibility contract. Future changes that reorder lots need a migration or a version-specific generator. Reject unknown versions. The [parser](../src/map.cpp), [deployment code](../src/deployment.cpp), [editor](../src/editor.cpp) and [round-trip tests](../tests/editor_tests.cpp) share the same data model.
