# Rendering and development

## Project map

| Area | Entry points |
|---|---|
| Win32 window, launch options and fixed-step loop | [main.cpp](../src/main.cpp) |
| Menus, exhibition battle, pointer and Win32 resources | [front.cpp](../src/front.cpp), [exhibition.cpp](../src/exhibition.cpp), [pointer.hpp](../src/pointer.hpp) and [titan.rc](../assets/titan.rc) |
| City cover, crossings and forward repair models | [city.cpp](../src/city.cpp), [district.hpp](../titan/arena/district.hpp) and [depot.cpp](../src/depot.cpp) |
| Commands, selection and frame composition | [client.cpp](../src/client.cpp) |
| Economy, combat and movement | [battle.hpp](../src/battle.hpp) and [battle.cpp](../src/battle.cpp) |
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
| Direct3D 11, WARP and Direct3D 12 | [d3d11.cpp](../src/d3d11.cpp), [d3d12.cpp](../src/d3d12.cpp) and [HLSL](../shaders/command.hlsl) |
| Inline ray queries | [Vulkan geometry](../src/vulkan_rays.inc), [GLSL](../shaders/rays.glsl), [DXR geometry](../src/dxr12.inl) and [HLSL](../shaders/dxr.hlsli) |
| Terrain materials, bumps and roads | [ground.glsl](../shaders/ground.glsl) |
| Lighting, water, team colors and ground marks | [scene.frag](../shaders/scene.frag) and [common.glsl](../shaders/common.glsl) |
| Planar reflections | [reflection.vert](../shaders/reflection.vert) and [reflection.frag](../shaders/reflection.frag) |
| Specialist units, boarding, siege transitions and sonar | [special.cpp](../src/special.cpp), [expedition.inc](../src/expedition.inc), [vision.cpp](../src/vision.cpp) |
| Automatic recovery, pad approach and bay arbitration | [rescue.cpp](../src/rescue.cpp) |
| Battlefield history and memory bounds | [aftermath.cpp](../src/aftermath.cpp), [stress test](../tests/effects_tests.cpp), [measurements](effects.md) |
| Building geometry, terrain placement, units and effects | [outpost.cpp](../src/outpost.cpp), [models.cpp](../src/models.cpp) and [effects.cpp](../src/effects.cpp) |
| Text, icons, sidebar, Workshop and hit boxes | [hud.cpp](../src/hud.cpp), [interface.cpp](../src/interface.cpp) and [layout_ui.hpp](../src/layout_ui.hpp) |
| Model portraits and locked cards | [portraits.cpp](../src/portraits.cpp) and [hud.frag](../shaders/hud.frag) |
| Language catalog and local persistence | [i18n.cpp](../src/i18n.cpp) and [profile.cpp](../src/profile.cpp) |
| Procedural audio, WASAPI and AudioQueue output | [mixer.hpp](../src/mixer.hpp) and [audio.cpp](../src/audio.cpp) |

## Launch and settings

The main menu opens on a separate [exhibition battle](../src/exhibition.cpp). It shares the loaded sector and meshes with the player’s match. It has its own units, clock, effects and tracks. A search finds a clear stretch of ground along world X, which projects from top left to bottom right at turn zero. Two columns of 24 troops approach on five lanes. Every 15 simulation ticks the director replaces losses, moves reserves closer to the weaker front and wears down stragglers and units that push too far past the center. Neither side has an HQ or a victory objective.

Starting a match leaves the player in staging. Returning to the main menu from Pause keeps the match in memory. Resume restores its original camera and world state. The Workshop uses a separate studio view. Settings can change display mode immediately. Renderer and ray tracing preferences take effect at the next launch. Mouse speed scales raw fullscreen motion immediately and is independent of camera scrolling speed.

### Fullscreen and pointer input

The default is borderless fullscreen on the current monitor. After the first frame, [PointerLock](../src/pointer.hpp) makes the focused window topmost, registers for raw mouse input, hides the native cursor and clips it to one pixel in the center. Raw motion updates a separate on-screen position for the HUD pointer, picking, dragging and orders. Focus loss, minimization, returning to windowed mode and shutdown release the lock and remove topmost status. Use `--windowed` to start with a normal window.

[Win32 resources](../assets/titan.rc) embed a multi-size robot portrait for the EXE as 101 and a 32-pixel Repair cursor as 102. In windowed mode `WM_SETCURSOR` and the presentation loop update the native pointer. In fullscreen the HUD draws an arrow, attack crosshair or Repair wrench. The wrench takes priority over attack feedback until the next click or cancellation.

