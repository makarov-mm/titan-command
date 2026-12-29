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
| 5 | City blocks | Switch a residential building between an intact structure and rubble. Click either end of a bridge to change the whole crossing. Green crosses identify fixed repair depots. |
| 6 or Tab | Field editor | Switch to the actual battlefield and place forces for the selected layout. |

## Field view

![Pier 07 with the building palette open](../preview/FieldEditor.png)

The editor renders a separate, frozen deployment with full sight. The current battle stays untouched. **WASD** or the arrow keys pan, **Shift** speeds up panning, **Q / E** rotate the view and a click on the minimap moves the camera. The line around a compact sector marks its playable edge.

1. Click a colored commander number to choose an owner and center on that commander's base. The number keys change owner without moving the camera.
2. Select **Buildings** or **Units**. The palette contains 18 building slots and 26 unit slots. The selected pad determines which faction is previewed. Hover over a portrait for its name. Click the ground to place one object, or drag to paint a row. Red feedback marks blocked ground. Boats need deep water. Keep clear of the starting force and reserve room for production exits.
3. Right-click a placed object or drag with **Erase**. This only removes additions. The standard opening force stays in place. **Map editor** in the sidebar switches to the five layout tools above. Right-click cancels a marker move.
4. **Ctrl+Z** undoes a stroke and **Ctrl+Y** restores it. Both views share the same 64-edit history. **Tab** or **Overview** returns to the layout. Use **Ctrl+S** or the save button to return to setup with your map selected.

A map can hold up to 256 additions. Each belongs to a physical starting pad. If two players trade starts, they also trade the forces assigned to those pads. The bot, heavy infantry, deployable vehicle, escort, light gunship, anti-air battery, bunker and wall slots follow the faction occupying that pad. For example, a Corvette slot becomes a Gatling boat for Union or a Flak boat for Caravan. Bunkers from older maps occupy one of their former four cells. A vacant pad keeps its entries in the file. The field view shows a dash at each inactive placement and the match skips them. Pick the roster and starts in setup before editing. The **1 vs 1** layer previews the default pair even when a custom pairing is active in setup.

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

### Maps with authored forces

The editor writes version 3 when at least one unit or building has been placed. Use `TCMAP 3 pier`, then the name and a required `capacity 0` for full size, `capacity 2` for Knife Pass or `capacity 4` for Fern Basin. Keep the corresponding layout records above. Insert the following optional records after the last `alter` and before `end`.

| Record | Meaning |
|---|---|
| `building PAD KIND X Z` | Place a completed structure. For example, kind 1 is a Power plant. |
| `unit PAD KIND X Z` | Deploy a stock unit. Kind 4 is a Rifleman and kind 21 is a Line tank. |

PAD is a one-based physical pad ID. The compact layouts use IDs 1 and 5, followed by 2 and 6 for four starts. KIND is the zero-based value of [Structure or Role](../src/battle.hpp). Preserve the numeric order of these catalogs. Shipyards, deployed Field bunkers, automatic Carriers and custom Workshop designs are excluded. Positions use the construction grid. Units and odd-width footprints center on multiples of 10 m. Even-width footprints shift both coordinates by 5 m. Validation checks the whole layout including inactive placements. The 16 KiB file limit still applies. Removing the last authored object returns the map to version 1 or 2.

### Compatibility

The lot order, placement generator and template codes are part of the compatibility contract. Future changes that reorder lots need a migration or a version-specific generator. Reject unknown versions. The [parser](../src/map.cpp), [deployment code](../src/deployment.cpp), [editor](../src/editor.cpp) and [round-trip tests](../tests/editor_tests.cpp) share the same data model.
