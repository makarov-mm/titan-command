# Rendering and development

## Measuring an eight-army battle on macOS

From the repository root, run one benchmark at a time. This example uses a 960 × 540 point window. Confirm the actual pixel dimensions in the first-frame log. A 2× Retina backing surface gives 1920 × 1080.

```sh
./run.sh --metal --rt on --battle-benchmark --arena giza --ticks 7200 --weather rain --benchmark 900 --width 960 --height 540 --display-stats --benchmark-audio
```

The same eight Hard Rush armies, camera and round restarts run on both platforms. A frame budget can end before a winner or span several matches. The test skips the saved user profile. The default adaptive Metal floor is 60%. The first five frames warm up the renderer. The log shows resident memory at the start, every 900 measured frames and at the end.

Use **--display-stats** or **--windowed** to keep the Metal window visible. The display line uses positive drawable presentation timestamps. Missing timestamps and late callbacks can reduce the count. The first five measured timestamps are discarded. The histogram uses 0.1 ms bins up to 2 seconds and tracks the maximum separately. OpenGL reports submissions only. With **--benchmark-audio**, AudioQueue runs the mixer and clears each buffer before submission. A nonzero active frame count verifies mixer activity. Standard smoke runs keep audio disabled.

## Measuring an eight-army battle on Windows

Run one benchmark at a time from the Release binary directory. The hidden battle follows concentrations of units and effects at the normal camera scale. Four Hard Rush commanders face four more on a full-size map. A winner starts another round until the frame count is reached.

```powershell
.\TitanCommand.exe --dx12 --rt on --battle-benchmark --arena giza --ticks 7200 --weather rain --benchmark 900 --width 1920 --height 1080 --display-stats
.\TitanCommand.exe --dx12 --rt on --battle-benchmark --arena giza --ticks 7200 --weather dynamic --benchmark 54000 --width 1920 --height 1080 --benchmark-audio
```

The first five frames warm up the renderer. The log separates successful submissions, skipped draws and the P95, P99 and maximum submission intervals. The optional **--display-stats** window appears without capturing input. Only DX12 currently matches adjacent present IDs to sampled DXGI refresh timestamps. Gaps in observed IDs can result from polling. A missing timestamp, an occluded frame or a counter reset cannot supply a valid display interval. Read the matched pair count alongside the reported FPS. Other Windows backends measure submissions only.

The **--benchmark-audio** switch runs the mixer and passes silent buffers to WASAPI. Check the active stereo frame count at shutdown. The process samples committed memory, working set and handles at frame one, every 900 frames and at the end. DX12 also reports local video memory use where the driver supports it. Compare like scenes after warm-up and keep the raw log before the next launch.

## Project map

| Area | Entry points |
|---|---|
| Win32 window, launch options and fixed-step loop | [main.cpp](../src/main.cpp) |
| Menus, exhibition battle, pointer and Win32 resources | [front.cpp](../src/front.cpp), [exhibition.cpp](../src/exhibition.cpp), [pointer.hpp](../src/pointer.hpp) and [titan.rc](../assets/titan.rc) |
| City cover, crossings and forward repair models | [city.cpp](../src/city.cpp), [district.hpp](../titan/arena/district.hpp) and [depot.cpp](../src/depot.cpp) |
| Commands, selection and frame composition | [client.cpp](../src/client.cpp) |
| Internet rooms | [Relay operation and tests](../relay/README.md), [client](../src/relay.cpp), [Windows](../src/relay_socket.cpp) and [macOS](../src/mac/relay_socket.mm) |
| Network lobby, LAN discovery and TCP connections | [lobby.cpp](../src/lobby.cpp), [lan.cpp](../src/lan.cpp) and [transport.cpp](../src/transport.cpp) |
| Lockstep turns, reconnection and host migration | [duel.cpp](../src/duel.cpp), [duel_protocol.hpp](../src/duel_protocol.hpp) and [migration.cpp](../src/migration.cpp) |
| Network orders and local seat mapping | [net_orders.cpp](../src/net_orders.cpp) and [seat_view.cpp](../src/seat_view.cpp) |
| Game saves, replay recording and playback | [archive.cpp](../src/archive.cpp) |
| Custom map format and in-game editor | [map.cpp](../src/map.cpp) and [editor.cpp](../src/editor.cpp) |
| Economy, combat and movement | [battle.hpp](../src/battle.hpp) and [battle.cpp](../src/battle.cpp) |
| Stances, pursuit and queued orders | [tactics.cpp](../src/tactics.cpp) |
| Neutral production sites and capture | [works.cpp](../src/works.cpp) |
| Shared sight, map memory and interference | [vision.cpp](../src/vision.cpp) and [fog.glsl](../shaders/fog.glsl) |
| Surface speed, mining routes, service orders and capture | [logistics.cpp](../src/logistics.cpp) |
| Construction and minefields | [frontier.cpp](../src/frontier.cpp) and [field vehicles](../src/frontier.inc) |
| Weather and wind | [Climate](../src/weather.cpp), [effects](../src/weather_fx.cpp) and [verification](weather.md) |
| Deployment, slot placement and mineral cells | [deployment.cpp](../src/deployment.cpp) |
| Rosters, elimination, repairs, power switching and sales | [skirmish.cpp](../src/skirmish.cpp) |
| Sector layout, objectives, cover and graded terrain | [sector.hpp](../titan/arena/sector.hpp), [terrain.hpp](../titan/arena/terrain.hpp) and [arena.cpp](../titan/arena/arena.cpp) |
| Urban ruins and bridge approaches | [layout.hpp](../titan/layout.hpp) and [city.inc](../titan/arena/city.inc) |
| Route search, mobility, shore geometry and surface mesh | [navigation.cpp](../src/navigation.cpp), [water.hpp](../titan/water.hpp) and [water.inc](../titan/arena/water.inc) |
| Fixed camera, projection and cursor rays | [camera.hpp](../src/camera.hpp) |
| Adapter selection, renderer lifecycle and PNG encoding | [graphics.cpp](../src/graphics.cpp) and [backend.hpp](../src/backend.hpp) |
| Vulkan and OpenGL | [renderer.cpp](../src/renderer.cpp), [opengl.cpp](../src/opengl.cpp) and [GLSL conversion](../cmake/glshader.cmake) |
| Direct3D 11, WARP and Direct3D 12 | [d3d11.cpp](../src/d3d11.cpp), [d3d12.cpp](../src/d3d12.cpp) and the HLSL entry points for the [world and HUD](../shaders/command.hlsl) and for the [screen passes](../shaders/screen.hlsl) |
| Inline ray queries | [Vulkan geometry](../src/vulkan_rays.inc), [GLSL](../shaders/rays.glsl), [DXR geometry](../src/dxr12.inl) and [HLSL](../shaders/dxr.hlsli) |
| Rules and aliases for shader code shared by all backends | [dialect.glsl](../shaders/dialect.glsl) and [dialect.hlsli](../shaders/dialect.hlsli) |
| Terrain materials, roads, ground marks and water | [ground.glsl](../shaders/ground.glsl), [marks.glsl](../shaders/marks.glsl) and [water.glsl](../shaders/water.glsl) |
| Coatings, masonry, rock, wear and illumination | [finish.glsl](../shaders/finish.glsl), [surface.glsl](../shaders/surface.glsl), [light.glsl](../shaders/light.glsl) and [daylight.glsl](../shaders/daylight.glsl) |
| Common pixel stage and team colors | [shade.glsl](../shaders/shade.glsl) and [common.glsl](../shaders/common.glsl) |
| Sky visibility, bloom, exposure and grading | [post.glsl](../shaders/post.glsl), [grade.glsl](../shaders/grade.glsl) and the pass list in [backend.hpp](../src/backend.hpp) |
| Planar reflections | [reflection.vert](../shaders/reflection.vert) and [reflection.frag](../shaders/reflection.frag) |
| Specialist units, boarding, siege transitions and sonar | [special.cpp](../src/special.cpp), [expedition.inc](../src/expedition.inc), [vision.cpp](../src/vision.cpp) |
| Automatic recovery, pad approach and bay arbitration | [rescue.cpp](../src/rescue.cpp) |
| Battlefield history and memory bounds | [aftermath.cpp](../src/aftermath.cpp), [stress test](../tests/effects_tests.cpp), [measurements](effects.md) |
| Building geometry, terrain placement and units | [outpost.cpp](../src/outpost.cpp) and [models.cpp](../src/models.cpp) |
| Smoke, fire, sparks and light from explosions | [effects.cpp](../src/effects.cpp), [sprites.hpp](../src/sprites.hpp) and [sprite.glsl](../shaders/sprite.glsl) |
| Text, icons, sidebar, Workshop and hit boxes | [hud.cpp](../src/hud.cpp), [interface.cpp](../src/interface.cpp) and [layout_ui.hpp](../src/layout_ui.hpp) |
| Model portraits and locked cards | [portraits.cpp](../src/portraits.cpp) and [overlay.glsl](../shaders/overlay.glsl) |
| Language catalog and local persistence | [i18n.cpp](../src/i18n.cpp) and [profile.cpp](../src/profile.cpp) |
| German unit reactions and status reports | [radio.hpp](../src/radio.hpp), [radio.cpp](../src/radio.cpp) and [line index](../src/radio_lines.hpp) |
| Procedural audio, WASAPI and AudioQueue output | [mixer.hpp](../src/mixer.hpp) and [audio.cpp](../src/audio.cpp) |
| WAV and radio bank loading, Xiph.Org Ogg Vorbis decoding | [sound_files.cpp](../src/sound_files.cpp) and [vorbis.cpp](../src/vorbis.cpp) |

## Launch and settings