Edge scrolling feeds the same camera movement as WASD or the arrow keys. The active strip is 3–10 pixels wide based on UI scale. Keyboard direction takes priority on each axis. Holding Shift accelerates movement. Ctrl, menus, loss of focus, box selection, minimap dragging and middle-button panning suppress edge scrolling.

## Skirmish state

The local client controls player 0. Each other active slot runs its own AI. The F2 panel edits a draft `Skirmish` and sector choice. Each AI row cycles through three difficulty levels and four tactics. Deploy commits the roster and map to a new battle. See [computer commanders](simulation.md#computer-commanders) for the action schedules. Cancel discards the draft, and Restart reuses `Battle::settings`. The match needs two to eight active slots, at least two alliances and a unique color per player. Each color swatch swaps two entries. On reset the simulation also fills unused slots with distinct colors so a short command-line roster can later expand to eight.

The `team` field on a unit, building or effect is the **owner slot**. Use owner equality for orders, production, mineral deliveries, repairs and building rights. Use `Battle::allied` to resolve hostility, splash damage, drill contests and victory. Allied forces share sight and remain visible on the minimap without Radar. Each eliminated player releases their drills. While opposing alliances remain, the simulation removes that player's units and buildings and continues the battle. The winner is a surviving slot, so the client tests whether that slot and player 0 are allies. If all sides lose their final HQ on the same tick, surviving unit counts decide the result by alliance. A tie favors the lowest active slot.

`deploymentSites` reserves eight yards on each sector. The terrain, cover exclusions and painted aprons use the same positions. `startPoint` snaps the selected yard to the HQ grid for both the preview and deployment. The two-player layout keeps the original coastal starts. In 2v2 and 4v4 the first half of the roster deploys south and the second half north. The larger match layout assigns two fields to each of the eight possible yards and eight fields to the interior. All player counts retain the same 24-field mineral budget.

A deposit is a collection of passable mineral cells. Generation ranks cells by their occupied neighbors, so field edges thin out even at an irregular shore or a cutout around cover. The `rich` flag identifies high-value deposits. Harvester `richCargo` tracks their contribution to the load. The model picks a gold, mixed or multicolored pile independently of cargo height.

The Repair, Sell and Power controls operate on completed structures owned by player 0. The simulation computes the sale quote and refunds queued orders when a sale clears the site. Power switching refreshes demand and stops the building's active functions. Civil repairs run before that check and bill at most five credits every six ticks. See [Managing buildings](field-guide.md#managing-buildings) for command behavior.

`Battle::techIssue` checks completed, enabled prerequisites by owner, including the producer for unit orders. `partIssue` checks the whole design. The Technology Center also requires Radar, so removing Radar affects both tiers. The sidebar, Workshop, AI and production queues consult the simulation rules. A queued design waits while the owner lacks a required building. Blueprint data survives the loss.

Control groups store unit IDs for keys 0–9. The client clears groups at deployment and removes lost IDs during play. A group portrait and its number key recall the same list. Double-click selection uses the visible battlefield and `unitClass`. All Harvesters share a class. A modular boat or aircraft uses its payload, and a custom ground unit uses its roof and arm loadout. A fresh selection box chooses armed units, support units or Harvesters in that priority order. Shift keeps deliberate escorts. The client also separates Harvesters on clicks and group recall. Automatic Carriers never participate.

Production cards count matching work across all owned producers. Shift orders up to five units, Ctrl removes the most recent matching job, and both modifiers together remove up to five. A refit snapshots a compatible loadout and locks one vehicle to a pad. The bay accepts one arrived refit at a time. See [refit behavior](simulation.md#ground-vehicle-refits).

Aircraft targeting uses `canAttackAir` for direct orders, AI decisions and automatic acquisition. Rocket infantry, missile-equipped ground units, missile boats, missile defenses and gun or laser drones can engage aircraft. Bombers and ground-based machine guns, cannons, lasers and flamethrowers cannot. A mixed group routes the attack only to eligible units.

### Visibility and interference

[Battle::updateSight](../src/vision.cpp) rasterizes sensor disks on a **150 × 150 grid** of 8 m cells. Each cell has one bit per commander for sight and another per commander for interference. Each sensor contributes to every allied slot. When a sight bit clears, the simulation records that slot’s last visible tick. Hidden opponents disappear immediately from targeting and model submission. Scouted ground stays bright for two seconds, then fades over three seconds. Mineral counts on the local map retain the last observed amounts.

Each cell belongs to the nearest of five drilling rigs, including cells offshore. The simulation caches that partition and updates the alliance masks as ownership changes. Capturing a rig immediately covers its sector for the owner and allies. Losing it removes that source of sight. The small radar on the rig turns faster under an owner. A held field depot contributes its own 76 m sensor disk.

A powered Jammer masks enemy sight over a 126 m radius. A vehicle roof or ship module covers 94 m. Sight within 68 m of an allied unit or 38 m of an allied structure takes precedence. Interference immediately obscures remembered terrain, preserving its last-seen timestamp for when the signal clears.

`Battle::packFog` appends four local fog values per `vec4` after the variable-length ground marks. The first tile’s Z and W components hold the offset and grid width. A separable five-tap filter softens the presentation. [fog.glsl](../shaders/fog.glsl) interpolates between nearby cells for the world and minimap. Values of 0, 0.64 and 1 represent clear ground, fully dimmed memory and complete shroud. Use `canSee` for gameplay checks and `explored` for remembered terrain.

## Rendering contract

### Fixed camera and picking

Coordinates use metres, with Y up, X east and Z south. The battlefield always spans **208 m vertically at the focus plane**. This applies to live games, demos and offscreen captures. The width in metres is `208 × width / height`. Resizing a window changes how much ground fits horizontally. Panning, Q/E turns, hiding the sidebar, switching to autopilot and jumping via the minimap preserve the vertical span. The Workshop creates its own orthographic camera for the model preview.

The central ray follows a cube diagonal through all four rotations. For view-space Z increasing toward the viewer, clip W equals `1 − kZ`, where `k` is the inverse eye distance. The lens reduces perspective distortion on ultrawide displays. Scaling the sidebar offset by W keeps the focus centered on the battlefield. The matrix uses reversed depth. The CPU applies the same divisor for selection, markers and effects. The route overlay clips segments before dividing by W.

Every pixel defines a ray through the focus plane. Building selection intersects that ray with the building bounds. Terrain picking advances through the heightfield triangles to find the first visible crossing. Middle drag holds the picked terrain elevation under the pointer. The radar projects the camera’s right and down vectors onto the map. Its white outline comes from intersecting the four corner rays with sea level, then clipping the result against the map edges. Blank corners of the minimap never issue orders.

`Client::aim` resolves the target for both the cursor and the order, including nearby minimap icons within Radar visibility. The crosshair updates as units move under a stationary mouse. A rejected attack leaves the starting clock and the previous command marker alone. Offscreen captures can include a HUD targeting ring. F12 in locked fullscreen also records the drawn pointer. Native Windows cursors are outside the rendered frame.

### Ground geometry and materials

The five outdoor sectors use physical heightfields. Pier 07 keeps a level industrial quay. [Terrain](../titan/arena/terrain.hpp) divides each 1,200 m square into 300 × 300 cells with two triangles per 4 m cell. The mesh, foot placement, cursor picking and projectile sweeps use the same heights. Generation smooths the grid, levels the eight construction yards and tapers the terrain to a flat bank. Building skirts extend below the center height to meet the downhill side of a foundation. The signed distance to the shoreline uses a separate 1 m grid.

[Ground shading](../shaders/ground.glsl) adds finer detail in world coordinates so adjacent chunks meet cleanly. The `relief` function returns a noise value and its two analytic derivatives. The material combines those slopes with the mesh normal for bump lighting. Fine detail fades as the projected area of a pixel grows. These small surface features affect shading only.

| Sector | Material details |
|---|---|
| Pier 07 | Concrete slabs, chipped joints, fractures, drains and worn pedestrian crossings |
| Red Canyon | Sandstone strata and eroded shelves |
| Polar Station | Windblown drifts and smoother blue crust |
| Jungle Ruins | Exposed soil, leaf litter and patches of vegetation |
| Wind Cape | Graded concrete aprons blending into turf |
| Sahara | Wind ripples on dune faces and darker sand in troughs |

Keep the road centers and moisture function in `roads` aligned with [surfaceAt](../src/logistics.cpp). The simulation uses a 9 m road half-width and a mud threshold of 1.08. The shader blends the shoulders with loose aggregate and adds tire wear, skid arcs, worn paint, gutters, crater scars and puddles. The minimap uses the simulation’s surface classes.

### Ruined districts and roads

[Sector generation](../titan/arena/sector.hpp) reserves the deployment yards, drill sites, mineral seeds and coastline before placing cover. `touchesRoad` tests the whole footprint against road and shoulder bands. Keep it aligned with the road axes when changing a sector. Approaches and buildings use rectangular collision bounds. Decorative balconies, broken windows and exposed steel share the parent obstacle. Bullet and movement checks do not track individual façade openings.

Each sector includes four pairs of broken viaduct approaches. The two approach footprints block movement. The missing span leaves a 34 m opening over a usable road. An Engineer can open both approaches by rebuilding the junction at grade. Two other city lots contain neutral repair depots. [City simulation](city.md) tracks damage, roof height, progress and ownership separately for each match. Cover uses stable lot indices. Losing floors lowers the collision ceiling for shots. Clearing a lot or finishing a crossing updates the navigation graph. The renderer keeps the last observed stage under fog. [city.inc](../titan/arena/city.inc) generates floor slabs, damaged cladding, rebar, roof details and rubble. `masonry` in the ground shader weathers the concrete and brick surfaces. Wind Cape has the densest urban layout. Natural outcrops use fractured, sloping strata, separate rock spires and loose stones at the base.

### Assets and draw submission

On a sector change the client builds the arena and model library, uploads vertices and indices to the selected backend and releases the CPU mesh. Draw chunks keep a mesh range, bounds and a shadow flag. The fixed camera uses one mesh per chunk. The client tests terrain and water chunks against the frustum, with extra room for nearby shadow casters. The model renderer culls distant structures and drills as well as units, mineral cells and debris.

The external art file [arenas.bmp](../assets/arenas.bmp) contains a 3 × 2 sheet of sector previews. Keep the uncompressed 24-bit BGR format and bottom-up row order. [HUD initialization](../src/hud.cpp) combines it with GDI glyphs, model portraits and six generated minimaps in a 4096 × 2048 RGBA8 atlas (32 MiB). The live title scene uses the same procedural world geometry and materials as a match.

[Portrait generation](../src/portraits.cpp) builds an extra model library at HUD initialization. A CPU rasterizer transforms articulated meshes, clips buried building foundations and depth-tests shaded triangles at 288 × 288 pixels. It downsamples each tile to 144 × 144 in the portrait region of the atlas. The sheet includes structures, preset units, 96 custom combat rigs, eight Harvesters and six configurations each for ships and aircraft. Keep `portraitId` and the enumeration in `bakePortraits` consistent when changing parts. Production, selection, control groups and the Workshop share the tiles. `hud.frag` desaturates locked portraits, so they need no duplicate texture.

The [32-byte vertex](../titan/world/mesh.hpp) contains position, packed normal and ambient occlusion, UV, square-root RGB and a material index. Mesh baking and the shaded vertex stages use signed cofactors to transform normals under nonuniform scales and reflections. Local coordinates keep cladding seams, rust, wear and grime attached to their surfaces. `Paint` entries carry hull, stripe and lamp colors for each owner. Keep [renderer.hpp](../src/renderer.hpp), [common.glsl](../shaders/common.glsl) and [command.hlsl](../shaders/command.hlsl) in sync with the HUD palette.

The [Gunboat](../src/gunboat.hpp) has separate transforms for the hull, stabilized turret, twin barrels and rotating scanner. The hull includes a shaped bow, armored jet pods, transom nozzles, rails and a glazed wheelhouse. The wider deck adds pontoons. A missile rack or rotating jammer array can replace the gun mount. Its motion depends on speed and time. The simulation and model use the same barrel transform for elevation, recoil and muzzle position. [Defense mounts](../src/battery.hpp) follow the same principle.

### Renderer selection

On macOS, [graphics dispatch](../src/mac/graphics.mm) selects Metal or OpenGL 4.1. On Windows, [graphics dispatch](../src/graphics.cpp) records DXGI adapters and ranks hardware before creating a rendering device. One Windows x64 executable contains every renderer. `TitanCommand.exe` delays loading Vulkan, Direct3D 12 and OpenGL until requested. Automatic startup normally tries Vulkan, Direct3D 11 and then software WARP. When the compatibility checks identify integrated, low-memory or unknown hardware, startup begins with Direct3D 11 and can fall back to WARP. `--safe` selects the same sequence on any machine. A forced API selects just that backend. See [GPU compatibility](GPU_COMPATIBILITY.md) for hardware guidance and test results.

Before each interactive attempt, the launcher records the API in `%LOCALAPPDATA%\TitanCommand\graphics.pending`. An interrupted startup can leave that marker behind. On the next Automatic launch, a Vulkan, DX12 or OpenGL marker skips those paths, while a DX11 marker selects WARP. A successful first frame clears the marker. Automatic backend selection stops at the first successful frame. Ray tracing can still fall back to raster lighting on the active backend.

| Backend | World resolution | Sun map | Water and antialiasing |
|---|---|---|---|
| Metal (macOS) | Native or adaptive in Balanced | 3072² or 1536² | Planar reflections or hardware ray queries with sight masking and up to 4× MSAA |
| OpenGL 4.1 (macOS) | Native | 3072² | Planar reflections and up to 4× MSAA |
| Vulkan 1.3 | Native | 3072² | Planar reflections, optional ray queries and up to 4× MSAA |
| OpenGL 4.3 (Windows) | Native | 3072² | Planar reflections and up to 4× MSAA |
| [Direct3D 12](dx12.md) | Native or Lite budget of 1440 × 810 | 3072² or 1024² | Optional DXR and up to 4× MSAA at native size, FXAA at both sizes |
| [Direct3D 11](dx11.md) | Native from 4 GiB dedicated VRAM, otherwise a 1920 × 1080 budget. Lite uses 1440 × 810 | 3072² native or 1024² | Up to 4× MSAA at native size, FXAA |
| WARP | 1152 × 648 budget | 512² | Software rasterization with up to 2× MSAA |

All paths use the same camera, sight data, selection logic and output-size HUD. The Direct3D paths preserve aspect ratio and use the listed pixel budgets as area limits. An ultrawide frame can therefore exceed the reference width while using fewer rows. The HUD is drawn after reconstruction. DX11 and WARP omit sun shadows when the device lacks depth comparison sampling.

Ray tracing defaults to on for eligible Vulkan and Direct3D 12 devices. Lite, OpenGL, Direct3D 11 and WARP use raster lighting. Check `TitanCommand.log` after the first frame for the actual mode. Vulkan requires acceleration structures, ray queries and buffer device addresses. DX12 requires DXR Tier 1.1 and Shader Model 6.5. Both can run the standard lighting path if the optional features are unavailable.

Each ray backend builds acceleration structures from the submitted meshes and current object transforms. The scene shader traces sunlight and short occlusion rays, then samples reflected geometry for water, wet ground and shiny metal. Both paths use the same packed vertex colors and player livery as their raster passes. The [DX12 notes](dx12.md#inline-ray-tracing) cover cache lifetime, per-frame instance data and failure handling.

### Lighting and water

The Vulkan renderer matches the requested adapter and checks dynamic rendering and color and depth format support. Windowed rendering also requires a graphics queue that can present to the surface, the swapchain extension, a BGRA8 UNORM surface with an sRGB nonlinear color space and transfer destination support.

The Vulkan command buffer prepares acceleration structures when needed and runs three rendering passes in order. OpenGL uses the same raster material model and pass order, with a clip-depth remap and a vertical flip for presentation.

1. **Sun shadow.** A 3072 × 3072 reverse-depth map covers the visible ground with padding for nearby casters. The client snaps the light projection to texels to limit shimmer while panning. The material shader averages a 3 × 3 neighborhood of depth comparisons.
2. **Planar reflection.** A single-sample color target at half width and half height has its own depth buffer. The vertex shader mirrors shadow-casting geometry across Y = 0.04 m with `y′ = 0.08 − y`. The fragment shader discards submerged geometry. Clear pixels remain transparent. The pass uses simplified lighting and the current player colors. The Workshop skips reflected draws.
3. **Scene and HUD.** Directional light, cool skylight, warm terrain bounce, contact shadows and material highlights illuminate the scene. The HUD blends over the world. The main pass uses four samples when supported. A resolved BGRA8 image feeds presentation or PNG readback.

Navigation uses Y = 0. The water surface sits 4 cm above it to cover deck markings. `waveBand` evaluates gradient noise on a triangular lattice and returns height and analytic slopes. Four bands travel along different axes and at different speeds. Broad swells distort the smaller ripples. Local wind strength modulates chop and foam. This breaks up repeating rows of highlights at gameplay height. The combined slopes distort the reflected image. A view-angle term controls the blend with the water color. Uncovered pixels and screen edges fade into a sky gradient. Signed shore distance controls shallows, foam and the transition to deep water. Wet ground near sea level samples the same reflection, fading to sky highlights on higher terrain. The raster path uses one shared height for all puddles. With ray queries active, the shader traces reflections from the surface at each pixel.

### Ground marks and effects

`Client::groundMarks` divides the battlefield into 64 × 64 tiles of 18.75 m per side. The first 4,096 entries of the storage buffer contain ranges into the remaining records. The shader visits only the marks in its tile. A mark spanning multiple tiles appears in each affected tile. These records drive contact shadows, weapon range and selection rings, lamp illumination, Refinery chevrons, impact heat and oriented wakes from boats and hovercraft. The renderer waits for the frame fence before growing the storage and overlay buffers. It updates the descriptor after storage reallocation.

Every six simulation ticks, `Client::stepWorld` samples land movement. Each trail history keeps up to 4,096 marks for at most nine seconds. Wheels and treads leave continuous strips. Infantry leave alternating boot prints. Walkers stamp the planted foot from the animation rig, including both pairs on a Strider. Mud receives full impressions, soil 71% strength and hard surfaces 37%. The fainter marks fade earlier. Water receives no tracks. The renderer suppresses marks in fog and drops hidden enemy origins to avoid drawing a trail across an unseen route.

Below half health, `damageWear` increases hull weathering, smoke and intermittent sparks on vehicles, boats and aircraft. Repairing a unit to half health or above clears this effect. Infantry are excluded.

[Effects](../src/effects.cpp) projects steam, exhaust, coil arcs, flame jets and blasts. Gas sprites and jets use reserved negative UV ranges in [hud.frag](../shaders/hud.frag). Explosions seed their particles from stable event properties so the final blast continues smoothly while game ticks are frozen. Wrecks preserve the design and pose or the building type and construction progress. Articulated pieces and structural fragments fly, spin and bounce without simulation collisions. A building destroyed at zero progress generates no finished structure.

### Presentation and capture

Vulkan keeps one frame in flight. Per-image completion semaphores prevent reuse during presentation. Temporary upload buffers and shader modules use scoped cleanup. The renderer skips geometry binding when there are no uploaded buffers or draws. Across backends, offscreen rendering uses the same scene and HUD pipelines. WIC encodes BGRA8 pixels after readback and the encoder must accept that pixel format.

F12 requests a PNG in the executable’s `captures` directory. A skipped frame leaves the request pending through a resize. The client reports success only after writing the file. Directory creation or encoding failure produces a localized message and leaves the match running. Command-line captures propagate write failures to the process exit code.

**Gameplay footage must retain the full fixed-height game view.** Record at the intended output resolution. Use panning, quarter-turns and cuts between matches to follow the action. Keep the 208 m vertical span throughout, including naval battles and model demonstrations during play. Exclude zooms, enlarged crops and close-up inserts. The Workshop preview belongs to the design interface.

## Audio

The [mixer](../src/mixer.hpp) synthesizes 48 kHz stereo float samples from oscillators, filtered noise and envelopes. A per-cue interval suppresses repeated sounds when several weapons fire together. With all 24 voices active, higher priority cues may displace lower priority ones. Result cues rank first, followed by captures, interface feedback and combat sounds. Muting clears active voices.

A separate bus reads the [title theme](../assets/command.pcm) as signed little-endian 16-bit stereo at 48 kHz. This original instrumental was created with OpenAI Sound. A short crossfade joins the end to the start in the packaged loop, which has 3,291,429 stereo frames. The mixer ramps the music in and out over one second. A missing track leaves sound effects playable. The client reports allied depot capture and loss, Engineer completion and refits separately. Only allied work and ownership changes trigger these notices.

The camera determines stereo position and attenuation. The client picks at most one visible nearby source per mechanical layer for treads, rotors, welding and ore. Shore, inland and hangar ambience use a separate level. Master, battle, interface, ambience and music gains are applied before the output limiter.

On Windows, [audio output](../src/audio.cpp) uses an event-driven shared-mode WASAPI stream. The worker opens the default render endpoint on demand and releases it after about one second of silence. Windows handles sample-rate and channel conversion. On an endpoint error or timeout, the worker releases the stream, clears pending voices and waits one second before accepting new cues. A later cue can reopen the default endpoint. Automated captures and smoke tests mute audio.

## Profiles and translation

English strings serve as keys. Supply all six translations in each row of the [language catalog](../src/i18n.cpp). Production cards show the portrait and cost. The tooltip carries the localized name, statistics and any unmet requirement. The [translation suite](../tests/translation_tests.cpp) checks coverage, glyphs, malformed sequences and icon bounds.

The macOS client stores preferences, locale and designs in `~/Library/Application Support/TitanCommand/blueprints.txt`. Windows stores them in `%LOCALAPPDATA%\TitanCommand\blueprints.txt`. Automated captures and smoke tests skip this file for repeatability. The UTF-8 reader accepts an optional byte order mark and either LF or CRLF line endings. The header consists of `TITAN-COMMAND 1` and a locale code on separate lines.

The optional `options` line stores integer levels for master, battle, interface and ambience, followed by pan speed, fullscreen, FPS, menu music, graphics, fullscreen mouse speed and the ray tracing preference. Graphics IDs select Automatic (0), DX11 (1), DX11 Lite (2), Vulkan (3), DX12 (4), OpenGL (5) or WARP (6). The two DX11 preferences use the Safe startup sequence with software fallback. Missing mouse and ray options retain their defaults of 150% and on. Levels range from 0 to 100, pan speed from 50 to 180 percent and mouse speed from 50 to 300 percent.

Each plan line contains five part indices and a quoted design name. A Harvester plan appends the token `harvester` and reserves all three weapon fields as zero. Ship and aircraft plans append `ship` or `air`. They store the deck or airframe in `drive`, the payload in `left` and zero in the other three fields. Ground combat plans keep the original format without a suffix. The reader skips invalid records. When saving a duplicate name, the client leaves room for a unique numeric suffix within the 96-byte limit and truncates at a UTF-8 character boundary. The writer creates a sibling temporary file and uses `MoveFileExW` to replace the saved file.

## Build and test

Build on Windows x64 with Visual Studio (Desktop development with C++), the Windows SDK with FXC, the Vulkan SDK with `glslc`, CMake 3.25 or newer and Ninja. Run `build.bat Release` for the game or `tests.bat` to build it and run the 24 CPU tests. Distribute `build/Release/bin` as a unit. The same `TitanCommand.exe` serves all graphics modes. Players can select a renderer at launch without installing either SDK.

To include the graphics tests, run these commands from an x64 Developer PowerShell.

```powershell
cmake -S . -B build/gpu -G Ninja -DCMAKE_BUILD_TYPE=Release -DTC_GPU_TESTS=ON
cmake --build build/gpu --parallel 8
ctest --test-dir build/gpu --output-on-failure --timeout 120
```

[CMake](../CMakeLists.txt) copies the arena sheet and PCM loop to `bin/assets` and the relevant launch scripts to `bin`. The [FXC build step](../cmake/dxshader.cmake) embeds seven Shader Model 5 entry points shared by both Direct3D backends. When `dxc.exe` is present the build embeds two additional SM6.5 stages for DXR. Without DXC the game retains DX12 raster lighting. CMake embeds OpenGL 4.3 shader sources and compiles eight Vulkan 1.3 modules to SPIR-V 1.5 in `bin/shaders`. Scene, reflection and HUD each have a vertex and fragment stage. Shadows use a vertex stage alone. The extra `scene.rt.frag.spv` is the ray query variant of the scene fragment shader. Keep the Direct3D shader inputs in sync with changes to the common uniforms, model parameters and ground records.

| CPU suites | Selected checks |
|---|---|
| [battle](../tests/battle_tests.cpp), [logistics](../tests/logistics_tests.cpp) and [navigation](../tests/navigation_tests.cpp) | Combat, resource delivery, service orders and traversable routes |
| [rally](../tests/rally_tests.cpp) | Per-building destinations and launch orders, validation, control at three sizes, mixed production, ship clearance, aircraft and Harvester behavior |
| [frontier](../tests/frontier_tests.cpp) and [new orders](../tests/new_orders_tests.cpp) | Remote headquarters, medic treatment and pursuit, mine arming and veterancy, wall lines and breaches, three screen sizes, command buttons, hotkeys and groups |
| [veterancy](../tests/veterancy_tests.cpp) | Shared damage credit, hostile depots, armor, indirect fire, unit recovery, transport and refit continuity |
| [weather](../tests/weather_tests.cpp) | Map climates, track lifetime, wet soil, road traction, fog and deterministic transitions |
| [map](../tests/map_tests.cpp) and [skirmish](../tests/skirmish_tests.cpp) | Every sector and player count, road clearance, open viaduct gaps, coastal placement, eight opening deliveries, allied fire, elimination, building management and independent queues |
| [vision](../tests/vision_tests.cpp) | Shared sight, drill sector coverage, fading map memory and jammer interference |
| [camera](../tests/camera_tests.cpp) | Fixed vertical framing and 130,680 terrain rays over five viewport sizes, four rotations and six sectors |
| [input](../tests/client_tests.cpp) and [translations](../tests/translation_tests.cpp) | Portraits, control groups, attack feedback, simultaneous takeovers, trail lifetime, UTF-8 profiles and localized controls |
| [menu](../tests/menu_tests.cpp) | Menu navigation, settings, profile persistence, computer player rows and native icon and cursor resources |
| [strategy](../tests/strategy_tests.cpp) and [city](../tests/city_tests.cpp) | AI decisions, queues, refitting, depot control, destructible cover, projectile clearance and interrupted route repairs |
| [audio](../tests/audio_tests.cpp) | All sound effects, music looping, volume routing, voice priority, stereo mixing, mute and retry timing without an audio device |
| [models](../tests/model_tests.cpp) | Culling, transformed normals, elevated geometry, animated muzzles and wreck fragments |
| [compatibility](../tests/compatibility_tests.cpp) | Adapter heuristics and fallback sequences, default fullscreen, pointer shapes, edge scrolling and six 90-second exhibition battles |

`TC_GPU_TESTS=ON` adds **25 tests** for a total of 49. Eight hidden-window tests cover automatic startup, DX11, DX11 Lite, WARP, simulated DX11 failure in Safe mode, OpenGL, DX12 and Vulkan. Each requests a resize halfway through the run. The 17 image tests use automatic selection and write PNGs to the build directory. Six cover the sectors. Eleven cover title, settings, Workshop, production, Shipyard placement, a fleet, jungle terrain, setup, ultrawide allies, 1v3 and an eight-player free-for-all. CTest checks process completion. Inspect the images for visual regressions, especially at fog boundaries, on locked production cards, along shorelines, on slopes and near the edges of the ultrawide frame.

To validate shader binaries and check synchronization, install the Vulkan SDK validation layer and run these commands from the same shell.

```powershell
Get-ChildItem build/gpu/bin/shaders/*.spv | ForEach-Object {
    spirv-val --target-env vulkan1.3 $_.FullName
    if ($LASTEXITCODE) { throw "Validation failed for $_" }
}
$env:VK_INSTANCE_LAYERS = "VK_LAYER_KHRONOS_validation"
$env:VK_LAYER_VALIDATE_SYNC = "1"
ctest --test-dir build/gpu --verbose --timeout 120 -R "^vk_present$"
```

Check the layer output separately. Startup details, selected device, fallback reasons and timing go to `TitanCommand.log` beside the executable or in `%LOCALAPPDATA%\TitanCommand` when the game directory is read-only. Fatal startup errors also attempt to write `TitanCommand-error.log` beside the executable.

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
```

The examples use the same fixed battlefield camera as interactive play. Set `--focus` to position the camera in world coordinates. For reproducible comparisons, keep the roster, simulation tick, rotation and resolution the same between builds.

| Argument | Behavior |
|---|---|
| `--menu` / `--options` | Select the title screen or settings for a capture. No arguments opens the main menu. Match arguments go directly to staging. |
| `--arena pier` | Select a [sector code](../README.md#battlefields). |
| `--players N` | Select 2–8 players with a separate alliance for each. |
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
| `--lite` | Request reduced Direct3D world and shadow dimensions. Automatic selection starts with DX11. |
| `--adapter N` | Select a zero-based hardware DXGI index. OpenGL and WARP reject this switch. |
| `--safe --simulate-gpu-failure --smoke 8` | Inject a failure before initializing the first candidate and exercise WARP fallback. |
| `--benchmark N` | Warm up for five frames, then time 5–3,600 frames. On macOS keep the window visible for Metal presentation timestamps. On Windows the benchmark uses a hidden window. |
| `--rt on` / `--rt off` | Request inline ray queries on supported Vulkan and DX12 hardware or force raster lighting. Overrides the saved preference. |

## Limitations

Windows uses Win32, GDI, WIC and WASAPI. macOS uses Cocoa, Metal or OpenGL, Core Text and AudioToolbox. The simulation and model builders are independent of these APIs. Ray queries only see submitted casters. With raster lighting, Metal, Vulkan and OpenGL use one horizontal reflection plane while Direct3D approximates the sky in water. Weather evolves with the simulation tick. Wind, cloud cover and precipitation affect the scene. Most combat particles use the overlay and can appear in front of cover. Flying debris uses the depth-tested world pass. Movement and direct-fire checks use the 3D terrain and obstacles.
