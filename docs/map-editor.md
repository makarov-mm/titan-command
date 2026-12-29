# Map editor and TCMAP files

## Make a skirmish

Open **Skirmish** with **F2**. Select a map and the match size. The large preview shows the terrain, ridges, city blocks, crossings, ore and drills of the selected file. A numbered circle represents a commander and a plus marks an empty pad. Click two circles to place a commander on a free pad or exchange two occupied starts. Click the same circle again or press **Esc** to cancel. A color change leaves the deployment alone.

Use the double arrows below the preview or **Ctrl+Left / Right** to turn the page. The second page of the standard catalog holds Industrial Wasteland, Autumn Frontier, Flooded District, Concrete Jungle, Breadbasket and Archipelago. The forecast button controls [weather](weather.md) independently of the daylight switch. These choices set up a match without changing the map file. Click **Map editor** or press **E**. The map uses a top-down view with north at the top and the coordinate origin at the center. The gameplay camera keeps its regular perspective.

![Tools and sector preview](../preview/Editor.png)

1. Rename the copy in **Map name**. The editor accepts up to 22 display characters from the game's font.
2. Select a tool, click a marker and click its destination. The green ring shows a valid move. A red ring means the position is blocked. Positions snap to the ten-metre grid. Right-click cancels a move and **Ctrl+Z** undoes up to 64 map edits.
3. Full-size maps have two ore layouts. **1 vs 1** supplies the original pair of starts. **3 – 8** supplies all pads and is also used for a duel on any other pair. Both use the same starting pads, drills and city. Compact maps have a single ore layout.
4. Choose **Save as new**. The game returns to setup with the copy selected. Choose the teams and press **Enter** to deploy. To try the map again with the same settings, use **Restart**.
5. The left and right arrows beside the map name cycle through the library. Press **Ctrl+Left** or **Ctrl+Right** to jump between pages of eight. Keys **1–8** select a map on the current page. **Ctrl+S** in the editor makes a copy of an installed map or saves changes to a profile map.

| Key | Tool | Effect |
|---|---|---|
| 1 | Starting positions | Move one of the map's two, four or eight pads. Numbers and colors identify active commanders. A dash marks an inactive pad. |
| 2 | Drills | Move the five lettered income objectives. The game recalculates sensor sectors from the new positions. |
| 3 | Minerals | Move one of the deposit centers for the chosen layer. The simulation grows each patch into available ground cells at deployment. |
| 4 | Rich minerals | Click a deposit to switch between ordinary ore and high-value ore. Purple rings mark rich fields. |
| 5 | City blocks | Click a light building to switch between an intact structure and rubble. Click either end of a bridge to switch between a broken crossing and an open one. Red marks changed sites. |

The editor keeps each landscape's elevation, coast, roads, fixed lot footprints and decorative geometry. These tools change the playable layout inside a template. Freehand terrain sculpting, arbitrary mesh placement and mission triggers are outside the scope of this editor. The checks reject water starts, overlapping pads and many blocked placements. Playtest income, path lengths and room to expand for every intended team size.

## Share a map

Send the saved `.tcmap` file. Put received maps in the profile's `maps` directory and reopen **Skirmish**. You can also install maps under `assets/maps` next to the executable. The selector scans both folders on entry. It checks up to 2,048 directory entries and lists up to 256 valid maps per folder. Keep a distinct filename for each copy.

| Platform | Folder |
|---|---|
| Windows | `%LOCALAPPDATA%\TitanCommand\maps` |
| macOS | `~/Library/Application Support/TitanCommand/maps` |

The game includes fourteen [standard maps](../assets/maps). These appear first in their usual order, followed by extra installed files and then profile files in filename order. Missing and malformed files have no card. If neither folder has a readable map, the game falls back to the fourteen compiled layouts. A modified standard map is a local variant. Only unchanged standard maps can host a network game so every client uses the same layout. The editor treats installed files as read-only. Display names do not form part of a path. Saves use a temporary sibling file and rename it after the write succeeds.

## Format

### Full-size landscapes

Use UTF-8 plain text without a byte order mark. The maximum file size is 16 KiB. See [Pier 07](../assets/maps/pier.tcmap) for a complete example. A map contains only data. It cannot reference scripts or external asset paths.

| Order | Count | Record |
|---|---|---|
| 1 | 1 | `TCMAP 1 pier` selects the version and landscape. Available codes are `pier`, `canyon`, `polar`, `jungle`, `wind`, `desert`, `industrial`, `autumn`, `flooded`, `concrete`, `breadbasket` and `archipelago`. |
| 2 | 1 | `name Pier 07 II` gives the display name to the end of the line. The UI localizes the stock names separately. |
| 3 | 8 | `start X Z` gives the eight pad positions in deployment order. Duels default to pads 1 and 5. |
| 4 | 5 | `drill X Z` places objectives A through E. |
| 5 | 24 | `duel X Z R` defines two-player ore centers. R is 1 for rich ore or 0 for ordinary ore. |
| 6 | 24 | `squad X Z R` defines ore centers for 3 to 8 players and duels using other pads. |
| 7 | 0 or more | `alter N` references a zero-based residential lot or the western half of a bridge in this landscape. Each ID can appear once. |
| 8 | 1 | `end` terminates the file. Only whitespace may follow. |

X and Z are in metres, within ±600. Z increases southward.

### Compact landscapes

[Knife Pass](../assets/maps/cut.tcmap) begins with `TCMAP 2 canyon` and uses `capacity 2` after the name. [Fern Basin](../assets/maps/basin.tcmap) uses `TCMAP 2 jungle` and `capacity 4`. Coordinates are limited to ±300 and ±400 metres respectively. Each file has one `start X Z` record per pad, followed by five `drill X Z` records and either eight or twelve `ore X Z R` records. The first two starts form the default duel pair. In a four-person game the first and third starts face the second and fourth starts. The optional `alter` records and final `end` use the same syntax as the larger maps.

### Compatibility

The lot order, placement generator and template codes are part of the compatibility contract. Future changes that reorder lots need a migration or a version-specific generator. Reject unknown versions. The [parser](../src/map.cpp), [deployment code](../src/deployment.cpp), [editor](../src/editor.cpp) and [round-trip tests](../tests/editor_tests.cpp) share the same data model.