The main menu opens on a separate [exhibition battle](../src/exhibition.cpp). It shares the loaded sector and meshes with the player’s match. It has its own units, clock, effects and tracks. A search finds a clear stretch of ground along world X, which projects from top left to bottom right at turn zero. Two columns of 24 troops approach on five lanes. Every 15 simulation ticks the director replaces losses, moves reserves closer to the weaker front and wears down stragglers and units that push too far past the center. Neither side has an HQ or a victory objective.

Starting a match leaves the player in staging. In solo play, the double arrow beside Pause changes the number of fixed simulation steps budgeted by `Client::advanceFrame` per frame. The camera, interface and audio use real time at every speed. A [shared network pause](operations.md#shared-pause-and-chat) holds the next turn while clients continue servicing sockets. Returning to the main menu from a solo pause keeps the match in memory. Resume restores its original camera and world state. The Workshop uses a separate studio view. Settings can change display mode immediately. Renderer and ray tracing preferences take effect at the next launch. Mouse speed scales raw fullscreen motion immediately and is independent of camera scrolling speed.

### Fullscreen and pointer input

[Startup](../src/launch.hpp) applies borderless fullscreen on every normal launch, including after a windowed session. Use `--windowed` for a normal window. Both clients capture the mouse when the fullscreen game gains focus. They release it and drop the window level when switching apps, minimizing, entering windowed mode or exiting. Automated captures, smoke tests and benchmarks never lock the mouse.

On [Windows](../src/main.cpp), [PointerLock](../src/pointer.hpp) uses a topmost window, raw input, mouse capture and a one-pixel clip at the monitor center. It checks for a lost clip even when the window has stayed in place. On [macOS](../src/mac/main.mm), the active window floats above normal windows and hides the Dock and menu bar. Quartz disconnects mouse motion from the hidden pointer and centers it in global display coordinates. AppKit motion deltas use the backing scale for Retina displays.

Both clients move a separate HUD pointer in framebuffer pixels. It starts at the center of the full display, keeps its position across focus changes and stops at the outermost pixels for edge scrolling, picking and orders. On Windows, absolute Raw Input packets map to the fullscreen client extent or the virtual desktop. The first sample sets an origin, and a change of device or dimensions resets it. Mouse sensitivity scales relative motion only.

[Win32 resources](../assets/titan.rc) embed a multi-size robot portrait for the EXE as 101 and a 32-pixel Repair cursor as 102. In windowed mode `WM_SETCURSOR` and the presentation loop update the native pointer. The windowed Mac client uses an AppKit wrench cursor with its hotspot at the jaws. In fullscreen the HUD draws an arrow, attack crosshair or Repair wrench. The wrench takes priority over attack feedback until the next click or cancellation.

Edge scrolling feeds the same camera movement as WASD or the arrow keys. The active strip is 3–10 pixels wide based on UI scale. Keyboard direction takes priority on each axis. Holding Shift accelerates movement. Ctrl, menus, loss of focus, box selection, minimap dragging and middle-button panning suppress edge scrolling.

## Skirmish state

The local client controls player 0. Each other active slot runs its own AI. The F2 panel edits a draft `Skirmish` and sector choice. Each AI row cycles through four difficulty levels and four tactics. Deploy commits the roster and map to a new battle. See [computer commanders](simulation.md#computer-commanders) for the action schedules. Cancel discards the draft, and Restart reuses `Battle::settings`. The match needs two to eight active slots, at least two alliances and a unique color per player. Each color swatch swaps two entries. On reset the simulation also fills unused slots with distinct colors so a short command-line roster can later expand to eight.

The `team` field on a unit, building or effect is the **owner slot**. Use owner equality for orders, production, mineral deliveries, repairs and building rights. Use `Battle::allied` to resolve hostility, splash damage, drill contests and victory. Allied forces share sight and remain visible on the minimap without Radar. Each eliminated player releases their drills. While opposing alliances remain, the simulation removes that player's units and buildings and continues the battle. The winner is a surviving slot, so the client tests whether that slot and player 0 are allies. If all sides lose their last qualifying building on the same tick, surviving unit counts decide the result by alliance. Include garrisons and all passengers, even inside a vehicle lifted by a Carrier. A tie favors the lowest active slot.

Full-size sectors reserve eight yards. The [compact sites](../titan/arena/compact.hpp) place two or four pads inside the same parent landscape with a smaller play area. `sectorLimit` sets the camera clamp, radar crop, allowed building sites and the limits of the cached routing graph. `Skirmish::startIndex` maps each commander's position to a physical pad. Colors and teams are independent. Standard two-player games use the coastal mineral layer unless someone selects a different pair of pads. The squad layer supplies every yard on a full-size map. Compact maps carry a single set of deposits.

The [ridge profiles](../titan/arena/cliffs.inc) generate the visible mesh and the collision footprints from the same surveyed centerlines. Passes follow road and bridge approaches. Solid sections participate in pathfinding, firing checks, construction validation, editor placement and radar generation. They have no destructible lot IDs. Air movement ignores the ridges.

A deposit is a collection of passable mineral cells. Generation ranks cells by their occupied neighbors, so field edges thin out even at an irregular shore or a cutout around cover. The `rich` flag identifies high-value deposits. Harvester `richCargo` tracks their contribution to the load. The model picks a gold, mixed or multicolored pile independently of cargo height.

The Repair, Sell and Power controls operate on completed structures owned by player 0. The simulation computes the sale quote and refunds queued orders when a sale clears the site. Power switching refreshes demand and stops the building's active functions. Civil repairs run before that check and bill at most five credits every six ticks. See [Managing buildings](field-guide.md#managing-buildings) for command behavior.

`Battle::techIssue` checks completed, enabled prerequisites by owner, including the producer for unit orders. `partIssue` checks the whole design. The Technology Center also requires Radar, so removing Radar affects both tiers. The sidebar, Workshop, AI and production queues consult the simulation rules. A queued design waits while the owner lacks a required building. Blueprint data survives the loss.

Control groups store unit IDs for keys 0–9. The client clears groups at deployment and removes lost IDs during play. A group portrait and its number key recall the same list. Double-click selection uses the visible battlefield and `unitClass`. All Harvesters share a class. A modular boat or aircraft uses its payload, and a custom ground unit uses its roof and arm loadout. A selection box keeps every controllable support unit alongside armed units. Harvesters join only when no other controllable type is present. A second unmodified click on a lone selected Bunker truck deploys it, so Ctrl + double-click handles type selection for that truck. The client also separates Harvesters on clicks and group recall. Automatic Carriers never participate.

Production cards count matching work across all owned producers. Left and right clicks add and cancel orders. Ctrl changes the batch size to five. Each tab shares a 50-order limit across all producers. Designs includes every page and retains old cards for canceling orders after a plan changes. A refit snapshots a compatible loadout and locks one vehicle to a pad. The bay accepts one arrived refit at a time. See [refit behavior](simulation.md#ground-vehicle-refits).

Aircraft targeting uses `canAttackAir` for direct orders, AI decisions and automatic acquisition. Rocket infantry, missile-equipped ground units, missile boats, missile defenses and gun or laser drones can engage aircraft. Bombers and ground-based machine guns, cannons, lasers and flamethrowers cannot. A mixed group routes the attack only to eligible units.

### Visibility and interference

[Battle::updateSight](../src/vision.cpp) rasterizes sensor disks on a **150 × 150 grid** of 8 m cells. Each cell has one bit per commander for sight and another per commander for interference. Each sensor contributes to every allied slot. When a sight bit clears, the simulation records that slot’s last visible tick. Hidden opponents disappear immediately from targeting and model submission. Scouted ground stays bright for two seconds, then fades over three seconds. Mineral counts on the local map retain the last observed amounts.

Each cell belongs to the nearest of five drilling rigs, including cells offshore. The simulation caches that partition and updates the alliance masks as ownership changes. Capturing a rig immediately covers its sector for the owner and allies. Losing it removes that source of sight. The small radar on the rig turns faster under an owner. A held service site contributes its own 76 m sensor disk.

A powered Jammer masks enemy sight over a 126 m radius. A vehicle roof or ship module covers 94 m. Sight within 68 m of an allied unit or 38 m of an allied structure takes precedence. Interference immediately obscures remembered terrain, preserving its last-seen timestamp for when the signal clears.

`Battle::packFog` appends four local fog values per `vec4` after the variable-length ground marks. The first tile’s Z and W components hold the offset and grid width. A separable five-tap filter softens the presentation. [fog.glsl](../shaders/fog.glsl) interpolates between nearby cells for the world and minimap. Values of 0, 0.64 and 1 represent clear ground, fully dimmed memory and complete shroud. Use `canSee` for gameplay checks and `explored` for remembered terrain.

## Rendering contract

### Fixed camera and picking

Coordinates use metres, with Y up, X east and Z south. The battlefield always spans **184 m vertically at the focus plane**. This applies to live games, demos and offscreen captures. The width in metres is `184 × width / height`. Resizing a window changes how much ground fits horizontally. Panning, Q/E turns, hiding the sidebar, switching to autopilot and jumping via the minimap preserve the vertical span. The Workshop creates its own orthographic camera for the model preview.

The central ray follows a cube diagonal through all four rotations. For view-space Z increasing toward the viewer, clip W equals `1 − kZ`, where `k` is the inverse eye distance. The lens reduces perspective distortion on ultrawide displays. Its falloff is normalized to the original 208 m frame so the revised 184 m span preserves the angle of every camera ray at a given screen coordinate. Scaling the sidebar offset by W keeps the focus centered on the battlefield. The matrix uses reversed depth. The CPU applies the same divisor for selection, markers and effects. The route overlay clips segments before dividing by W.

Every pixel defines a ray through the focus plane. Building selection intersects that ray with the building bounds. Terrain picking advances through the heightfield triangles to find the first visible crossing. Middle drag holds the picked terrain elevation under the pointer. The radar projects the camera’s right and down vectors onto the map. Its white outline comes from intersecting the four corner rays with sea level, then clipping the result against the map edges. Blank corners of the minimap never issue orders.

`Client::aim` resolves the target for both the cursor and the order, including nearby minimap icons within Radar visibility. The crosshair updates as units move under a stationary mouse. A rejected attack leaves the starting clock and the previous command marker alone. Offscreen captures can include a HUD targeting ring. F12 in locked fullscreen also records the drawn pointer. Native Windows cursors are outside the rendered frame.

### Ground geometry and materials

[Water depth](../titan/water.hpp) uses a 1,201 × 1,201 grid per landscape. The first request for a landscape builds its grid. The [map previews](../src/hud.cpp) interpolate the same shoreline nodes directly so opening the menu does not allocate all seventeen grids. The layout generator checks finished building footprints against cliff positions before assigning elevations.

Navigation and gunfire share a [32 m obstacle grid](../src/obstacle_grid.hpp). The grid selects candidates along a segment. Movement checks the vehicle footprint, while gunfire checks solid parts of buildings, excludes the shooter and target, and tests the terrain separately. Rain and snow look up nearby roofs in the same grid.

Eleven landscapes use physical heightfields. Pier 07 keeps a level industrial quay. [Terrain](../titan/arena/terrain.hpp) divides each 1,200 m square into 300 × 300 cells with two triangles per 4 m cell. The mesh, foot placement, cursor picking and projectile sweeps use the same heights. Generation smooths the grid, levels the eight construction yards and tapers the terrain to a flat bank. Building skirts extend below the center height to meet the downhill side of a foundation. The signed distance to the shoreline uses a separate 1 m grid.

[Ground shading](../shaders/ground.glsl) adds finer detail in world coordinates so adjacent chunks meet cleanly. The `relief` function returns a noise value and its two analytic derivatives. The material combines those slopes with the mesh normal for bump lighting. `resolved` fades each octave out before it gets smaller than a pixel, and the finest two are skipped entirely at that point. These small surface features affect shading only.

| Sector | Material details |
|---|---|
| Pier 07 | Concrete slabs of different ages, chipped joints, cracks, oil stains and worn pedestrian crossings |
| Red Canyon | Sandstone shelves between drifts of coarse red sand, with loose stones |
| Polar Station | Wind-carved snow over patches of bare blue ice |
| Jungle Ruins | Tufts of grass, trampled soil and leaf litter |
| Wind Cape | Concrete aprons with turf growing out of the joints |
| Sahara | Long dunes with fine ripples on the windward side |

Keep the road centers and moisture function in `roads` aligned with [surfaceAt](../src/logistics.cpp). The simulation uses a 9 m road half-width and a mud threshold of 1.08. The shader blends the shoulders with loose aggregate and adds tire wear, skid arcs, worn paint, curbs, crater scars and puddles. The minimap uses the simulation’s surface classes.

### Ruined districts and roads

[Sector generation](../titan/arena/sector.hpp) reserves the deployment yards, drill sites, mineral seeds and coastline before placing cover. `touchesRoad` tests the whole footprint against road and shoulder bands. Keep it aligned with the road axes when changing a sector. Approaches and buildings use rectangular collision bounds. Decorative balconies, broken windows and exposed steel share the parent obstacle. Bullet and movement checks do not track individual façade openings.

Each full-size sector has four paired bridge sites. [Sector generation](../titan/arena/sector.hpp) reserves space for the banks before placing the two halves on one north–south road. [DrainCuts](../titan/arena/arena.cpp) clips the road and terrain triangles at the channel walls. Fixed movement obstacles cover the sides of each cut. Building the steel deck opens only the center lane. A map's original paired IDs still select the same crossing. The Garage and Hospital occupy two civilian lots. Selected shorelines also have a Dry Dock. [City simulation](city.md) tracks damage, roof height, progress and ownership separately for each match. Cover uses stable lot indices. Losing floors lowers the collision ceiling for shots. Clearing a lot or finishing a crossing updates the navigation graph. The renderer keeps the last observed stage under fog. [city.inc](../titan/arena/city.inc) generates floor slabs, damaged cladding, rebar, roof details and rubble. `masonry` in the ground shader weathers the concrete and brick surfaces. Concrete Jungle has the densest urban layout. [Regional landmarks](../titan/arena/biomes.inc) use the same lot bounds as the simulation. The same 144 slots can hold birch copses, grain elevators, pump houses and navigational lights. [Coast outlines](../titan/water.hpp) combine the main bank with rounded canal cuts and island lobes. The placement checks, navigation graph, water mesh and radar sample this field. The first six road offsets repeat in Z on the new maps to leave space for the outer yards. Natural outcrops use fractured, sloping strata, separate rock spires and loose stones at the base.

### Assets and draw submission

On a sector change the client builds the arena and model library, uploads vertices and indices to the selected backend and releases the CPU mesh. Draw chunks keep a mesh range, bounds and a shadow flag. The fixed camera uses one mesh per chunk. The client tests terrain and water chunks against the frustum, with extra room for nearby shadow casters. The model renderer culls distant structures and drills as well as units, mineral cells and debris.

[HUD initialization](../src/hud.cpp) bakes terrain relief and radar colors for each landscape from the simulation's terrain, roads, ridges and shoreline. The 4096 by 2560 RGBA8 atlas (40 MiB) also holds glyphs and model portraits. [Map selection](../src/interface.cpp) overlays the selected file's city blocks, crossings, ore, drills and deployment pads on the terrain.

The live title scene uses the same procedural world geometry and materials as a match. The [TITAN COMMANDER lettering and button faces](../src/cover.hpp) occupy a [reserved strip](../src/cover_slot.hpp) in the HUD atlas. A distance field shapes the raised lettering. The [HUD](../src/hud.cpp) bakes scratched steel once and draws each control in nine slices so that its bevel survives resizing. All renderers use the same overlay vertices. If the atlas dimensions change, also update the filter footprint in [overlay.glsl](../shaders/overlay.glsl).

Left clicks on controls commit on release over the same target. The button face moves while its hit rectangle stays fixed. A brief depression makes clicks between frames visible. The field editor and archive browser register the rectangles they draw. Map selection, camera movement, terrain painting and radar dragging still start on mouse-down.

The [production symbols](../src/production_icons.hpp) use a 24-unit drawing grid. Draw the tab background first and pass its actual fill to the symbol for negative space. The category badge reserves the lower right corner. Check the symbol both with and without a two-digit order count. Keep control bounds and the order of the menu in [layout_ui.hpp](../src/layout_ui.hpp) so pointer and keyboard navigation agree.

[Portrait generation](../src/portraits.cpp) builds an extra model library at HUD initialization. A CPU rasterizer transforms articulated meshes, clips buried building foundations and depth-tests shaded triangles at 264 × 264 pixels. A depth-based ambient shade and the filmic curve of the renderer finish each tile, which is stored at 128 × 128 in the portrait region of the atlas. Up to eight threads share the cards. The 219 tiles cover 30 structures, 39 preset units, 96 shared combat rigs, 24 specialist silhouettes, eight Harvesters, ten deck and weapon pairs and twelve aircraft configurations. Specialist cards group variants by their drive and roof. The Workshop renders the full model with the selected hull and both side weapons. Keep `portraitId` and the enumeration in `bakePortraits` consistent when changing parts. Production, selection, control groups and the Workshop share the tiles. [overlay.glsl](../shaders/overlay.glsl) desaturates locked portraits, so they need no duplicate texture, and averages the footprint of an icon drawn below its native size.

The [32-byte vertex](../titan/world/mesh.hpp) contains position, packed normal and ambient occlusion, UV, square-root RGB and a material index. Mesh baking and the shaded vertex stages use signed cofactors to transform normals under nonuniform scales and reflections. Local coordinates keep cladding seams, rust, wear and grime attached to their surfaces. `Paint` entries carry hull, stripe and lamp colors for each owner. The team color covers upper plates and leaves the sides in dark primer. `View` in [common.glsl](../shaders/common.glsl) is the only shader-side copy of `Uniforms` in [renderer.hpp](../src/renderer.hpp). Change both together.

The [Gunboat](../src/gunboat.hpp) has separate transforms for the hull, stabilized turret, twin barrels and rotating scanner. The hull includes a shaped bow, armored jet pods, transom nozzles, rails and a glazed wheelhouse. The wider deck adds pontoons. A missile rack or rotating jammer array can replace the gun mount. Its motion depends on speed and time. The simulation and model use the same barrel transform for elevation, recoil and muzzle position. [Defense mounts](../src/battery.hpp) follow the same principle.

### Renderer selection

On macOS, [graphics dispatch](../src/mac/graphics.mm) selects Metal or OpenGL 4.1. On Windows, [graphics dispatch](../src/graphics.cpp) records DXGI adapters and ranks hardware before creating a rendering device. One Windows x64 executable contains every renderer. `TitanCommand.exe` delays loading Vulkan, Direct3D 12 and OpenGL until requested. Automatic startup normally tries Vulkan, Direct3D 11 and then software WARP. When the compatibility checks identify integrated, low-memory or unknown hardware, startup begins with Direct3D 11 and can fall back to WARP. `--safe` selects the same sequence on any machine. A forced API selects just that backend. See [GPU compatibility](GPU_COMPATIBILITY.md) for hardware guidance and test results.

Before each interactive attempt, the launcher records the API in `%LOCALAPPDATA%\TitanCommand\graphics.pending`. An interrupted startup can leave that marker behind. On the next Automatic launch, a Vulkan, DX12 or OpenGL marker skips those paths, while a DX11 marker selects WARP. A successful first frame clears the marker and ends startup selection.

[LiveRecovery](../src/recovery.hpp) handles reported device loss after that first frame. It keeps the client and window alive, recreates the backend, reloads the HUD and active scene and retries presentation without another simulation step. A forced API stays on that API. Automatic recovery can fall back to DX11 Lite and WARP on Windows or switch between Metal and OpenGL on macOS. A second loss within 120 presented frames consumes the remaining attempts. A driver hang that never returns an error cannot trigger this path.

The [graphics test](settings.md#graphics-test) runs each preset on a fresh exhibition with rain at the current resolution. [QualityTest](../src/quality.hpp) ignores 12 warm-up frames and records up to 72 intervals between successful presentations on a monotonic clock. A slow pass ends after three seconds of measurements once it has at least 12 samples. Each pass records fresh track and dust samples in its own world. Metal, Vulkan and DX12 keep the same internal resolution across all passes and exclude test frames from adaptation. A switch between ray tracing and raster restarts the comparison. These are frame submission intervals. Use a visible window and Metal presentation timestamps to measure display cadence. Losing focus, resizing, skipping a presentation or rebuilding the device restarts the comparison. The target is 60 FPS or the lower user cap. The first preset with at least 97% of target FPS and P90 at most 105% of the target frame interval wins. If none qualify, the score weights mean frame time at 60% and P90 at 40%. A lower-detail preset must improve this score by more than 3%.

| Backend | World resolution | Sun map | Water and antialiasing |
|---|---|---|---|
| Metal (macOS) | Native or adaptive | 3072² or 1536² | Planar reflections or hardware ray queries with sight masking and up to 4× MSAA |
| OpenGL 4.1 (macOS) | Native | 3072² | Planar reflections and up to 4× MSAA |
| Vulkan 1.3 | Native or adaptive | 3072² or 1536² | Planar reflections or inline ray queries. Up to 4× MSAA |
| OpenGL 4.3 (Windows) | Native | 3072² | Planar reflections and up to 4× MSAA |
| [Direct3D 12](dx12.md) | Native, adaptive or Lite budget of 1440 × 810 | 3072², 1536² or 1024² | Sky reflections, optional DXR and up to 4× MSAA. FXAA in Lite |
| [Direct3D 11](dx11.md) | Native from 4 GiB dedicated VRAM, otherwise a 1920 × 1080 budget. Lite uses 1440 × 810 | 3072² native or 1024² | Sky reflections and up to 4× MSAA at native size, FXAA below |
| WARP | 1152 × 648 budget | 512² | Software rasterization with up to 2× MSAA |

The native modes use the [full pipeline](#lighting-and-water) with linear light, bloom and sky visibility. Direct3D 11 below 4 GiB, both Lite modes and WARP finish their colors in the scene shader. This reduced pipeline shares the materials, light and effects, with fewer noise octaves and six point lights.

All paths use the same camera, sight data, selection logic and output-size HUD. The Direct3D paths preserve aspect ratio and use the listed pixel budgets as area limits. An ultrawide frame can therefore exceed the reference width while using fewer rows. The HUD is drawn after reconstruction. DX11 and WARP omit sun shadows when the device lacks depth comparison sampling.

Ray tracing defaults to on for eligible Vulkan and Direct3D 12 devices. Lite, OpenGL, Direct3D 11 and WARP use raster lighting. Check `TitanCommand.log` after the first frame for the actual mode. Vulkan requires acceleration structures, ray queries and buffer device addresses. DX12 requires DXR Tier 1.1 and Shader Model 6.5. Both can run the standard lighting path if the optional features are unavailable.

Each ray backend builds acceleration structures from the submitted meshes and current object transforms. The scene shader traces sunlight and short occlusion rays, then samples reflected geometry for water, wet ground and shiny metal. Both paths use the same packed vertex colors and player livery as their raster passes. The [DX12 notes](dx12.md#inline-ray-tracing) cover cache lifetime, per-frame instance data and failure handling.

[Metal](../src/mac/rays.hpp) keeps one top-level acceleration structure and scratch buffer per in-flight frame. Each frame waits for its own previous submission before it writes those resources. Static mesh acceleration structures are shared. Fully unexplored pixels skip the lighting calculations, and planar reflections use the fog at each reflected object.

### Model instances and materials

[InstanceBatches](../src/batches.hpp) groups repeated indexed meshes by shadow and fade state. Each 80-byte instance carries the transform, damage, color owner and appearance parameters. The shadow map and planar reflections use the complete caster list. The camera draws the visible prefix of each batch. The original draw list keeps its ordering for Vulkan, DXR and Metal ray queries.

On Windows and OpenGL, the renderer builds local bounding boxes from the ranges recorded by mesh assembly before releasing the CPU mesh. Uploading another arena replaces those boxes. Missing bounds keep the geometry visible. Metal reuses the bounds in its ray tracing cache when available.

The [finish texture](../src/finish_map.hpp) packs tangent normals, grain and scratches into a 128 by 128 RGBA image. It repeats across the part in local space. The eight mip levels keep small details stable as the surface turns away. The full material shader samples the map with explicit derivatives. Rubber seals have no steel undercoat. The reduced Direct3D path keeps the glass, damp dirt and edge lighting while omitting fine etching.

### Lighting and water

The Vulkan renderer matches the requested adapter and checks dynamic rendering and color and depth format support. Windowed rendering also requires a graphics queue that can present to the surface, the swapchain extension, a BGRA8 UNORM surface with an sRGB nonlinear color space and transfer destination support.

Every backend draws a frame in the same order. Vulkan and Direct3D 12 prepare acceleration structures first when ray tracing is on. OpenGL remaps clip depth and flips the finished picture for presentation.

1. **Sun shadow.** A 3072 × 3072 reverse-depth map covers the visible ground with padding for nearby casters. The client snaps the light projection to texels to limit shimmer while panning. The material shader averages a 4 × 4 neighborhood of depth comparisons with tent weights.
2. **Planar reflection.** Vulkan, OpenGL and Metal draw it when no rays are traced. A single-sample color target at half width and half height has its own depth buffer. The vertex shader mirrors shadow-casting geometry across Y = 0.04 m with `y′ = 0.08 − y`. The fragment shader discards submerged geometry and the terrain itself, whose relief would otherwise shine through puddles on a slope. Clear pixels remain transparent. The Workshop skips reflected draws.
3. **Scene.** The world goes into a multisampled RGBA16F target in linear light. [encoding.glsl](../shaders/encoding.glsl) stores `c / (1 + max(c))`, so averaging four samples keeps the edges of bright objects clean. Alpha holds the world height of the surface. A surface has an albedo, roughness and metalness. The sun uses a Trowbridge-Reitz lobe, and the sky gradient and bounced ground light differ per sector. Up to sixteen point lights come from explosions, fires, muzzle flashes and welding. Then smoke, fire, sparks and shockwaves blend over the scene against its depth buffer.
4. **Screen passes.** `post::passes` in [backend.hpp](../src/backend.hpp) lists them once for all backends. Under the fixed camera the world height is enough to recover the position of a pixel, so the half-size sky visibility pass needs no depth resolve. It darkens the ground between houses and the foot of a wall. Six bloom levels spread the light of hot pixels. The last pass applies both, sets the exposure of the sector, runs the filmic curve with split toning and adds a dither below one code value.
5. **HUD.** The interface is drawn at display resolution over the finished picture, into multisampled display colors where available. The resolved image feeds presentation or PNG readback.

### Shared shader code

The `.glsl` files hold materials, light, effects and screen passes for every backend. Vulkan and OpenGL include them directly and Metal translates them with SPIRV-Cross. Direct3D compiles the same text, because [dialect.hlsli](../shaders/dialect.hlsli) maps the GLSL names to HLSL. That works as long as shared code avoids matrix operators, vector constructors with a single argument, array literals and derivatives inside a branch. [dialect.glsl](../shaders/dialect.glsl) repeats these rules next to the macros that replace such constructs. Constants in a ternary need care too. DXC types an expression like `flag ? 1. : 0.` as double, and some GPUs have no double precision.

Entry points stay separate, as they declare the bindings of their API. [shade.glsl](../shaders/shade.glsl) calls four hooks that each of them supplies: `planarMirror`, or `raySun`, `raySky` and `rayMirror` with ray tracing. `TC_LITE` selects the reduced pipeline of Direct3D.

Navigation uses Y = 0. The water surface sits 4 cm above it to cover deck markings. `waveBand` evaluates gradient noise on a triangular lattice and returns height and analytic slopes. Four bands travel along different axes and at different speeds. Broad swells distort the smaller ripples. Local wind strength modulates chop and foam. This breaks up repeating rows of highlights at gameplay height. The combined slopes distort the reflected image. A Fresnel term controls the blend with the light scattered back out of the water. Uncovered pixels and screen edges fade into a sky gradient. Signed shore distance controls shallows, surf and the transition to deep water. Wet ground near sea level samples the same reflection, fading to sky highlights on higher terrain. The raster path uses one shared height for all puddles. With ray queries active, the shader traces reflections from the surface at each pixel.

The planar and ray passes share the material rules in [daylight.glsl](../shaders/daylight.glsl). Each vertex contributes its ambient occlusion and an emissive mask chosen by object type. The lighting calculation dims unpowered buildings. Vulkan RT, DXR and Metal RT sample the sun shadow map at the reflected hit. Scene shaders take screen derivatives before discarding fragments of fading debris.

### Animated vegetation and fairground

The [arena builder](../titan/arena/arena.cpp) bakes a bending weight into each flexible vertex. `Yard::wind` leaves the roots fixed and increases movement towards the top of each tree. The signed fourth normal component below −0.5 stores that weight. Vertices on shore retain their signed depth down to −0.45, well beyond the last visible water triangle. This keeps the original vertex stride, including the two 12-byte streams on Direct3D 11.

The client packs the fog offset and dimension into `reconnaissance.xy` and the horizontal wind velocity into `.zw` before submitting a frame. [windPose](../shaders/common.glsl) combines the wind with a wave travelling across the landscape and a shorter ripple across the branches. The scene and shadow vertex stages read the same normal attribute. The raster reflection pass applies the same pose. Ray queries still intersect the static tree geometry, so the finest leaf motion can differ in ray-traced shadows and reflections.

The [Pripyat wheel](../titan/arena/regional.inc) has stationary pylons, a rotating rim and one instanced basket mesh. [Draw submission](../src/models.cpp) rotates the hinges around the axle and applies a small wind-driven pendulum motion to each basket. Two empty hangers remain in the rim. The wheel completes a revolution in roughly 134 simulation seconds. The lot keeps its original collision footprint throughout.

### Ground marks and effects

`Client::groundMarks` divides the battlefield into 64 × 64 tiles of 18.75 m per side. The first 4,096 entries of the storage buffer contain ranges into the remaining records. The shader visits only the marks in its tile. A mark spanning multiple tiles appears in each affected tile. These records drive contact shadows, craters, blood, the stained ground of mineral fields, weapon range and selection rings, lamp illumination, Refinery chevrons and oriented wakes from boats and hovercraft. The renderer waits for the frame fence before growing the storage, sprite and overlay buffers. It updates the descriptor after storage reallocation.

Every six simulation ticks, `Client::stepWorld` samples land movement. Each trail history keeps up to 4,096 marks for at most nine seconds. Wheels and treads leave continuous strips. Infantry leave alternating boot prints. Walkers stamp the planted foot from the animation rig, including both pairs on a Strider. Mud receives full impressions, soil 71% strength and hard surfaces 37%. The fainter marks fade earlier. Water receives no tracks. The renderer suppresses marks in fog and drops hidden enemy origins to avoid drawing a trail across an unseen route.

Below half health, `damageWear` increases hull weathering, smoke and intermittent sparks on vehicles, boats and aircraft. Repairing a unit to half health or above clears this effect. Infantry are excluded.

[Effects](../src/effects.cpp) builds steam, exhaust, coil arcs, flame jets, sparks, debris and blasts from camera-facing quads in world space. [Sprites](../src/sprites.hpp) submits up to 12,000 compact records per frame. The [shared vertex shader](../shaders/particle.glsl) projects a four-vertex triangle strip for each record. A quad takes its depth from a point in front of its center, so a puff resting on the ground is not cut along a straight line. [sprite.glsl](../shaders/sprite.glsl) shades smoke as a lit volume. Its billows bend the sunlight, and heat makes the thin parts glow before only soot is left. `illuminate` collects the light of the same events and keeps the sixteen strongest in view, sorted by the light that reaches the player. Slower devices use the first six.

Explosions seed their particles from stable event properties so the final blast continues smoothly while game ticks are frozen. Wrecks burn on after the blast. They preserve the design and pose or the building type and construction progress. Articulated pieces and structural fragments fly, spin and bounce without simulation collisions. A building destroyed at zero progress generates no finished structure.

### Presentation and capture

Vulkan keeps one frame in flight. Per-image completion semaphores prevent reuse during presentation. Temporary upload buffers and shader modules use scoped cleanup. The renderer skips geometry binding when there are no uploaded buffers or draws. Across backends, offscreen rendering uses the same scene and HUD pipelines. WIC encodes BGRA8 pixels after readback and the encoder must accept that pixel format.

F12 saves PNGs to `captures` beside the executable. When this folder cannot be created or the encoder cannot write there, the game switches to `captures` beside the user profile. This is `%LOCALAPPDATA%\TitanCommand\captures` on Windows and `~/Library/Application Support/TitanCommand/captures` on macOS. A Mac app bundle goes straight to the profile location. Skipped frames preserve the request through a resize. The HUD confirms a successful write or reports the final failure. Explicit `--capture` destinations never change and failures produce a nonzero exit code.

**Gameplay footage must retain the full fixed-height game view.** Record at the intended output resolution. Use panning, quarter-turns and cuts between matches to follow the action. Keep the 184 m vertical span throughout, including naval battles and model demonstrations during play. Exclude zooms, enlarged crops and close-up inserts. The Workshop preview belongs to the design interface.

## Audio

The [mixer](../src/mixer.hpp) combines field recordings, synthesized effects, speech and music in a 48 kHz stereo float stream. Master, battle, voice, interface, ambience and music gains are applied before the output limiter. Effects share 24 voices. A per-cue interval suppresses duplicate volleys. Higher priority cues can displace lower priority ones, with result cues ahead of captures, interface feedback and combat sounds. Muting clears the active effects, radio and pending echoes.

### Battlefield sound

The [client](../src/client.cpp) uses camera position to pan and attenuate each sound. For gunfire, rockets and explosions it keeps the loudest source of each kind per tick. A hit on a visible target can be heard without disclosing a hidden shooter. For nearby shots, the closest visible intact facade within 38 m supplies a reflection point. The extra path length at 343 m/s sets the delay, clamped to 12–230 ms. A filtered return comes from the facade, followed about 50 ms later by a quieter bounce. Both taps share a 16,384-frame stereo ring and consume no additional effect voices.

The client picks one nearby visible source per mechanical layer. Moving vehicles contribute engines, tracks or hydraulic strokes according to their chassis. Suspension rattle is quieter on roads. Deployment, welding, rotors and ore extraction have their own cues. Shore, inland and hangar ambience use a separate level. The mixer layers short 24 kHz mono recordings over synthetic machinery and retains the synthetic layer if a file is missing.

The following Freesound excerpts are available under CC0. Offsets refer to the original recordings.

| Game asset | Source and author | Start | Length |
|---|---|---:|---:|
| [Engine](../assets/engine.pcm) | [Diesel idle 1.wav](https://freesound.org/people/C-V/sounds/565598/) by C-V | 11.77 s | 3.80 s |
| [Tracks](../assets/tracks.pcm) | [G15-23-M-4 Tank Pass By.wav](https://freesound.org/people/craigsmith/sounds/438119/) by craigsmith | 46.72 s | 2.52 s |
| [Hydraulics](../assets/hydraulics.pcm) | [Demolition excavator field recording](https://freesound.org/people/Garuda1982/sounds/422081/) by Garuda1982 | 31.06 s | 2.50 s |

### Radio and music

One channel plays [German speech](radio.md) from the in-memory bank. The mixer interpolates 24 kHz mono samples, centers speech and adds a brief squelch at the edges of a transmission. Music and effects drop by up to 35% under speech and recover smoothly. A 100 ms gap separates responses. Routine unit reports never queue. The latest explicit command can wait up to 1.25 seconds. The command post can replace that pending reply with one alert and one construction report. Grid updates take precedence and keep the latest state. Simultaneous construction of different types gets a single general report. `Building::completedAt` and `Battle::baseHitAt` distinguish completion and incoming damage from sales, captures and changes to the building count. Returning to the main menu, resetting the battle, muting speech or losing the audio endpoint clears the channel. The client separately announces allied Garage capture and loss, bridge completion and refits.

[Music](../assets/music) ships in stereo Ogg Vorbis. The two 48 kHz menu tracks are Steel Run (`title`, 106 seconds) and the original theme (`command`). Missions use Long Winter (`mission-2`) during quiet periods, Switchyard (`mission-1`) for skirmishes and Voltage (`mission-3`) for sustained combat at 24 kHz. OpenAI Sound generated the instrumental pieces. The original signed 16-bit little-endian PCM files remain in the source tree. Engine, track and hydraulic loops still ship in raw PCM.

[Sound loading](../src/sound_files.cpp) checks the WAV override first, then the matching Ogg file. Music replacements need the matching stereo sample rate and a duration between one and 180 seconds. Each [German call](radio.md#recordings) decodes to 24 kHz mono. The loader bounds sample and file sizes and decodes outside the mixer lock. [Combat recordings and credits](sound-effects.md) document the edited weapon and blast effects.

`MissionScore` samples nearby weapon and explosion events before the battle volume slider. Every 250 ms the mixer smooths the capped event weight. A single burst cannot raise the level. Each step down requires three seconds below its release threshold. The equal-power crossfade takes two seconds going up and four going down. Each track keeps its own playhead and loops with a three-second overlap. Missing tracks fall back to an available recording. No file reads or decoding occur in the mix callback.

Menu and mission music fade between each other over one second. Pausing keeps mission music playing. **Settings → Music** controls both, with mission music at 65% of the menu gain.

### Ogg Vorbis decoder

The [CMake target](../cmake/vorbis.cmake) `XiphVorbisFile` builds one shared library from the [Xiph.Org sources](../third_party/xiph/README.md). It combines libogg 1.3.6 with libvorbis and libvorbisfile from 1.3.7. MSVC links the C runtime statically with `/MT`. The game loads the decoder on demand, so a missing library cannot prevent the operating system from starting the executable.

| Runtime | Library relative to the installation root |
|---|---|
| Windows x64, full and demo | `assets/lib/vorbisfile.dll` |
| macOS build tree, relative to the executable | `assets/lib/libvorbisfile.dylib` |
| macOS app, relative to the bundle | `Contents/Resources/assets/lib/libvorbisfile.dylib` |

Every copy ships with the [Xiph.Org copyright notices and license terms](../third_party/xiph/LICENSE.txt) in the same directory. The [Mac packager](../tools/package-macos.sh) checks the library architectures, signs the library before sealing the bundle, then verifies both signatures in a fresh extraction of the ZIP.

The [loader](../src/vorbis.cpp) resolves an absolute path from the running executable. Changing the working directory or `PATH` cannot redirect the codec lookup. The loader checks the Ogg page sequence, checksums and final frame count, then passes compressed bytes to libvorbisfile through memory callbacks. It rejects chained streams, unexpected channel counts or rates, and partial reads. The game prepares interleaved signed 16-bit samples at the recording's native rate and channel count before playback. The real-time mixer reads PCM already in memory. Loading the library, reading files, allocating decode buffers and decompressing recordings all happen outside the audio callback.

If the library is missing, damaged or incompatible, check the warning in the log and restore `assets/lib` from the matching package. A valid WAV override can still play. Missing music tracks and radio clips are skipped, vehicle PCM loops remain available and combat effects retain their procedural fallback. One damaged recording does not disable the rest of the bank.

Run `ctest --test-dir build/Release --output-on-failure -R "^(audio|effect_audio|vorbis.*)$"` for the Windows audio checks. Substitute `build/macOS/Release` for macOS or the corresponding Demo build directory for the decoder checks. The `vorbis` tests cover the supplied recordings and unavailable or incompatible libraries. Use `dumpbin /dependents build\Release\bin\assets\lib\vorbisfile.dll` from an x64 Developer Command Prompt to check for unexpected runtime dependencies.

### Output

On macOS the [AudioQueue callback](../src/audio.cpp) holds the mixer lock through enqueue so a buffer returning from idle cannot overtake the previous block. Playlist mixing computes equal-power gains only during transitions. Accelerate applies the same hyperbolic tangent limiter to a block of stereo samples at once.

On Windows, [audio output](../src/audio.cpp) uses an event-driven shared-mode WASAPI stream. The worker opens the default render endpoint on demand and releases it after about one second of silence. Windows handles sample-rate and channel conversion. On an endpoint error or timeout, the worker releases the stream, clears pending voices and waits one second before accepting new cues. A later cue can reopen the default endpoint. Automated captures and smoke tests mute audio.

## Profiles and translation

English strings serve as keys. Supply all six translations in each row of the [language catalog](../src/i18n.cpp). Production cards show the portrait and cost. The tooltip carries the localized name, statistics and any unmet requirement. The [translation suite](../tests/translation_tests.cpp) checks coverage, glyphs, malformed sequences and icon bounds.

The macOS client stores preferences, locale and designs in `~/Library/Application Support/TitanCommand/blueprints.txt`. Windows stores them in `%LOCALAPPDATA%\TitanCommand\blueprints.txt`. Automated captures and smoke tests skip this file for repeatability. The UTF-8 reader accepts an optional byte order mark and either LF or CRLF line endings. The header consists of `TITAN-COMMAND 1` and a locale code on separate lines.

The optional `voices N` line stores the unit voice level from 0 to 100. Earlier profiles default to 85. The optional `options` line stores integer levels for master, battle, interface and ambience, followed by pan speed, fullscreen, FPS, music, the graphics preset and fullscreen mouse speed. The fullscreen field is retained for file compatibility. The launcher selects the session's display mode after reading this record. Volume levels range from 0 to 100, pan speed from 50 to 180 percent and mouse speed from 50 to 300 percent. The mouse speed defaults to 150%.

| Platform | Graphics preset ID | Fields after mouse speed |
|---|---|---|
| Windows | Automatic (0), DX11 (1), DX11 Lite (2), Vulkan (3), DX12 (4), OpenGL (5), WARP (6) | Ray tracing off (0) or on (1, default). Both DX11 presets use Safe startup with software fallback. |
| macOS | Automatic (0), Metal (1), OpenGL (2) | MSAA flag, then ray quality off (0), adaptive (1, default) or full resolution (2). |

Each plan line contains five part indices and a quoted design name. A Harvester plan appends the token `harvester` and reserves all three weapon fields as zero. Ship and aircraft plans append `ship` or `air`. They store the deck or airframe in `drive`, the payload in `left` and zero in the other three fields. Ground combat plans keep the original format without a suffix. The reader skips invalid records. When saving a duplicate name, the client leaves room for a unique numeric suffix within the 96-byte limit and truncates at a UTF-8 character boundary. The writer creates a sibling temporary file and replaces the saved file with `MoveFileExW` on Windows or `std::filesystem::rename` on macOS.

## Illustrated catalog

[The illustrated catalog](catalog.html) is a standalone HTML file with parallel English and Russian descriptions. The [generator](../tools/catalog.cpp) reads the game's structure and unit specifications, exercises production prerequisites, measures the opening Line tanks and measures individual Workshop components against reference configurations. The [portrait rasterizer](../src/portrait_raster.hpp) is shared with the purchase panel. Workshop images isolate each component, including the faction-specific leg sets, roof modules and naval weapons. The Windows and macOS encoders use the native image libraries. No game installation, network access or web server is required to view the result.

After configuring a Release build, run these commands from the repository root in an environment where CMake is available. On macOS substitute `build/macOS/Release` for `build/Release`.

```sh
cmake --build build/Release --target update_catalog
ctest --test-dir build/Release -R "^catalog$" --output-on-failure
```

The [catalog test](../tools/catalog.cmake) regenerates the text in memory and checks it against the committed file. It checks the number and framing of JPEGs and detects changes in the model sources without demanding identical bytes from different native encoders. It never writes to the source tree. The update target replaces the file only after generation succeeds.

When behavior changes, review both languages in the [roster notes](../tools/catalog_notes.hpp), [neutral sites](../tools/catalog_sites.hpp) and the Workshop descriptions. Edit [the template](../tools/catalog.html.in) for layout changes. Regenerate the catalog, inspect the affected portraits and include the HTML with the changes. The test can detect changed values and stale generated text, but cannot infer a new ability from combat logic.

## Build and test

On macOS, follow the [build instructions](../README.md#macos). Run `./build.sh Release gpu-test` to include the 35 shared captures, presentation and resize tests, renderer selection, RT modes and a [raster comparison](../tests/mac_raster.mm). The comparison checks the range of brightness and the mean absolute RGB difference on Pier 07 at tick 120. It allows up to four code values per channel on average to accommodate driver differences. To repeat only the comparison, run `ctest --test-dir build/macOS/Release -R raster_parity -V`. CTest regenerates both PNGs first.

Build on Windows x64 with Visual Studio (Desktop development with C++), the Windows SDK with FXC, the Vulkan SDK with `glslc`, CMake 3.25 or newer and Ninja. Both Windows editions place the Vulkan binaries in `assets/shaders`. The demo uses compiled stock maps. Run `build.bat Release` for the game or `tests.bat` to build it and run the 44 standard CPU tests. With Python 3.11 or newer, CMake also registers [audio_sources](../tests/build_audio_tests.py) to check the input bank, line order and preservation of finished clips. Enable [TC_RELAY_TESTS](../relay/README.md#automated-checks) in a separate build directory to add four loopback relay checks. Use the [Windows packager](../tools/package.ps1) to distribute `TitanCommand.exe` and its complete `assets` folder. The same `TitanCommand.exe` serves all graphics modes. Players can select a renderer at launch without installing either SDK.

### Visual Studio solution

Open the checked-in [TitanCommand.sln](../TitanCommand.sln) in Visual Studio 2026. The solution uses the installed default MSVC toolset. Choose **x64** and **Debug**, **Release** or **Demo**. Press **F5** to launch the **Titan Command** startup project. **Core** builds the shared game code. **Vorbis** builds the decoder from the [bundled Xiph.Org sources](../third_party/xiph/README.md). **Shaders** uses the Visual Studio CMake and Ninja tools, the Windows SDK and the Vulkan SDK at `VULKAN_SDK`.

From an x64 Developer PowerShell at the repository root, build and run the game with MSBuild. The optimized builds can each be packaged directly from their output directory.

```powershell
msbuild .\TitanCommand.sln /m /p:Platform=x64 /p:Configuration=Debug
.\bin\x64\Debug\TitanCommand.exe --windowed

msbuild .\TitanCommand.sln /m /p:Platform=x64 /p:Configuration=Release
.\tools\package.ps1 -Bin .\bin\x64\Release

msbuild .\TitanCommand.sln /m /p:Platform=x64 /p:Configuration=Demo
.\tools\package.ps1 -Demo -Bin .\bin\x64\Demo
```

MSBuild keeps intermediate files under `build\vs\x64`. The [packager](../tools/package.ps1) writes a ZIP and an unpacked copy to `build\packages`. Add `-Replace` to refresh a package whose existing folder and ZIP still match. Without `-Bin`, the packager reads the batch build under `build\Release\bin` or `build\Demo\bin`.

The [Shaders project](../projects/Shaders.vcxproj) builds the `windows_shaders` target once per shader change. All three configurations reuse its cache under `build\vs\x64\shaders`. The [runtime copy step](../projects/Runtime.targets) stages each edition's assets separately. Only Debug and Release copy the external map files.

When adding or removing a C++ source, update [CMakeLists.txt](../CMakeLists.txt) and the corresponding Visual Studio project and filters. [Core](../projects/Core.vcxproj) contains the Titan models and simulation. [Titan Command](../projects/TitanCommand.vcxproj) contains the Windows client. Keep platform-specific build settings in [Common.props](../projects/Common.props) consistent with CMake.

### Skirmish terrain preview

The Skirmish browser builds a separate opening position from the selected TCMAP and current deployment. It never advances combat or clears sight on the suspended match. The diagram and the 3D window share one orientation and the diagram clips the view outline at sector boundaries. Panning the preview changes only its camera. The interface masks the rest of the same render pass. A single worker prepares CPU geometry for changed landscapes, with the terrain layer kept alive until completion. Only the presentation thread uploads a matching mesh. Leaving setup restores the appropriate menu, editor or game world.

After a Windows Release test build, run the following Vulkan check from the repository root. It exercises rapid selection, all nineteen layouts, a custom terrain edit and a return to the suspended match. Captures go to `build/Release/map-tour`.

```powershell
Push-Location build/Release
try { .\editor_tests.exe bin/assets/maps --preview } finally { Pop-Location }
```

### CMake checks on Windows

To include the graphics tests, run these commands from an x64 Developer PowerShell.

```powershell
cmake -S . -B build/gpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DTC_GPU_TESTS=ON
cmake --build build/gpu --parallel 8
ctest --test-dir build/gpu --output-on-failure --timeout 300
```

[CMake](../CMakeLists.txt) stages five music tracks, three vehicle recordings, four combat recordings and 186 individual German calls in `bin/assets`. The full edition also copies [TCMAP files](map-editor.md) from `assets/maps`. The [FXC build step](../cmake/dxshader.cmake) embeds fourteen Shader Model 5 programs shared by both Direct3D backends. The two scene pixel shaders take FXC about a minute each. When `dxc.exe` is present the build embeds two additional SM6.5 stages for DXR. Without DXC the game retains DX12 raster lighting. CMake embeds OpenGL 4.3 shader sources and compiles fourteen Vulkan 1.3 modules to SPIR-V 1.5 in `bin/assets/shaders`. Scene, reflection, effects and HUD each have a vertex and fragment stage. Shadows use a vertex stage alone. The three screen passes share one vertex stage. The extra `scene.rt.frag.spv` is the ray query variant of the scene fragment shader. A change to any `.glsl` file rebuilds the programs of all backends.

| CPU suites | Selected checks |
|---|---|
| [map editor](../tests/editor_tests.cpp) | Authoring and validating the nineteen packaged maps, user library, map edits, save, reload, restart and isolation of a running match |
| [battle](../tests/battle_tests.cpp), [logistics](../tests/logistics_tests.cpp) and [navigation](../tests/navigation_tests.cpp) | Combat, resource delivery, service orders and traversable routes |
| [traffic](../tests/traffic_tests.cpp) | Open factory exits, five trucks sharing a bay, common destinations, narrow lanes, uphill fire, shipyard privacy, mobile HQ damage and service site handovers |
| [production](../tests/production_tests.cpp) and [rescue](../tests/rescue_tests.cpp) | Parallel production, cancellation, technology gates, recovery flights, pad queues and emergency landings |
| [special](../tests/special_tests.cpp) | Submarine detection, transports, landing sites and siege deployment |
| [batches](../tests/batches_tests.cpp) | Model grouping, mesh replacement, camera and shadow visibility, material mip levels, particle attributes and off-screen emitters |
| [effects](../tests/effects_tests.cpp) | Bounded particle and terrain history, debris lifetime and resets |
| [rally](../tests/rally_tests.cpp) | Per-building destinations and launch orders, validation, control at three sizes, mixed production, ship clearance, aircraft and expiration of one-time Refinery flags |
| [frontier](../tests/frontier_tests.cpp) and [new orders](../tests/new_orders_tests.cpp) | Remote headquarters, medic treatment and pursuit, mine arming and veterancy, wall lines and breaches, three screen sizes, command buttons, hotkeys and groups |
| [veterancy](../tests/veterancy_tests.cpp) | Shared damage credit, hostile service sites, armor, indirect fire, unit recovery, transport and refit continuity |
| [weather](../tests/weather_tests.cpp) | Map climates, track lifetime, wet soil, road traction, fog and deterministic transitions |
| [map](../tests/map_tests.cpp) and [skirmish](../tests/skirmish_tests.cpp) | Every sector and player count, road clearance, open viaduct gaps, coastal placement, eight opening deliveries, allied fire, elimination, simultaneous objective losses with garrisons and nested passengers, building management and independent queues |
| [vision](../tests/vision_tests.cpp) | Shared sight, drill sector coverage, fading map memory and jammer interference |
| [camera](../tests/camera_tests.cpp) | Fixed vertical framing and 261,360 terrain rays over five viewport sizes, four rotations and twelve landscapes |
| [input](../tests/client_tests.cpp) and [translations](../tests/translation_tests.cpp) | Portraits, control groups, explicit demolition, minimap movement past shelters, bunker repairs, simultaneous takeovers, trail lifetime, UTF-8 profiles and localized controls |
| [menu](../tests/menu_tests.cpp) | Menu navigation, settings, profile persistence, computer player rows and native icon and cursor resources |
| [strategy](../tests/strategy_tests.cpp) and [city](../tests/city_tests.cpp) | AI economy recovery, shelter choice and evacuation, queues, refitting, Garage, Hospital and Dry Dock control, jammed facades, crowded exits, destructible cover and interrupted route repairs |
| [audio](../tests/audio_tests.cpp) and [effect audio](../tests/effect_audio_tests.cpp) | Radio, edited weapon recordings, malformed input, priority, mixing and retry timing without an audio device |
| [tactics](../tests/tactics_tests.cpp) | Patrols, stance, queued orders, formation slots and mobile service |
| [archive](../tests/archive_tests.cpp) | Checkpoints, replay, state restoration and damaged files |
| [operations](../tests/operations_tests.cpp) | Campaign progression, factions, field refits, generators and income |
| [transport](../tests/transport_tests.cpp), [orders](../tests/net_orders_tests.cpp), [duel](../tests/duel_tests.cpp) and [full match](../tests/duel_battle_tests.cpp) | Loopback TCP, command encoding, permissions, interrupted start confirmation, repeated connection loss, order recovery, AI takeover, a complete match and a deliberate divergence |
| [LAN discovery](../tests/lan_tests.cpp), [lobby](../tests/lobby_tests.cpp), [co-op](../tests/coop_tests.cpp) and [eight players](../tests/network8_tests.cpp) | UDP listings, response validation, expiry, setup input, human and AI seats, early starts, simultaneous orders, fog, asymmetric disconnects, lost handover confirmations, mixed LAN and loopback elections, recovery controls, observer vision and alliance results |
| [models](../tests/model_tests.cpp) | Culling, transformed normals, elevated geometry, animated muzzles and wreck fragments |
| [catalog](../tools/catalog.cpp) | Current field roster and designs, faction requirements, machine stats, document template and model artwork |
| [compatibility](../tests/compatibility_tests.cpp) | Adapter heuristics and fallback sequences, default fullscreen, pointer shapes, edge scrolling and six 90-second exhibition battles |

On Windows, `TC_GPU_TESTS=ON` adds **60 tests** for a total of 105 with Python. Enabling `TC_RELAY_TESTS=ON` as well runs 109 tests, including private loopback rooms with four and eight clients. The [headless room tests](../tests/room_process.ps1) run eight independent clients or four clients and four computer players on loopback. Run both with `ctest --test-dir build/gpu -V -R "^(eight|mixed)_process$"`. Inspect the seat and result receipts under `build/gpu/room-runs` and `build/gpu/mixed-runs`. Each client checks all human commanders' orders. The host then closes its sockets without sending a departure message. Survivors verify the successor, computer takeover, fresh orders and the winner after scripted HQ destruction.

The [process checks](../tests/duel_process.ps1) each run two hidden DX11 clients on loopback. Run both with `ctest --test-dir build/gpu -V -R "^(duel|coop)_process$"`. The duel host uses `--smoke-duel 0` to request an ephemeral TCP port. The other process uses `--smoke-duel PORT` to join. The co-op variant uses `--smoke-coop 0` and `--smoke-coop PORT` with an ephemeral UDP port, discovers a room with four human seats and connects via the listing. The host fills the remaining two seats with AI for a 2v2 match. Logs and panel captures go to separate directories under `build/gpu/duel-runs` and `build/gpu/coop-runs`. Both tests use loopback only. The direct duel also captures `shared-pause.png` on both clients. The guest pauses, the host attempts to resume, both players send a chat message and the guest resumes.

Run `ctest --test-dir build/gpu -V -R "^migration_process$"` for the [host migration](operations.md#automatic-host-migration) presentation check. It starts three hidden DX11 clients with `--smoke-migration` on loopback. After the host exits via the pause menu, both survivors verify command ownership, the leader, colors and AI control. Logs and captures go to `build/gpu/migration-runs`.

Four explicit raster captures use a rainy Pier 07 at tick 500 with ray tracing off. Two [image checks](../tests/windows_raster.cpp) compare Vulkan with OpenGL and Direct3D 11 with Direct3D 12. They check scene contrast away from the HUD and allow a mean absolute difference of four RGB code values per channel. Run both pairs with `ctest --test-dir build/gpu -R "^raster_(vk_gl|dx)$" -V`. CTest creates the required images first.

For local relay checks on Windows x64, the repository includes a pinned wheel for CPython 3.12. Choose that interpreter with the CMake variable `Python3_EXECUTABLE` and enable `TC_RELAY_TESTS`. To use the bundled dependency without installing it, verify the wheel through the [relay launcher](../relay/launcher.py) and set the search path in the test shell.

```powershell
python -B relay/launcher.py --check
$env:PYTHONPATH = (Resolve-Path relay/wheels/websockets-15.0.1-cp312-cp312-win_amd64.whl).Path
ctest --test-dir build/gpu --output-on-failure -R "^relay_"
```

Eight hidden-window tests cover automatic startup, DX11, DX11 Lite, WARP, simulated DX11 failure in Safe mode, OpenGL, DX12 and Vulkan. Each requests a resize halfway through the run. The 35 image tests use automatic selection and write RGB PNGs to the build directory. The Windows encoder discards HUD coverage row by row and leaves the GPU readback buffer untouched. Seventeen cover the full-size sectors. The rest cover title, settings, editor views and terrain tools, Internet rooms, Workshop, production, Shipyard placement, a fleet, jungle terrain, setup, the network screen, ultrawide allies, 1v3 and an eight-player free-for-all. CTest checks process completion. Inspect the images for visual regressions, especially at fog boundaries, on locked production cards, along shorelines, on slopes and near the edges of the ultrawide frame.

With `TC_GPU_TESTS` enabled, run `ctest --test-dir build/gpu --output-on-failure -R "(_recovery|graphics_quality)$"` for the runtime graphics checks. Each recovery test injects one loss in a running battle and requires a newly presented frame. Windows covers Vulkan, DX11, DX12, OpenGL and WARP. macOS covers Metal and OpenGL. The quality test must complete all three presets in a single run without writing preferences.

To validate shader binaries and check synchronization, install the Vulkan SDK validation layer and run these commands from the same shell.

```powershell
Get-ChildItem build/gpu/bin/assets/shaders/*.spv | ForEach-Object {
    spirv-val --target-env vulkan1.3 $_.FullName
    if ($LASTEXITCODE) { throw "Validation failed for $_" }
}
$env:VK_INSTANCE_LAYERS = "VK_LAYER_KHRONOS_validation"
$env:VK_LAYER_VALIDATE_SYNC = "1"
ctest --test-dir build/gpu --verbose --timeout 120 -R "^(vk_present|lobby_view)$"
```

Check the layer output separately. Startup details, selected device, fallback reasons and timing go to `TitanCommand.log` beside the executable or in `%LOCALAPPDATA%\TitanCommand` when the game directory is read-only. The full game also attempts to write `TitanCommand-error.log` beside the executable on fatal startup errors. The Windows demo keeps both logs and F12 captures in `%LOCALAPPDATA%\TitanCommandDemo`.

## Capture examples

Run `tests.bat` or `build.bat Release` first. The [launcher](../run.bat) uses `build/Release/bin/TitanCommand.exe`. Run these examples from the repository root. The default capture and windowed resolution is 1600 × 900. Borderless fullscreen follows the monitor.

```powershell
.\run.bat --capture Pier07.png
.\run.bat --workshop --capture Workshop.png
.\run.bat --shipyard --focus 315 455 --capture Placement.png
.\run.bat --ticks 240 --focus 164 464 --turn 2 --clean --capture Mining.png
.\run.bat --arena jungle --teams 1122 --demo --ticks 3300 --focus 0 0 --turn 3 --capture Jungle.png
.\run.bat --arena pier --demo --ticks 3900 --focus 339 464 --turn 1 --units --capture Harbor.png
.\run.bat --menu --width 1920 --height 1080 --capture Title.png
.\run.bat --dx11 --lite --menu --ticks 450 --capture MenuLite.png
.\run.bat --dx12 --rt on --demo --ticks 460 --units --arena pier --width 3440 --height 1440 --capture PierRT.png
.\run.bat --dx12 --rt off --demo --ticks 460 --units --arena pier --width 3440 --height 1440 --capture PierRaster.png
.\run.bat --options --lang ru --width 960 --height 540 --capture Settings.png
.\run.bat --menu --maps --arena polar --teams 11112222 --colors 36258147 --width 1920 --height 1080 --capture Setup.png
.\run.bat --teams 1122 --colors 3471 --ticks 450 --width 3440 --height 1369 --capture Allies.png
.\run.bat --teams 1222 --arena desert --ticks 800 --defense --capture Outnumbered.png
.\run.bat --players 8 --arena canyon --demo --ticks 410 --capture FreeForAll.png
.\run.bat --vulkan --rt on --arena jungle --teams 11112222 --demo --ticks 5750 --width 3440 --height 1440 --capture VulkanRT.png
```

The [renderer comparison](../README.md#compare-the-renderers) repeats the last line with the switches of the other modes.

The examples use the same fixed battlefield camera as interactive play. Set `--focus` to position the camera in world coordinates. For reproducible comparisons, keep the roster, simulation tick, rotation and resolution the same between builds.

| Argument | Behavior |
|---|---|
| `--terrain-editor` | Open the field editor with terrain tools selected. |
| `--editor` | Open the [tactical map editor](map-editor.md) on the chosen sector. Capture and smoke sessions skip the user library. |
| `--field-editor` | Open the field view directly. Offscreen editor captures accept `--focus X Z`, `--turn 0..3` and `--clean` to frame a landscape without the palette at the fixed battle scale. Use `--arena pier --players 4 --field-editor --capture field.png` for an offscreen check. |
| `--menu` / `--options` | Select the title screen or settings for a capture. No arguments opens the main menu. Match arguments go directly to staging. |
| `--quality-test --width 1920 --height 1080 --smoke 270` | Compare the three detail presets, log the results and exit without saving changes. Omit `--smoke 270` for interactive review. |
| `--simulate-device-loss 3 --smoke 10` | Inject a loss after three successful frames and require a successful presentation after recovery. |
| `--arena pier` | Select a [sector code](../README.md#battlefields). Use `cut` for a 1v1 or `basin` for a 2v2 by default. |
| `--players N` | Select a local free-for-all with two through eight commanders. |
| `--mission N` | Start [campaign](operations.md) operation 1 through 17. |
| `--training` | Start the guided Knife Pass battle. |
| `--archive` | Open the local save and replay browser. |
| `--night` | Select night lighting for a skirmish or a hosted game. |
| `--internet` | Open the Internet tab without connecting. The host chooses whether to list the game. |
| `--lobby` | Open the network panel with the specified match setup. No socket opens automatically. |
| `--host PORT` / `--join IPv4 PORT` | Start or join a [direct match](operations.md#network-play) on a trusted network. Only the host supplies the roster. |
| `--humans N` | Reserve the first 2 to 8 seats for people, including the host. Use with `--host` or `--lobby`. Example `--teams 11112222 --humans 6` gives six people and two computers. Without an explicit roster the game creates N human seats. |
| `--teams DIGITS` | Set both the roster size and the alliance for each slot. Equal digits are allies. Use `1122` for 2v2, `1222` for 1v3 or `1234` for four independent players. |
| `--colors DIGITS` | Supply one distinct digit per active slot after choosing the roster. In order, 1–8 select blue, red, green, yellow, purple, orange, cyan and pink. |
| `--demo` / `--ticks N` | Give the AI all active slots or simulate 0–36,000 ticks before the first frame. With `--menu`, the ticks advance the exhibition. |
| `--focus X Z` / `--shipyard` | Center on a world position or start in Shipyard placement mode. A zero-tick offscreen shoreline preview builds a coastal Factory with starting funds and advances 14 seconds if the initial HQ cannot reach water. |
| `--turn N` | Set a camera quarter-turn from 0 to 3. |
| `--width W --height H` | Set dimensions from 960 × 540 to 4096 × 2160. |
| `--lang CODE` | Use `en`, `de`, `fr`, `es`, `it`, `ru` or `uk`. |
| `--workshop`, `--maps`, `--help` | Start in the Workshop, skirmish setup or field manual. |
| `--units`, `--designs`, `--defense` | Select a sidebar tab. The default is Base. |
| `--clean` / `--capture FILE.png` | Hide the HUD or write a single offscreen frame. |
| `--smoke 60` | Present 60 muted frames in a hidden window and resize at frame 30. |
| `--windowed` | Start in a normal window with the native cursor. |
| `--auto` / `--safe` | Force automatic selection or begin directly with DX11 and fall back to WARP. Explicit API switches override the saved renderer. |
| `--vulkan`, `--dx11`, `--dx12`, `--opengl`, `--warp` | Require one renderer for this launch and disable automatic fallback. |
| `--lite` | On Windows, automatic selection starts with DX11. DX11 and DX12 use a 1440 × 810 pixel budget and up to 1024² shadows. Vulkan and OpenGL keep native dimensions. Hardware modes disable MSAA and ray tracing. On macOS, the switch disables both features. The saved MSAA setting alone leaves Metal ray quality unchanged. |
| `--adapter N` | Select a zero-based hardware DXGI index. OpenGL and WARP reject this switch. |
| `--safe --simulate-gpu-failure --smoke 8` | Inject a failure before initializing the first candidate and exercise WARP fallback. |
| `--benchmark N` | Warm up for five frames, then time 5–3,600 frames. With `--battle-benchmark`, the upper limit is 3,600,000 frames. On macOS keep the window visible for Metal presentation timestamps. On Windows the benchmark uses a hidden window. |
| `--rt on` / `--rt off` | Override the saved preference. Use `on` for ray queries on supported Vulkan, DX12 or Metal devices. Metal uses its adaptive mode. Use `off` for raster lighting. |
| `--rt full` | macOS only. Request Metal ray tracing at full display resolution. Use `--rt on` for automatic resolution adjustment. |

## Limitations

Windows uses Win32, GDI, WIC and WASAPI. macOS uses Cocoa, Metal or OpenGL, Core Text, AudioToolbox and Accelerate. The simulation and model builders are independent of these APIs. Ray queries only see submitted casters. With raster lighting, Metal, Vulkan and OpenGL use one horizontal reflection plane while Direct3D approximates the sky in water. Weather evolves with the simulation tick. Wind, cloud cover and precipitation affect the scene. Effect sprites are tested against the depth of opaque geometry but not sorted among each other. Sky visibility only knows the surfaces on the screen. Movement and direct-fire checks use the 3D terrain and obstacles.
