# Map editor and TCMAP files

## Make a skirmish

Open **Skirmish** with **F2**. Select a map and the match size. The tactical map shows the terrain, ridges, city blocks, crossings, ore and drills of the selected file. A numbered circle represents a commander and a plus marks an empty pad. Click two circles to place a commander on a free pad or exchange two occupied starts. Click the same circle again or press **Esc** to cancel. A color change leaves the deployment alone.

Click the terrain outside the circles to frame a location in the 3D view beside the list. A white outline on the map tracks the view. Click the 3D view to return to the initial location. Stock maps open on a local landmark. Edited maps favor terrain strokes, objects on occupied pads, altered city blocks, relocated drills, changed deposits and moved starts, in that order. Moving the view leaves player assignments and the running match alone.

The game draws this view from the selected map, including the terrain layer and the starting roster. Changing daylight or the forecast updates the lighting and ground surface. You do not need to supply a separate picture with a custom map.

Use the double arrows below the tactical map or **Ctrl+Left / Right** to turn the page. The last five full-size landscapes are Blossom Pass, Giza Plateau, Timberland, Icebreaker and Pripyat. The forecast button controls [weather](weather.md) independently of the daylight switch. These choices set up a match without changing the map file. Click **Map editor** or press **E**. The map uses a top-down view with north at the top and the coordinate origin at the center. The gameplay camera keeps its regular perspective.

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
| 5 | City blocks | Switch a residential building between an intact structure and rubble. Click either end of a bridge to change the whole crossing. A continuous line joins the two banks of an open span. Service markers identify fixed facilities. |
| 6 or Tab | Field editor | Switch to the actual battlefield and place forces for the selected layout. |
| F8 | Check routes | Test ground access from the first commander to every other active start. |
| F5 | Test map | Play the current draft immediately, without saving a file. |

## Check and play a draft

Both the overview and field view have **Check routes** and **Test map** buttons. The forecast and daylight controls on both views change the field preview and the test conditions. The settings stay with the current skirmish setup. They do not add fields to TCMAP.

**Check routes** uses the actual deployment and ground pathfinder. It checks the center of the reserved opening formation 30 m in front of each active headquarters. A route must reach the exact target. Red rings on the overview or red outlines in the owner row identify players that cannot be reached from player 1. The check includes buildings and crossings as they start the match. It ignores vacant pads, temporary traffic, naval and hover routes and any future repairs. An island map can deliberately fail this check. The report is advisory and clears after edits, undo, redo or a layer change.

**Test map** starts a local match as commander 1 using the active layout, including unsaved edits. A blank draft title gets a temporary preview name. The editor keeps the original title, map, camera, selected brush, undo history and suspended match in memory. Autosaves, quick saves, loading and replay recording are unavailable in this test. Press **Esc** and choose **Back to editor**, use **F2** from the battlefield or return from the results screen. An ordinary **Restart** starts the test again. Save explicitly from the editor to keep the draft after quitting the game.

## Field view

![Pier 07 with the building palette open](../preview/FieldEditor.png)

The editor renders a separate, frozen deployment with full sight. The current battle stays untouched. Camera letters use the physical US QWERTY positions even if you have changed combat bindings. **WASD** or the arrow keys pan, **Shift** speeds up panning, **Q / E** rotate the view and a click on the minimap moves the camera. The line around a compact sector marks its playable edge.

1. Click a colored commander number to choose an owner and center on that starting pad. Keys **1–8** change the owner without moving the camera. All pads on the map are editable, including vacant ones. Compact maps offer two or four pads.
2. Select **Buildings** or **Units**. The palette contains 19 building slots and 27 unit slots. The selected pad determines which faction is previewed. Hover over a portrait for its name. Click the ground to place one object, or drag to paint a row. Red feedback marks blocked ground. Boats need deep water. Aircraft can share a tile with a ground unit or structure. Keep the Refinery unloading bay clear of headquarters and drills. Keep clear of the starting force and reserve room for production exits.
3. In **Buildings** or **Units**, right-click a placed object or drag with **Erase**. This only removes additions. The standard opening force stays in place. **Markers** in the sidebar switches to the five layout tools above. Right-click cancels a marker move or stops an active brush stroke without erasing its last object.
4. **Ctrl+Z** undoes a stroke and **Ctrl+Y** restores it. Both views share the same 64-edit history. **Tab** or **Overview** returns to the layout. Use **Ctrl+S** or the save button to return to setup with your map selected. A failed save keeps the field open with your changes and undo history intact.

A map can hold up to 256 additions. Each belongs to a physical starting pad. If two players trade starts, they also trade the forces assigned to those pads. The bot, heavy infantry, deployable vehicle, escort, light gunship, anti-air battery, bunker and wall slots follow the faction occupying that pad. For example, a Corvette slot becomes a Gatling boat for Union or a Flak boat for Caravan. Bunkers from older maps occupy one of their former four cells. A vacant pad keeps its entries in the file. The field view marks each inactive placement with its owner’s number. The match skips those placements until someone occupies that pad. Pick the roster and starts in setup before editing. The **1 vs 1** layer previews the default pair even when a custom pairing is active in setup.

When you drag a placement or eraser brush quickly, the editor samples the grid between pointer events. A single drag takes one undo step. Occupied or invalid cells remain untouched by the placement brush.

### Painting terrain

In the field view, choose **Terrain**. The counter shows the number of terrain edits out of 256, separate from the limit for units and buildings. Terrain belongs to the map and stays in every layout regardless of the owner selected in the sidebar.

| Brush | Effect |
| --- | --- |
| Raise land | Build a rounded hill. Drag to extend it into a ridge. |
| Lower land | Bring the ground down toward sea level. Use Water to flood a channel. |
| Water | Cut a pond or drag out a waterway. Check that ships have room to turn. |
| Road | Paint 10 m tiles. Diagonal strokes fill the connecting corners. |
| Rock | Add a solid obstacle. |
| House | Place a civilian building in an available scenery slot. |
| Erase terrain | Remove the nearest terrain edit under the pointer. The original template stays intact. |

Click to place one edit or hold the left button and drag. The footprint snaps to a 10 m grid. Red marks blocked ground. The outlines show accepted edits while dragging. Release to rebuild the terrain and minimap together. Right-click with a terrain brush to remove one edit. Use **Erase terrain** for a continuous eraser. One stroke takes one step in the same **Ctrl+Z** and **Ctrl+Y** history as objects and markers.

You can place a building on raised or lowered ground if the footprint is clear and no corner differs from the center by more than 3 m. The editor checks the finished slope again when you change or erase a terrain stamp. A painted road keeps automatically placed neutral production buildings and their exits clear. It does not reserve the ground against player construction.

The overview shows the same format number as the saved file. Any terrain edit selects TCMAP 4. Street lights, parked cars, fences and roadside plants follow edited elevations. Painting a pond, road, house or rock can remove scenery that would overlap it.

Keep clear of starting forces, ore, drills and existing structures. An edit that would strand a placed ship or invalidate a deployment is blocked. Move the affected objects first. Run **Check routes** after changing a crossing and test income, travel times and room to expand for every intended team size.

### Example layout

Install [Mill Pond](examples/mill-pond.tcmap) using the instructions below. Open it in the field editor and pan a short way east of the center to the pond at X 130, Z −40. The file contains 26 edits. Try extending the pond, removing one of the new houses and testing the resulting approach by road.

![Mill Pond after saving and reloading the terrain layer](../preview/TerrainEditor.png)

## Share a map

Send the saved `.tcmap` file. Put received maps in the profile's `maps` directory and reopen **Skirmish**. You can also install maps under `assets/maps` next to the executable. The selector scans both folders on entry. It checks up to 2,048 directory entries and lists up to 256 valid maps per folder. Keep a distinct filename for each copy.

| Platform | Folder |
|---|---|
| Windows | `%LOCALAPPDATA%\TitanCommand\maps` |
| macOS | `~/Library/Application Support/TitanCommand/maps` |

The game includes nineteen [standard maps](../assets/maps). These appear first in their usual order, followed by extra installed files and then profile files in filename order. Missing and malformed files have no card. If neither folder has a readable map, the game falls back to the nineteen compiled layouts. A modified standard map is a local variant. In [Internet rooms](operations.md#internet-rooms), the host can use any valid layout and the guests play a temporary copy. Direct TCP and LAN hosting require an unchanged standard map. The editor treats installed files as read-only. Display names do not form part of a path. Saves use a temporary sibling file and rename it after the write succeeds.

## Format

### Full-size landscapes

Use UTF-8 plain text without a byte order mark. The maximum file size is 16 KiB. See [Pier 07](../assets/maps/pier.tcmap) for a complete example. A map contains only data. It cannot reference scripts or external asset paths.

| Order | Count | Record |
|---|---|---|
| 1 | 1 | `TCMAP 1 pier` selects the version and landscape. Available codes are `pier`, `canyon`, `polar`, `jungle`, `wind`, `desert`, `industrial`, `autumn`, `flooded`, `concrete`, `breadbasket`, `archipelago`, `blossom`, `giza`, `timberland`, `icebreaker` and `pripyat`. |
| 2 | 1 | `name Pier 07 II` gives the display name to the end of the line. The UI localizes the stock names separately. |
| 3 | 8 | `start X Z` gives the eight pad positions in deployment order. Duels default to pads 1 and 5. |
| 4 | 5 | `drill X Z` places objectives A through E. |
| 5 | 24 | `duel X Z R` defines two-player ore centers. R is 1 for rich ore or 0 for ordinary ore. |
| 6 | 24 | `squad X Z R` defines ore centers for 3 to 8 players and duels using other pads. |
| 7 | 0 or more | `alter N` references a zero-based residential lot or the northern half of a bridge in this landscape. Each ID can appear once. |
| 8 | 1 | `end` terminates the file. Only whitespace may follow. |

X and Z are in metres, within ±600. Z increases southward.

### Compact landscapes

[Knife Pass](../assets/maps/cut.tcmap) begins with `TCMAP 2 canyon` and uses `capacity 2` after the name. [Fern Basin](../assets/maps/basin.tcmap) uses `TCMAP 2 jungle` and `capacity 4`. Coordinates are limited to ±300 and ±400 metres respectively. Each file has one `start X Z` record per pad, followed by five `drill X Z` records and either eight or twelve `ore X Z R` records. The first two starts form the default duel pair. In a four-person game the first and third starts face the second and fourth starts. The optional `alter` records and final `end` use the same syntax as the larger maps.

### Maps with authored forces

The editor writes version 3 when at least one unit or building has been placed and the terrain is unchanged. Use `TCMAP 3 pier`, then the name and a required `capacity 0` for full size, `capacity 2` for Knife Pass or `capacity 4` for Fern Basin. Keep the corresponding layout records above. Insert the following optional records after the last `alter` and before `end`.

| Record | Meaning |
|---|---|
| `building PAD KIND X Z` | Place a completed structure. For example, kind 1 is a Power plant. |
| `unit PAD KIND X Z` | Deploy a stock unit. Kind 4 is a Rifleman and kind 21 is a Line tank. |

PAD is a one-based physical pad ID. The compact layouts use IDs 1 and 5, followed by 2 and 6 for four starts. KIND is the zero-based value of [Structure or Role](../src/battle.hpp). Preserve the numeric order of these catalogs. Shipyards, deployed Field bunkers, automatic Carriers and custom Workshop designs are excluded. Positions use the construction grid. Units and odd-width footprints center on multiples of 10 m. Even-width footprints shift both coordinates by 5 m. Validation checks the whole layout including inactive placements. The 16 KiB file limit still applies. Maps without authored objects or terrain edits return to version 1 or 2.

### Terrain records

A map with painted terrain uses `TCMAP 4`, the version 3 layout and up to 256 ordered `ground TOOL X Z` records before `end`. The brush centers snap to a 10 m grid. The editor stores only the brush operations. A battle reconstructs its own height grid, shoreline, roads and obstacles from the landscape template. The same data drives the camera, simulation and mesh on each renderer.

| TOOL | Result |
|---|---|
| 0 | Raise a rounded hill with a radius of 26 m and up to 8 m of additional elevation. |
| 1 | Lower a hill toward sea level within 26 m. |
| 2 | Cut an 18 m radius inlet. Overlap several cuts to make a river or a basin. A ship requires a continuous channel with enough clearance. |
| 3 | Lay a 10 m square of asphalt. Vehicles use their normal road speed. |
| 4 | Place a solid 12 m wide outcrop. Ground vehicles and hovercraft must go around it. |
| 5 | Place a 20 × 16 m apartment building. Infantry can occupy it and other units can destroy it. |

An apartment building borrows an ordinary scenery ID from the end of the template's fixed lot table. The original prop keeps its mesh and collision box. The two sides of each 102 m drainage cut are reserved even when the center deck starts open. Service sites, bridges and other apartment buildings keep their IDs. Brush strokes cannot cover starting formations, drills or ore centers. A channel can reach the map boundary. Removing a brush deletes its record. Removal is blocked if it would strand a placed ship. The 16 KiB file limit still applies.

### Compatibility

The lot order, placement generator and template codes are part of the compatibility contract. Future changes that reorder lots need a migration or a version-specific generator. Reject unknown versions. The [parser](../src/map.cpp), [deployment code](../src/deployment.cpp), [editor](../src/editor.cpp) and [round-trip tests](../tests/editor_tests.cpp) share the same data model.
