# Titan Command

**0.15.0 · Windows x64 · macOS · C++20 · Metal · Vulkan · Direct3D 11 / 12 · OpenGL**

Design a walker, send a patrol through a ruined district and hold the resource route back to your refinery. Titan Command is an isometric RTS with local skirmishes for up to eight commanders, a guided training battle, a 17-operation campaign and network matches for two to eight human players with optional AI commanders. The last alliance in play wins. By default, each commander must keep at least one base building they built. The three factions share core units and have their own equipment, buildings and tactics. Income and production capacity determine army size.

**[Illustrated catalog of units and buildings](docs/catalog.html)** · Open the downloaded HTML in a browser. Compare images, specifications and English and Russian descriptions offline. Filter by faction or inspect individual Workshop parts. [Regeneration and checks](docs/engineering.md#illustrated-catalog)

[Buildings, units and vehicle parts](docs/field-guide.md) · [Simulation](docs/simulation.md) · [Renderer and tests](docs/engineering.md) · [Verification](docs/verification.md) · [Project origins](docs/lineage.md) · [City combat](docs/city.md) · [Field orders and AI playtests](docs/tactics.md) · [Audit R4](docs/audit-r4.md) · [Audit R5](docs/audit-r5.md) · [Audit R6](docs/audit-r6.md) · [Audit R7](docs/audit-r7.md)

**First battle.** Choose **Training** or press **T**. The eleven objectives take you from a first delivery on Knife Pass to a counterattack with your own Workshop build. Click a task to locate it. [Play the lesson](docs/operations.md#training) · [Settings, controls and accessibility](docs/settings.md)

**Campaign.** Press **C** to resume the convoy campaign. Use the arrows on a briefing to choose any of the seventeen operations. Each faction leads five operations before the two-part finale. [Objectives and the battle report](docs/operations.md)

[Campaign briefing on Archipelago](preview/Campaign.png) · [Draft map test controls](docs/map-editor.md#check-and-play-a-draft) · [Changes and playtest checklist](docs/playtest.md)

**Continue.** Return to a paused game or load the latest local checkpoint from the title. **Saves & replays** lists manual saves, automatic saves and recordings with a tactical preview. Use **New save** from the pause menu to name a checkpoint. Three automatic slots rotate every five minutes of game time for each operation, training and skirmish. [Archive controls](docs/archive.md)

**Skirmish.** Press **F2** and click a faction in the player list. [Standard, Foundry Union and Caravan](docs/factions.md) each have a facility, a chassis, a roof module and a ready-to-build vehicle. Choose daylight or night. Set **Dynamic weather** for local conditions or click the forecast to cycle through **Clear skies**, **Rain** and **Snow**. The host chooses the weather in multiplayer. Watch for lightning in heavy rain, sand swirls in dry gusts and wind turbines on coastal and agricultural maps. [Regional weather](docs/weather.md) · [Second page of maps](preview/Biomes.png)

**Wildlife and crossings.** Watch for [seven wild species](docs/field-guide.md#wildlife) in the field. Deer flee, orcas dive away from boats and bears can kill isolated infantry. Hover to identify an animal. Use **T** and left-click to attack it. Each new skirmish rolls its own positions. In network play the host shares them with every commander.

Send an Engineer to either end of a [broken road bridge](docs/city.md). Guard the approach for eight seconds to open a 22 m crossing. The cut blocks land traffic again if the deck is destroyed. Wind bends tree crowns, scatters cherry petals in Blossom Pass and stirs dust, leaves and paper. In Pripyat, the cabins swing as the observation wheel turns.

**[Network play](docs/operations.md#network-play).** Choose a map, positions, teams and colors on **F2**. Press **N** to reserve human seats, add computers or close slots. Two to eight people can play together with match protocol 30. When the host leaves a running match, the remaining group can [elect a successor](docs/operations.md#automatic-host-migration) and give the former host's army to the computer.

**Internet.** Choose **Host public** to appear in the room list or **Host private** to invite friends by room code. Guests use **Refresh** or enter the ten-character code and click **Join game**. Hosts can use their own maps. Everyone connects out to one [room server](relay/README.md) without a VPN or incoming player ports. This build defaults to a local test server on the same PC. To play from separate networks, configure the same publicly reachable WSS service on each installation. There is no hosted service included.

**LAN / IP.** On a trusted local network choose a stock map and **Host on LAN**. Guests click **Find LAN games**, select the match and choose **Join game**. **Host by IP** skips discovery. Both modes also allow an early start with or without extra computers.

**Pause and chat.** In a network battle, **Space**, **Esc** or the pause button stops play for everyone at the next shared turn. Only the player who paused can resume. Anyone can use **Leave match** or chat while waiting. Press **Enter** to type and again to send to everyone. **Esc** cancels the draft. [Multiplayer controls](docs/operations.md#shared-pause-and-chat)

In network games, click once to place a wall segment and click farther along the same row or column to extend it. Inside construction range you can continue immediately. Beyond that radius, wait for the anchor segment to finish. Your selection follows evacuated infantry and deployed vehicles. Production counts and credits include orders awaiting confirmation. A locally rejected command must be issued again, even if the unit finishes reloading or more credits arrive.

![Six human seats and two computers on Polar Station](preview/Network.png)

![A local relay listing a public room on a custom map](preview/Internet.png)

![First field exercise on Knife Pass](preview/Training.png)

**Field orders.** Queue legs with **Shift**, patrol with **P**, cycle stances with **K** and set a formation with **L**. Park a Repair truck near damaged vehicles for automatic repairs. Capture a neutral Factory or Helipad by securing its perimeter. Street lights, utility poles, fences and wrecked cars take damage. [Tactics](docs/tactics.md) · [City combat](docs/city.md)

![The Caravan at Polar Station during the second mission](preview/BlackIce.png)

**Save and review.** Press **F7** to save, **F8** to load, **F9** to start or stop recording and **F11** to watch the latest replay. Quitting the game normally finishes an active recording. Switching away pauses playback. Press **Space** to resume. [Local saves and replays](docs/archive.md)

**Map editor.** Use **F8** in the editor to check land routes, then **F5** to play the draft. Return through **Back to editor** or **F2**. Open **Skirmish → Map editor** or press **F2**, then **E**. Move starting positions, drills or ore seams, open crossings and turn houses into rubble. Press **Tab** to see the actual battlefield. Choose any starting pad, including vacant ones, and paint buildings or units directly on the terrain. Use the terrain palette to raise or lower the ground, cut waterways, lay roads and add rocks or houses. Right-click to erase an addition. **Ctrl+Z** and **Ctrl+Y** undo and redo a whole stroke. **Save as new** selects the copy for deployment. If a save fails, the editor stays open with your changes. **F2** reads the nineteen bundled maps and any additional valid `.tcmap` files in [assets/maps](assets/maps) and your profile. The selected map shows the actual terrain, starting positions, drills and ore for the selected player count. Use **`<<` / `>>`** below the map or **Ctrl+Left / Right** to change pages. [Editing, sharing and the TCMAP format](docs/map-editor.md)

![Map editor on Pier 07](preview/Editor.png)

![Field editor with building palette](preview/FieldEditor.png)

The field editor checks each building against the edited slope. Walkers plant their feet on the new surface and vehicle gun mounts follow the same terrain as their models. Painted roads reserve space around neutral factories and helipads. On Windows and macOS the field camera uses the physical **WASD** and **Q/E** positions. Quitting during **Test map** finishes an active recording of the suspended match.

Try [Mill Pond](docs/examples/mill-pond.tcmap), an editable Autumn Frontier example with a pond, a side road, two houses and a rocky outcrop. [Install a custom map](docs/map-editor.md#share-a-map)

![Terrain brush on Mill Pond](preview/TerrainEditor.png)

**Faction vehicles.** Complete a Factory, then build your faction's facility from the Base tab. The last Vehicles card orders the ready-made rig. In **Workshop → Combat**, choose a preset below the turntable to try its chassis and roof separately. From the main menu, the Combat, Naval and Air tabs each offer three faction presets. Selecting one restores its equipment. Changing a part clears the preset highlight until the design matches again. A match offers the current faction's parts.

| Faction | Facility | Vehicle | Field order |
|---|---|---|---|
| Standard | Signal station | [Kestrel](preview/Kestrel.png) | Use an attack order to mark a target for allied artillery. Four steady turquoise corners show the active mark. |
| Foundry Union | Walker forge | [Rampart](preview/Rampart.png) | Press **R** to plant four outriggers for longer reach and extra armor. |
| Caravan | Reclamation yard | [Wayfarer](preview/Wayfarer.png) | Press **R** to repair vehicles and recover credits from nearby losses. |

![Faction facilities and signature vehicles](preview/Factions.png)

**Crucible and Tempest.** The Foundry Union can order a Crucible at a Factory with a Walker forge and Radar. Its mortar leaves burning metal on the ground for three seconds. Caravan can order a Tempest with a Factory and a Reclamation yard. Its electric arc locks one vehicle or infantry bot for two seconds. Human soldiers can safely close the gap. See [faction tactics](docs/factions.md#foundry-union).

**Resonator.** Standard can order this tracked ultrasound tank under **Vehicles** with a Factory and an active Signal station. Aim down an enemy column to hit up to three surface targets. Watch the moving rings and the flash on impact. A sideways move can dodge the pulse. See the [faction guide](docs/factions.md#standard).

**Laser hits.** Combat lasers throw sparks and a brief amber flash on impact. Above a visible target, the orange number shows the HP your side's lasers took off, rounded to the nearest point. Beams from allies that hit the same target on the same tick share one number. Overkill is excluded, even when shells and lasers hit wildlife together. The Kestrel's artillery mark deals no damage.

**Caravan fire support.** Deploy a Surveyor with **R** to improve your Striders' howitzers. They reach 140 m before the Radar bonus and fire every 4 seconds for up to 324 damage. Packing up or losing the last deployed Surveyor restores the ordinary weapon. The [faction guide](docs/factions.md#caravan) explains the counters.

**Faction arsenals.** Standard invests in guided weapons and optics. Foundry Union fields heavier hulls, reinforced emplacements and rotary guns. Caravan can screen a wider front with inexpensive guns, lighter defenses and mobile radar. [Compare the three arsenals](preview/Arsenals.png) or read the [faction guide](docs/factions.md).

| Equipment | Standard | Foundry Union | Caravan |
| --- | --- | --- | --- |
| Barracks specialists | Rocketeer, Laser bot | Rocketeer, Gunner bot | Grenadier, Flame bot |
| Air and surface defense | Missile battery, Laser tower | Rotary battery | Flak battery |
| Fortifications | Wall, Bunker | Wall, Steel bunker | Wire wall, Sandbag bunker |
| Deployable vehicle | Bastion | Atlas launcher | Surveyor |
| Escort | Corvette | Gatling boat | Flak boat |
| Light gunship | Warden | Warden | Rotorcraft |

**Industrial districts.** Railway stations face the freight line on Pier 07, Red Canyon, Polar Station and Wind Cape. Follow the service lanes past concrete workshops, transformer lines, wrecked cars and rooftop signs. In the Workshop, look for chipped paint, primer, tool marks and welds. On the battlefield, road dust and wet mud settle on the running gear. Ships carry salt streaks.

![Fighting near the freight station on Pier 07](preview/Station.png)

**City fighting.** Send infantry into a high-rise or a row of apartments to defend a street. A roof flag shows who holds the building. A Factory can send a Bunker truck to an exposed road. Choose your faction’s permanent bunker on the Defense tab for the base perimeter. All bunkers occupy one cell and seat five infantry. [Garrison orders](docs/city.md#hold-a-building)

**Selection and rally points.** Drag a box around a mining convoy to select its Harvesters together. Medics and Engineers join mixed combat groups while the Harvesters keep mining. Select a production building and right-click the ground or minimap to [set its rally point](#rally-points).

**Battlefield lighting.** Sunlight, skylight and up to sixteen local lights now combine in linear color. Explosions, burning wrecks and welding crews light up nearby walls. Smoke passes behind buildings, and cracks in concrete, ore crystals and wet surfaces catch the light. [How a frame is drawn](docs/engineering.md#lighting-and-water)

**Traffic and combat.** On Hard and Very Hard, computer commanders can build a second Factory when orders pile up and they have enough income and power. Harvesters sharing a Refinery can clear a blocked unloading lane. Ground units can back out of narrow passages, and computer commanders leave room for units to exit their factories. Direct-fire units check each muzzle for cover. A mech can fire with one arm while the other is blocked. If every weapon is blocked during a focused attack, the unit looks for another firing position. [Movement and combat rules](docs/simulation.md#routes-and-combat)

Every commander opens with a Headquarters, two Line tanks and three Riflemen. Local maps can add forces and buildings to any starting pad. Protect experienced units to earn up to three stars. Field mixed squads of soldiers and combat robots, lay mines, build walls or send a mobile HQ to another district. [Weather](docs/weather.md) changes the light, visibility of tracks and traction on soft ground.

![TITAN COMMAND title over the live battle](preview/Title.png)

Menu buttons and production cards light up on hover and sink into the panel while you hold the left mouse button. Release on the same button to confirm. Drag away and release to cancel without placing an order. A dark card with a padlock needs a technology or building. A red price means you need more credits.

## Play

**macOS.** Follow the [macOS build steps](#macos), then run `./run.sh`. Automatic mode starts with Metal and retries with OpenGL 4.1 if initialization fails. Use `./run.sh --windowed` for a resizable window.

**Windows portable release.** Extract the complete ZIP folder to a writable location. Launch `TitanCommand.exe` inside it. Campaigns and computer opponents work offline. Keep the entire `assets` folder beside the EXE. It includes the Vulkan shaders and the decoder for music, voices and combat recordings.

**Offline demo.** Extract the Demo ZIP. On macOS, open **Titan Command Demo.app**. On Windows, run `TitanCommand.exe` with the `assets` folder beside it. Press **T** for Training or **F2** for Skirmish. The demo includes all 19 built-in maps, all three factions, up to seven computer opponents, the Workshop, saves and replays. The [main menu](preview/DemoTitle.png) and [match setup](preview/DemoSkirmish.png) show disabled controls for Campaign, Network and Map editor. Custom maps and campaign saves cannot be opened in this edition. [Build and package the demo](#offline-demo-build).

The cover of the field manual shows a Brawler at the rolling mill. A live skirmish runs beside it. Two columns approach from opposite corners and bring in reserves as they lose ground. Returning to the menu leaves your own battle paused. The highlighted row follows the mouse or the arrow keys. Press **Enter** or **Space** to open it.

The [deployment screen](preview/Setup.png) pairs a tactical map with a live 3D view of the selected terrain. Click anywhere on the terrain outside the start circles to inspect that area. The white frame shows the area in view. Click the 3D view to return to the opening shot. The number beside each map is its keyboard shortcut on the current page. The counter above the map gives its position in the full list. The scale bar measures 100 metres horizontally. Each player’s chosen color has a check mark. Move the pointer over the swatches in a row to see all eight colors at full size.

**Display on Windows and macOS.** Each normal launch opens in borderless fullscreen, even after a windowed session. While focused, the game stays above other application windows and keeps the hidden system pointer at the center of the display. Mouse movement controls the in-game pointer, including at the edges of the map. **Alt+Tab** on Windows, **Command+Tab** on macOS and minimizing release the mouse. Returning to the game restores capture. For a window, choose **Settings → Display mode** for this session or start with `--windowed`.

**Windows source checkout.** Install the [Windows build prerequisites](#windows), open [TitanCommand.sln](TitanCommand.sln) and press **F5**. If you prefer the batch scripts, run `build.bat Release` after each source or shader update. `run.bat` launches `build\Release\bin\TitanCommand.exe` and only builds it when the EXE is missing.

**Graphics test.** Open **Settings** from the main menu and choose **Graphics test** or press **P**. The game runs the same battle at three levels of detail and [recommends settings](docs/settings.md#graphics-test) based on frame rate and frame times. Each pass generates its own tracks and dust. Review the results before applying them. If a graphics device is lost during play, the game [tries to restore the scene](docs/GPU_COMPATIBILITY.md) in the same window and keeps your match in memory.

**Adaptive rendering.** Windows now uses [GPU timing](docs/GPU_COMPATIBILITY.md#adaptive-resolution) in ray-traced Vulkan and DX12 matches to adjust the scene and shadows toward 60 FPS. Menus and the HUD stay at display resolution. Set **Min. RT scale** between 40% and 100% to keep distant units legible. The default 60% keeps a 3440 × 1440 battlefield at or above 2064 × 864. The camera, field of view and simulation speed stay fixed. On Mac, use **Adaptive** in the Metal ray tracing setting. **Balanced** is a separate detail preset that keeps shadows and reflections while reducing particles.

**Settings.** Mouse speed controls relative motion in fullscreen. Windows tablets and remote sessions that send absolute coordinates keep their pixel scale. The default is **150%** of raw motion, adjustable from 50% to 300% in 10% steps. Changes apply immediately. Windowed play uses the system pointer. Camera speed controls keyboard and edge panning separately. Toggle the FPS display with **F3**.

**Sound.** Master, battle, unit voices, interface, ambience and music levels are independent. The menu opens with *Steel Run* and alternates with the original command theme. During a mission, *Long Winter* gives way to *Switchyard* in a skirmish and *Voltage* under sustained fire. The music eases back as the fighting dies down. Camera-relative machinery blends field recordings with synthesized suspension and drive sounds. Passing shells sweep across the stereo field and nearby facades return delayed gunfire and impacts. Heavy blasts have a short bass pulse. [Audio and recording credits](docs/engineering.md#audio) **M** mutes the game.

**Unit voices.** The command post and field crews share [186 German radio clips](docs/radio.md). The command post identifies completed buildings and reports power cuts, restoration, base attacks, full storage, lost drills, Garage changes and the match result. A single unit answers each group order. Listen for a Carrier securing a damaged tank, an Engineer restoring a crossing or a Medic calming a wounded soldier. Repeatedly selecting the same unit can test its patience. Use **Settings → Unit voices (DE)** to set speech volume independently (85% by default, 0% for silence). Crews call for cover during a retreat, warn when surrounded and confirm kills. At a quarter of hull strength, listen for a commander and driver checking on each other. The voices play offline in German with any interface language. [Replace an individual line](docs/radio.md#recordings) or [combat sound](docs/sound-effects.md) with a WAV or Ogg file and restart the game.

**Language.** English is the default. Press **F6** or click the language code above the battlefield to choose Deutsch, English, Español, Français, Italiano, Русский or Українська. The game remembers this choice, other settings and designs in `%LOCALAPPDATA%\TitanCommand\blueprints.txt` on Windows or `~/Library/Application Support/TitanCommand/blueprints.txt` on macOS. Documentation is in English.

Choose **Skirmish** on the main menu or press **F2**. Choose a map and a preset for a duel, 2v2, 1v3, four-way free-for-all or 4v4. Choose a player count up to the map limit and set teams and colors individually. Click each computer player's **Difficulty** and **Tactics** cells to change their behavior. Select **Deploy** or press **Enter**. Your army waits for your first order or **Space**. Alliance members share sight, while each commander manages their own production and supplies.

**Victory.** Eliminate every opposing commander by destroying or capturing their last building. Each structure counts for its current owner, including defenses, walls, unfinished sites and powered-down buildings. Units, garrisoned houses, drills and service points cannot keep a commander in play. Training and campaign missions have their own objectives.

**Battle report.** After victory or defeat, compare the commanders on eight charts. Choose a tab or press **Left** and **Right**. Hover over the chart to read all players at the same time. Hover over a player to highlight their line, or click to hide and restore it. **Summary** shows the final totals. The number is the original player slot, the letter is the alliance and the diamond marks your row.

**Losing your last HQ.** Players and computer commanders need a completed HQ under their control to build. Losing it blocks new construction and pauses unfinished sites. Surviving factories can still produce units. Deploy an **HQ crawler** or capture a completed HQ with an Engineer to resume construction. On every difficulty the computer looks for an existing crawler first. If it needs one, it saves 1,050 credits, orders it at a surviving Factory and drives it to a clear site. Destroying the crawler before it deploys interrupts the recovery.

If every side loses its last objective on the same tick, the alliance with the most surviving units wins. Troops in shelters and passengers in transports count individually. An exact tie goes to the alliance with the lowest active player number.

**Starting positions.** Click a player's numbered circle on the map and then a second circle. A plus marks a free pad. Selecting another player's number exchanges the two positions. Click the same circle again or press **Esc** to cancel. Colors, alliances, doctrines and AI settings stay with the commander. Changing a color never moves a start. These placements also apply to network games.

In a solo match the [double arrow](preview/FastForward.png) to the left of Pause cycles through **1×, 2× and 4×**. It speeds up the battle while the camera, menus and music keep their usual pace. Each match starts at 1×. Network games run at normal speed and omit the button.

From a solo pause, **Main menu** keeps the current match in memory. **Resume** returns to the same battle. Deploying a new match or closing the game ends the previous one.

| [Match setup](preview/Setup.png) | [Settings](preview/Settings.png) |
|---|---|
| ![Deployment map, live terrain preview and eight-player setup](preview/Setup.png) | ![Display, controls and six audio levels](preview/Settings.png) |

## GPU compatibility

On macOS, **Settings → Graphics on restart** offers Automatic, Metal and OpenGL. The MSAA and ray tracing settings are independent and take effect on restart. A command-line renderer flag forces that API for the session.

Metal uses hardware ray queries on Apple GPU family 9 or later with ray tracing support (M3 and newer). Rays add contact shadows, indirect sky occlusion and reflections of scene geometry in water, wet ground and polished surfaces. Short upward rays pick up the undersides of vehicles. At night, nearby flashes light both the battlefield and the objects seen in reflections. Other Macs and OpenGL use shadow maps and planar reflections.

| Ray tracing | Launch for one session | Lighting resolution |
| --- | --- | --- |
| Adaptive (default) | `./run.sh --metal --rt on` | Targets 60 FPS. World and ray resolution adapt to GPU time. The HUD stays at display resolution. |
| Full resolution | `./run.sh --metal --rt full` | One lighting sample per display pixel. Best for screenshots, especially on Retina displays. |
| Off | `./run.sh --metal --rt off` | Raster lighting with the selected MSAA setting. |

Adaptive ray tracing is independent of the Balanced graphics preset, which keeps scene reflections and shadows on while reducing particle detail. Adaptive uses up to 900,000 lighting pixels. With MSAA enabled it uses 2× coverage in play where available. Full resolution and raster rendering retain up to 4×. Under load it scales the 3D scene, lighting and shadow map to fit the frame budget. It filters the scene back to display size before drawing the UI. The camera and field of view stay fixed. Ray-traced reflections fade at the edge of explored terrain. Single-frame `--capture` renders at the requested size with up to 810,000 lighting pixels in Adaptive. Use Full resolution for native-resolution rays.

Windows and macOS share [instanced model drawing](docs/engineering.md#model-instances-and-materials) and [GPU particles](docs/effects.md#storage-and-lifetime). Off-screen objects can still cast shadows and appear in reflections. In the Workshop, a filtered normal map adds fine wear to painted armor and exposed metal. In battle, rain darkens grime, glass catches the sky and rubber seals stay matte. Reduced Direct3D modes skip fine surface wear.

To measure presentation on a Mac, run `./run.sh --metal --rt on --windowed --demo --arena pier --ticks 460 --width 960 --height 540 --benchmark 600`. Window dimensions are in points. Check the first-frame log for the actual pixel dimensions. Keep the window visible for the test. The Display line reports intervals between frames shown by Metal after warm-up, including the 95th and 99th percentiles. The Benchmark line measures frame submission. A background window may not present every frame.

Use `--lite` to disable both MSAA and ray tracing. OpenGL is deprecated by Apple and requires a working 4.1 core context.

### Windows graphics

Use **Windows 10 or 11 x64** with a working graphics driver. The hardware compatibility path requires Direct3D 11 feature level 11_0 and Shader Model 5.0. No SDK or shader compiler is needed to play.

**One download for all GPUs.** Extract `TitanCommand-0.15.0-Universal-Win64.zip` and double-click `TitanCommand.exe`. With default settings on a performance GPU, the game tries Vulkan 1.3 with ray tracing. On integrated or low-memory adapters, Automatic starts with hardware DX11 to protect older systems. If Vulkan fails to start, Automatic tries DX11 and finally the Windows software driver (WARP).

Choose **Settings → Graphics on restart** to switch directly between Automatic, DX11, DX11 Lite, Vulkan, DX12, OpenGL and WARP. You can select Vulkan even when DX11 Lite is running. **Ray tracing** is on by default. Change it in the same panel and relaunch the game to apply either graphics setting. Vulkan and DX12 fall back to raster lighting on the same API when ray queries are unavailable. Ray tracing adds contact shadows, local occlusion and reflections on water, wet terrain and polished metal.

* **F3** shows the active mode, device, internal scene size and FPS. Copy `TitanCommand.log` before restarting. It is beside the EXE or in `%LOCALAPPDATA%\TitanCommand`.
* Use `--vulkan`, `--dx12`, `--opengl` (4.3 core) or `--dx11` to test one API. Add `--rt off` or `--rt on` to control hardware rays. Use `--adapter N` to choose a DXGI hardware index except on OpenGL.
* From Command Prompt, run `TitanCommand.exe --safe` to start with DX11 and allow WARP fallback. Add `--lite` to reduce the scene pixel budget while keeping the HUD at native resolution. Use `TitanCommand.exe --warp` to force WARP for diagnostics. Expect slow frames on the CPU.

### Compare the renderers

These PNGs show the same Jungle Ruins 4v4 skirmish at tick 5750. Each image is 3440 × 1440. The last three modes reconstruct a lower-resolution scene under a native HUD.

| [Vulkan RT](preview/VulkanRT.png) | [Vulkan raster](preview/Vulkan.png) |
|---|---|
| ![Jungle Ruins with Vulkan ray queries](preview/VulkanRT.png) | ![The same scene with shadow maps and planar reflections](preview/Vulkan.png) |

| Renderer | Pipeline | Internal scene |
|---|---|---|
| [DX12 RT](preview/DX12RT.png) · [DX12 raster](preview/DX12.png) · [DX11](preview/DX11.png) · [OpenGL](preview/OpenGL.png) | Full | 3440 × 1440 |
| [DX11 Automatic](preview/DX11Integrated.png) with less than 4 GiB of video memory | Reduced | 2226 × 932 |
| [DX11 Lite](preview/DX11Lite.png) | Reduced | 1669 × 699 |
| [WARP](preview/WARP.png) | Reduced | 1335 × 559 |

The renderer comparisons above were captured on software drivers with substitute fonts. They illustrate image quality only.

See the [GPU compatibility guide](docs/GPU_COMPATIBILITY.md) for measurements, startup paths, ray tracing requirements and hardware limitations. Physical Vega 3 testing is still pending.

## Field operations

| [Recovery flight and repair queue](preview/Recovery.png) | [Submarine contacts and landing craft](preview/Fleet.png) |
|---|---|
| ![A Carrier approaches an occupied Repair pad with a tank](preview/Recovery.png) | ![A surfaced submarine and a submerged contact near the shipyard](preview/Fleet.png) |

* Complete a **Repair pad** for one free Carrier. The aircraft stays off the map until a ground vehicle falls to 30% health or less. It carries the vehicle to an available pad and circles above a busy one. Protect the incoming flight. A destroyed Carrier loses its cargo. After automatic rescue a Harvester resumes its previous mining order and delivers any cargo first. A stopped truck stays idle.
* Select damaged vehicles and **right-click a Repair pad**. They enter one at a time, then park nearby. Changing orders releases the bay and checks for traffic at the exit. If the pad is sold or destroyed, the vehicle lands where the deck stood. Each pad restores 85 HP/s. Extra Carriers require a Helipad and a Repair pad. Every 30 seconds the recovery service can replace a loss up to the number of completed pads.
* Select infantry and right-click an **APC** (6 seats), **Dropship** (8) or **Landing craft** (12). Select the transport and press **U** or click **Unload** on suitable terrain. Bring the boat close to shore.
* **Submarines** detect one another within 120 m. A shot exposes the attacker for 2.5 seconds after its latest launch. Ordinary sight alone cannot track a silent boat.
* Press **R** to deploy or pack up in 2.5 seconds. A move order retracts the supports. Standard’s **Bastion** trades a 64 m mobile gun for 34–145 m siege fire. Foundry Union’s **Atlas launcher** raises a single missile, fires at 45–185 m and reloads in eight seconds. Both require Radar and a **3 × 3 Technology center**. Caravan’s **Surveyor** requires Radar and reveals a 265 m radius while deployed.

[Base expansion, Silo gauge and siege mode](preview/Frontier.png) · [Boarding and unloading](preview/Infantry.png) · [Red Canyon battle damage](preview/Aftermath.png) · [Full rules and statistics](docs/field-guide.md#recovery-flights-and-repair-queues)

## Computer commanders

**Easy** gives a new commander time to learn. The opponent leaves drills alone and sends at most two attackers every two minutes. Its first raid starts after four to seven minutes, depending on tactics. **Normal** is the default. Normal, Hard and Very Hard use the previous Easy, Normal and Hard schedules. The four settings give orders every eight, four, two and one seconds respectively. All players start with the same forces, credits and combat rules.

| Tactics | Opening |
|---|---|
| Balanced | Contest drills and prepare a coordinated attack. |
| Fortress | Fortify the base, patrol the approaches and keep part of the army at home. |
| Economy | Expand mining, add storage and prioritize technology. |
| Rush | Buy fast reinforcements and send the opening force out early. |

On **Hard** and **Very Hard**, commanders compare visible threats with available escorts and artillery. A main attack can send a second group around visible guns. Standard keeps its mixed column, Union adds armored Line tanks and Caravan favors fast Flankers with a wider raiding party. The stock Flanker and the same Workshop design both cost 115 credits. See the [mirrored faction trials](docs/verification.md#flanker-price). Damaged vehicles try nearby powered Repair pads in order of distance. If the nearest approach is blocked, they try the next pad. Veterans withdraw earlier and critical casualties remain eligible for rescue flights.

**Roads and assaults.** Columns preserve row order and keep right on a restored bridge. A fast vehicle can brake behind a slower leader. Hard and Very Hard commanders compare the risk along a route and at the landing zone. Infantry can occupy bunkers and houses, artillery can suppress active batteries and damaged machines can fall back behind a healthy escort. [Movement and AI rules](docs/simulation.md)

**Profile recovery.** The game keeps a checked copy of your settings, campaign progress and Workshop plans beside the primary profile. See [recovery and upgrades](docs/archive.md#profile-recovery) before moving to another computer.

See the [twelve automated duels](docs/tactics.md#twelve-automated-duels) for examples and the [912 mirrored duels and 57 full lobbies](docs/balance-27.md) for a comparison of tactics, factions and starting positions across all 19 maps.

## First minute

1. Start with **1,400 credits**. A Power plant (220), Refinery (400), Factory (480) and Barracks (180) leave 120. Keep the south side of the Refinery clear. Its included Harvester leaves through the striped bay and starts mining automatically.
2. Select the two Line tanks. Press **Ctrl + 1**. Send them to a drill with **Shift + right-click**. Hold its ring for five uncontested seconds to earn five credits per second, build nearby and reveal the sector to your alliance.
3. Train a Medic to support the three Riflemen. Build a Radar for longer sight and advanced weapons. Place defenses along the approach. A one-cell alley is wide enough for a vehicle.
4. To attack a building, right-click it with armed units. An Engineer can capture a building after five uninterrupted seconds. Protect the Engineer until the transfer completes.

![Starting force and build menu on Pier 07](preview/Opening.png)

## Veterans and field construction

A unit earns its first star at **2,000** total damage to enemy units and structures, its second at **6,000** and its third at **12,000**. Each star adds 10% of its base health and weapon damage. Hover over the unit for progress. A three-star **Veteran** has a 30% bonus. Medics treat nearby wounded soldiers. To follow a wounded soldier, select a Medic and right-click the patient. An Engineer or Repair truck can follow and repair a damaged bot the same way.

* **J** turns the selected HQ crawler into a completed Headquarters on a free 3 × 3 site. The Factory charges for the whole conversion up front.
* Select a Bunker truck alone and click it again on a clear land cell to deploy. A [bunker cursor](preview/BunkerDeploy.png) marks the action. Either mouse button or **J** works. Deployment is permanent. Hold **Ctrl** while double-clicking to select other Bunker trucks instead. Right-click a house or friendly bunker in the main view to send infantry inside. Use the minimap to move the whole group past a shelter. Vehicles can drive past an empty house without attacking it. To demolish it, use **T** then **left-click**, or **Shift + right-click**. Select the shelter and press **U** to evacuate, or right-click a destination to send the squad there.
* **N** drops a pressure mine beneath each ready Minelayer. The charge arms after two seconds. A new charge takes six seconds.
* Select **Defense → Wall** and place one cell. Move the pointer along either grid axis to preview up to seven more cells and their combined price. Click to build, or right-click to finish. A destroyed segment opens a gap immediately.

| [Line tank with three stars](preview/Veteran.png) | [Wall placement](preview/Wall.png) |
|---|---|
| ![Veteran tank, soldiers and robot infantry](preview/Veteran.png) | ![Translucent wall preview and total cost](preview/Wall.png) |

### Weather on Wind Cape

[Autumn Frontier](preview/Autumn.png) can also [start under snow](preview/AutumnSnow.png). A forecast belongs to the match. Try `--arena flooded --weather rain` or `--arena autumn --weather snow --night`. Omit `--weather` to let the climate change during play.

The same view shows snow settling, a thaw and dry pavement later in the match. Snow records wheels, treads, boots and walker feet. Meltwater turns soil into mud while paved roads stay passable. [Map climates and test commands](docs/weather.md)

| Snow | Thaw | Dry ground |
|---|---|---|
| ![Snow on Wind Cape](preview/WindSnow.png) | ![Wet asphalt and mud](preview/WindThaw.png) | ![After the ground dries](preview/WindDry.png) |

## Command by portrait

Building names and construction percentages appear directly above the site. A black outline keeps the letters readable on snow, water and dark terrain. Unit status, repairs, capture progress and mineral counts use the same style. The bars below the labels still show health or progress.

The sidebar uses pictures rendered from the game models. Hover over a square for its name, build time, statistics and any missing requirement. A gray padlock means a building or technology is missing. A red price means you need more credits. Click **Repair** above the tabs. The cursor becomes a wrench until the next click. Click a damaged building to toggle paid repairs (a wrench appears above the building) or a damaged vehicle to send it for service. If no suitable repair site is reachable, an idle Engineer or repair truck can come to the vehicle. Right-click or **Esc** cancels targeting. **Sell** and **Power** manage existing buildings.

### Production tabs

The sidebar has one row of seven icons. From left to right, they open **Base**, **Defense**, **Designs**, **Infantry**, **Vehicles**, **Naval** and **Air**. Hover over an icon to see its name and production buildings. Selecting a production building opens its tab. Switching tabs leaves all queues running.

A unit icon lights up when at least one standard unit has all its prerequisites. A Factory unlocks Vehicles, including all paid Harvester orders. Gray icons still open for inspection. Low funds turn prices red without disabling the tab.

| Tab | Production building | Available units |
|---|---|---|
| **Infantry** | Barracks | Rifleman, Engineer, Medic and two faction specialists |
| **Vehicles** | Factory | Tanks, walkers, land transports, support vehicles and Harvesters |
| **Naval** | Shipyard | Gunboat, faction escort, Submarine and Landing craft |
| **Air** | Helipad | Warden or Rotorcraft, Bomber, Dropship and Carrier |

Each faction has five infantry cards. Use the Gunner bot to screen a Union squad, the Flame bot to clear a tight street for Caravan or the Laser bot to fire from behind Standard's front line. A Grenadier throws explosive rounds at surface targets. Bring a Flak battery or a rocket-equipped vehicle to cover Caravan infantry against air attacks. All infantry take one seat in a troop transport. See the [infantry stats](docs/field-guide.md#infantry).

Infantry have more health for their price. For 120 credits you can field two Rocketeers with a combined 1,140 HP and 144 damage per second, or a Brawler with 1,500 HP and about 115 damage per second. Soldiers leave a brief bloodstain when killed. Destroyed bots leave metal debris.

![Barracks orders and the Laser bot on Pier 07](preview/Barracks.png)

### Rally points

Select your Barracks, Factory, Helipad or Shipyard and **right-click the battlefield or minimap**. A pale blue flag marks the destination. Each building has its own point. Right-click somewhere else to move the flag. **B** or right-clicking the selected building clears it.

Keep the gate clear. Completed Factory orders wait in the queue if there is no nearby exit. New units travel to the current flag of the building that finishes the order. Units already in the field keep their orders. Choose dry land for ground production and open water for ships. Aircraft can gather over either. A Refinery accepts a rally point only until its included Harvester leaves the bay. The flag disappears at launch. Purchased Harvesters use the Factory flag. Both start mining after reaching their destination. With a Harvester selected, hover over minerals on the ground or minimap to see the [collection cursor](preview/HarvestOrder.png). Automatic rescue Carriers stay in reserve.

![A Factory sends a new Line tank to the rally flag on Pier 07](preview/Rally.png)

### Mixed production queues

Production tabs show their total orders. Hover over a card to check its queue, progress and missing credits. A building preview in the tooltip includes the projected power balance.

Each active Barracks, Factory, Shipyard or Helipad works on one order at a time. Completing a second Factory automatically splits the work. Switching off, selling or losing a line moves its orders to the remaining compatible buildings and preserves progress. With all lines switched off, work waits. Selling the last line refunds the remaining orders. Losing it in combat or to capture forfeits them.

**Left-click** a unit or design to order one. **Right-click** the same card to cancel its newest matching order and recover the amount paid. [Older saves](docs/archive.md) estimate the price of pending orders. Hold **Ctrl** with either button for up to five. Each tab allows **50 outstanding orders**, including work in progress. This limit applies to the whole tab across all producers and pages. Fielded units have no cap.

Every unit portrait has the same size. Its badge counts matching orders, and the strip along its lower edge tracks the most advanced one. Hover over the tab icon to check total orders. If you edit or delete a blueprint with work pending, its old card remains available for refunds under **Designs**.

![Robots defend the base while the Barracks and Factory work in parallel on Pier 07](preview/Industry.png)

Drag around Harvesters to select them together. Drag around a mixed column to select Repair trucks, Medics, Engineers, transports and other escorts along with the combat units. In mixed groups the Harvesters keep mining. Rescue Carriers stay under automatic control.

![Three Harvesters selected together by a rectangle](preview/Harvesters.png)

Double-click a unit to select other units of its type in the current view. Harvesters across every drive and hull form one type. Aircraft and ships match by mission module. Click a selection portrait at the bottom to isolate its type. **Ctrl + 0–9** stores a group, and its portrait shows how many members survive. Press its number or click its portrait to recall it. Repeat to center. **F1** shows the command list.

![The Vehicles tab, four numbered groups and selection counts below the battle](preview/Groups.png)

## Workshop

![Design a twin-arm walker in the Workshop](preview/Workshop.png)

Press **F4** to design a unit. The Workshop pauses a solo battle. A network game replaces the Workshop button with Chat. You can produce saved designs during a network game. You can start from a selected machine. Drag left or right to turn the model with the pointer, or use the left and right arrow keys. Name the design and press **Enter** to save it for future skirmishes. Order a saved plan from **Designs**. A queued unit keeps its original parts even if you revise the plan. The Workshop supports **180 combinations per faction**.

| Family | Variants | Producer | Parts |
|---|---:|---|---|
| Combat | 160 per faction | Factory | 96 common designs plus 64 configurations using one or both specialist parts. The three catalogs together contain 288 distinct designs. |
| Harvester | 8 | Factory | All four common drives and both hulls, with a collection drum and cargo bed |
| Naval | 6 per faction | Shipyard | Light or heavy deck with a cannon, jammer or faction weapon |
| Air | 6 | Helipad | Four or six fans with a rotary gun, laser or three bombs |

| [Mistral missile corvette](preview/Naval.png) | [Kestrel heavy bomber](preview/Air.png) |
|---|---|
| ![Heavy naval deck and missile launcher](preview/Naval.png) | ![Six-fan aircraft with bomb racks](preview/Air.png) |

**Shipyard or hovercraft?** Build a Shipyard across the shoreline, with dry land behind the slip and water in front. Keep the launch channel clear. Order a Gunboat or your faction’s escort straight from the Naval tab. The heavy deck trades speed for 750 more HP, and missiles reach 78 m before the Radar bonus. A jammer ship screens its escorts but carries no gun. A Factory-built hovercraft can cross the beach and capture a drill. Ships stay afloat and support the landing from offshore.

**Aircraft costs.** A Warden or Rotorcraft costs 310 credits, a Bomber 600, a Dropship 460 and an extra Carrier 520. [Workshop airframes and weapons](docs/field-guide.md#air-plans) use the same pricing as the stock aircraft. Each Repair pad still provides a free Carrier.

**Bombing runs.** After the third bomb the aircraft seeks the nearest available Helipad. It can divert to another pad or wait for a replacement. Reloading takes three seconds. If the assigned enemy survives, the bomber heads back to the last contact and resumes tracking on sight.

### Change weapons in the field

1. Select one Brawler, Flanker, Marksman, Artillery vehicle or custom ground combat unit. Open **F4**, keep its hull and drive, replace a weapon and save a new plan.
2. Build and power a **Repair pad**. Ctrl + right-click it with the original vehicle selected, or click **Refit** on the **Designs** tab to let the vehicle find a pad.
3. Pick a compatible plan. Fitting takes six seconds at the pad. The same vehicle keeps its damage and control groups. Replacing a single rotary gun with a laser costs 45 credits. **B** cancels the order and refunds the fee. If a required technology goes offline, the refit keeps its progress and yields the bay to repairs until the requirement returns.

Refitting a faction roof costs the same as adding that module at the factory, plus 20 credits in labor per job. A Caravan truck reserves the bay for its current refit.

[Choose a replacement kit](preview/Refit.png) · [Refit rules and pricing](docs/field-guide.md#refitting-weapons)

## Technology and power

| Keep these buildings enabled | New options |
|---|---|
| Signal station | Resonator and Laser tower for Standard. The tower also engages aircraft. |
| Radar | Technology center, Marksman, Artillery, second laser, howitzer, heavy deck, air laser and faction equipment. Standard gains guided batteries and missile ships, Union gains the Crucible, rotary batteries and Gatling boats, Caravan gains the Surveyor. |
| Radar and Technology center | Reactor, Jammer, Strider, Bastion or Atlas launcher, heavy airframe, bombs and mobile jammer modules |

Each unit also needs its production facility. You can save a plan before its parts unlock. Losing a technology prerequisite locks the whole plan and pauses dependent jobs until it returns. If the producer itself is lost, the [queue transfer rules](#mixed-production-queues) apply. Finished units stay in service.

[**Low power**](preview/PowerLoss.png) shows the missing amount at the top of the battlefield. If any defenses lose power, the warning adds **Defenses offline**. All powered defenses go dark and stop firing and reloading until power returns. Bunker crews still fire. Unit production runs at 35% speed. Use the power tool to shed load or build a generator.

The **Reactor** costs 760 credits, occupies 3 × 3 cells and supplies 410 power. The **Strider** is a slow four-legged assault mech with two lasers, a howitzer and 3,100 HP. Its 24-second production time gives opponents a chance to disrupt the Factory.

[Compare saved designs with unavailable parts](preview/Plans.png) · [Inspect a mobile jammer](preview/Signal.png)

## Reconnaissance and mining

Unexplored terrain is black. Enemy contacts disappear as soon as allied sight ends. Terrain remains bright for two seconds and fades over the following three. Previously spotted ore retains its last observed quantity. A powered Radar extends sight and shows visible enemy contacts on the minimap.

A captured drill's miniature radar immediately reveals every cell closer to that drill than the other four. The signal follows ownership. Enemy jammers can block it.

A stationary Jammer masks 126 m around a site. A ground or naval jammer masks 94 m on the move. Select one to inspect its radius. Scouts can still see within 68 m and buildings within 38 m. Send a fast unit ahead of artillery to find the source.

Each standard deposit contains 40 traversable cells. Knife Pass has eight deposits, Fern Basin has twelve and each full-size map has 24. The center holds more crystals than the fringe. Rich seams mix violet, blue and teal crystals with the usual gold in the field and the Harvester bed. A 220-unit truckload earns **220 credits in gold ore or 660 in colored ore**. The cargo bed fills with the ore you collect. If storage fills, the truck keeps any unpaid balance until space opens up.

| Rich seam on Pier 07 | Ruined blocks on Wind Cape |
|---|---|
| ![A Harvester working a colored seam outside the base](preview/Mining.png) | ![Allied and enemy patrols in the city](preview/Wind.png) |

## Combat and field signs

A Silo's amber gauges show the fraction of total credit storage in use. Point to a Silo to see the percentage. [Vehicle tracks, dust, fallen infantry, crater lifetimes and storage limits](docs/effects.md) describe what remains after a fight.

To shoot down aircraft, use your faction’s air defense, naval escort, a rocket-equipped ground vehicle or a gun or laser aircraft. Standard and Union can also train Rocketeers. Bombers only strike ground and surface targets. The restriction applies to each weapon independently. A mech with a rocket pod and two guns can fire the pod at aircraft.

Watch the ground for paired tire marks, track impressions and alternating footprints. Soft ground makes them more distinct. Machines below half health develop scorched panels, smoke and intermittent sparks.

| [Capturing a drill](preview/Drill.png) | [Damage and movement](preview/Damage.png) |
|---|---|
| ![Polar Station radar mast and capture ring](preview/Drill.png) | ![A wounded formation on Pier 07](preview/Damage.png) |

## Fight for the streets

**Forward service.** Capture a Garage for vehicles and infantry bots, a Hospital for human infantry or a Dry Dock for ships. Hold the site for five seconds and stop in its service area. One allied unit receives 70 HP/s. Enemy presence interrupts the crew. [Capture and service ranges](docs/field-guide.md#forward-service-sites)

**Counter-battery detection.** Build a Radar, then order a station in Defense or deploy a Listener (Standard and Foundry Union) or Surveyor (Caravan) with **R**. A powered station or deployed vehicle marks artillery launches within 320 m for five seconds. A gun that relocates can evade the reply. [Detection and jamming](docs/field-guide.md#counter-battery-detection)

![Two occupied apartment rows and an office tower exchanging fire on Pier 07](preview/District.png)

Streets now run between compact housing, long residential wings in both directions and towers up to ten stories high. Infantry fire through windows at their usual range. Destroying their cover scatters them and costs them 15% of their remaining health. To cut a lane through an empty block with infantry, press **T** and click the building. As floors collapse, the roof stops blocking higher shots. The rubble becomes passable after the last wall falls. Select an **Engineer**, right-click a damaged viaduct approach and protect both ends for eight seconds. Damage to the worker or a nearby enemy patrol resets progress. A hidden submarine cannot interrupt the work. Both sides can use the reopened road or destroy the 720 HP crossing. An Engineer can rebuild it again.

| [Garage and Hospital at Giza Plateau](preview/Depot.png) | [Rebuilding a junction](preview/Crossing.png) |
|---|---|
| ![Look for the wrench on the Garage and the cross on the Hospital](preview/Depot.png) | ![Engineer protected by an escort at Wind Cape](preview/Crossing.png) |

[Urban warfare guide with destruction stages](docs/city.md)

## Controls

| Input | Action |
|---|---|
| Left-click or drag | Select a unit, building or group. Shift extends a selection. Drag around Harvesters alone to select the convoy. |
| Right-click | Move, attack a target, assign a Harvester, repair a vehicle, or send an Engineer to repair or take a building. |
| Right-click with a production building selected / B | Place or move its rally point / clear the flag. |
| Right-click a transport with infantry / U | Board / unload into free space. |
| Right-click a Repair pad / Ctrl + right-click | Queue damaged vehicles / refit one compatible vehicle. |
| J / N | Deploy a mobile Headquarters / lay mines at the selected vehicles. |
| R in battle | Deploy or pack up a Bastion, Atlas launcher, Surveyor, Listener, Siege legs or Recovery crane. |
| Shift + right-click | Append an attack-move or focus attack. Ctrl + Shift appends travel. |
| T then click | Immediate attack-move or forced attack. |
| P / K / L | Patrol to the pointer, change stance or change formation. |
| F7 / F8 | Save or load a local game. Shift + F8 cycles older saves. |
| F9 / F11 | Record a replay or review one. Shift + F11 cycles earlier recordings. |
| B / G or Ctrl + A / F | Stop, select the army, or center the selection. The army shortcut selects Harvesters only if no other controllable units remain. |
| Ctrl + 0–9 / 0–9 | Save or recall a group. Recall again to center it. |
| Z / X / C / V | Queue a Brawler (120 credits), Flanker (115), Marksman (140) or Artillery (170). |
| Left-click / right-click a unit or design card | Order one / cancel the newest matching order. |
| Ctrl + left-click / Ctrl + right-click a card | Add or cancel up to five orders within the 50-order tab limit. |
| Right-click during placement or tool use | Cancel the pending action. |
| WASD, arrows, screen edge or middle drag | Pan. Shift speeds up keyboard and edge movement. Middle drag holds the terrain point under the cursor. |
| Q / E | Rotate the battlefield by a quarter turn. |
| H / click a drill letter above the battlefield | Jump to your main surviving base or a drill. |
| Left drag / right-click on the minimap | Move the camera or issue an order. |
| Space / Esc | Start or pause, cancel a pending action or close a panel. |
| Enter in a network battle | Open chat or send to everyone, including during a pause. Esc discards the draft. |
| R while paused or after a result | Restart the current solo sector. |
| F1 / F2 / F4 / F6 | Open help, configure a skirmish, open the Workshop or change languages. |
| Tab / M | Toggle autopilot or mute game audio. Autopilot restores power to buildings you switched off. |
| F3 / F5 / F12 | Show renderer, adapter, scene size and FPS, hide the HUD or save a PNG. |

## Battlefields

All 19 maps include a Hospital and a Garage. Thirteen also have a Dry Dock. Try a walker on a steep pass, send tracked vehicles across a shallow inlet or take a hovercraft straight across open water. The [surface table](docs/field-guide.md#terrain-and-speed) lists traction and wading limits.

| Sector | Tactical feature | Launch code |
|---|---|---|
| Pier 07 | Eastern dock basins, a projecting quay and a container island | `pier` |
| Red Canyon | A western reservoir winds around sandstone spurs | `canyon` |
| Polar Station | An eastern sound splits around an icebound laboratory | `polar` |
| Jungle Ruins | Two headlands enclose an eastern lagoon and a temple island | `jungle` |
| Wind Cape | The western cape shelters a drill between battery banks | `wind` |
| Sahara | A flooded wadi bends around the western ruins and a sandbar | `desert` |
| [Knife Pass](preview/KnifePass.png) | A 600 × 600 m duel in the inner canyon with eight seams and five drills | `cut` |
| [Fern Basin](preview/FernBasin.png) | An 800 × 800 m jungle basin for up to four commanders, set to 2v2 on selection | `basin` |
| [Industrial Wasteland](preview/Industrial.png) | Secure the two banks of the western canal and contest three inland drills | `industrial` |
| [Autumn Frontier](preview/Autumn.png) | Birch stands, broken woodland and a winding river with gravel islands | `autumn` |
| [Flooded District](preview/Flooded.png) | Gunboats can follow flooded streets inland past pumping stations | `flooded` |
| [Concrete Jungle](preview/Concrete.png) | Tall residential blocks, garages and two canal cuts frame the western waterfront | `concrete` |
| [Breadbasket](preview/Breadbasket.png) | Barns and silos break up cultivated fields along the river terraces | `breadbasket` |
| [Archipelago](preview/Archipelago.png) | Three sounds separate four headlands. Navy and hovercraft can bypass the inland road | `archipelago` |
| [Blossom Pass](preview/Blossom.png) | A temple lake, blossom-lined mountain roads and spring showers | `blossom` |
| [Giza Plateau](preview/Giza.png) | Three pyramids, sandbars and a river along the western desert | `giza` |
| [Timberland](preview/Timberland.png) | Sawmills and forest roads around a western logging inlet | `timberland` |
| [Icebreaker](preview/Icebreaker.png) | A navigable sound winds around nine islands in the pack ice | `icebreaker` |
| [Pripyat](preview/Pripyat.png) | Overgrown estates, a disused cooling canal and the old amusement park | `pripyat` |

In a two-player game on Fern Basin, the first two markers now face each other along the eastern shore. Both can open with a shipyard. The two inland positions remain selectable. In a four-player game each side has a coastal and an inland yard. See the [duel results](docs/verification.md#starting-positions-on-macos--protocol-18) for the other stock maps.

The seventeen full-size maps cover 1200 × 1200 m. The two smaller battlefields have their own starts, drills, mineral fields and playable boundaries within the canyon and jungle landscapes. Aircraft can fly over rock ridges. Ground troops and hovercraft have to find a pass. Ridges also block construction and lines of fire. Ruined buildings and broken viaducts provide cover. Roads pass through the gaps between collapsed spans. Engineers can reopen the blocked approaches at road level. Surface type affects traction. Wheels excel on roads, tracks wade up to 5 m from natural banks and walkers handle steep slopes and the first 10 m of shallows. Hovercraft can take deep-water shortcuts. [Chassis guide](docs/field-guide.md#terrain-and-speed) Water shading combines reflections, wakes and overlapping wave patterns at different scales and directions.

The battlefield always spans **184 m vertically at the focus plane**. The angle and perspective stay fixed. Wider windows show more to either side. Landing craft, submarines and heavy ground units have larger silhouettes. All land vehicles still fit through a one-cell street. Use the same fixed height for all gameplay recordings.

[See an attack on an allied base in Jungle Ruins](preview/Jungle.png)

## Build from source

Both editions build the [Xiph.Org decoder](docs/engineering.md#ogg-vorbis-decoder) automatically from the [bundled C sources](third_party/xiph). The build uses libogg 1.3.6, libvorbis 1.3.7 and libvorbisfile. It needs no network access, codec installation or re-encoding for audio. Keep the [license notices](third_party/xiph/LICENSE.txt) with the library in `assets/lib`.

### macOS

Install Xcode or the Command Line Tools with a C++20 compiler and macOS SDK. The build uses CMake 3.25 or newer, Ninja, glslang and SPIRV-Cross. With Homebrew, run these commands from the repository root.

```sh
brew install cmake ninja glslang spirv-cross
./build.sh
./run.sh
./run.sh --metal --windowed
./run.sh --opengl --windowed
./run.sh --metal --arena pier --demo --ticks 120 --capture battle.png
./run.sh --metal --rt on --battle-benchmark --arena giza --ticks 7200 --benchmark 900 --display-stats --benchmark-audio
```

`./build.sh` defaults to Release. In a configured checkout, `./run.sh` asks Ninja to rebuild the game and its shader dependencies before launching `build/macOS/Release/bin/TitanCommand`. On first use it builds Release if the executable is missing. Keep the adjacent `assets` and `shaders` folders. Metal compiles translated shader sources at launch. No Vulkan SDK is needed on macOS.

The [eight-army benchmark](docs/engineering.md#measuring-an-eight-army-battle-on-macos) follows the battle at the normal camera scale. Metal can report display timestamps separately from submissions. The optional audio test runs the mixer with silenced output.

To create a standalone Finder application after a Release build, run `cmake --build build/macOS/Release --target mac_app`. Extract `build/macOS/Release/TitanCommand-macOS.zip` and open **Titan Command.app**. The archive includes the current maps, sound files and Metal shaders. The packager signs `Contents/Resources/assets/lib/libvorbisfile.dylib` first, then the app. It verifies both ad hoc signatures again after extraction. The app has no Apple notarization.

Run `./build.sh Release test` for the standard CPU suites. In a graphical session, `./build.sh Release gpu-test` adds 76 checks. These cover Metal, OpenGL, ray tracing, resizing, automatic fallback and the same 35 capture scenarios as Windows. Nine pixel comparisons cover six battlefields plus the Russian title screen, match setup and vehicle production sidebar. Five multi-process checks use Python 3 and local loopback. They include eight clients, mixed human and AI seats, a duel, cooperative play across Metal and OpenGL, and host migration. See [macOS results](docs/verification.md#macos-hardware-checks) and the [Metal effects replay](docs/effects.md#repeat-the-checks). Hardware ray tracing checks can skip on unsupported Macs. For debug builds, use `./build.sh Debug` and launch `build/macOS/Debug/bin/TitanCommand` directly.

Interactive Mac launches write graphics diagnostics to `~/Library/Application Support/TitanCommand/TitanCommand.log`. Automated captures and smoke tests report to the terminal and leave this log intact.

On Mac, **Command+S** saves in the map editor, **Command+Z** undoes and **Shift+Command+Z** redoes. **Command+Left/Right** changes map pages. In battle, use **Command+0–9** to store groups and **Command+A** to select the army. Command also works in place of Ctrl for mouse orders. The Ctrl shortcuts remain available.

Use **Command+Q** to quit. Depending on the keyboard settings, hold **Fn** to send function keys.

**F12** saves PNGs in `captures` beside the executable when possible. For read-only installs the game uses `%LOCALAPPDATA%\TitanCommand\captures` on Windows or `~/Library/Application Support/TitanCommand/captures` on macOS. A Mac app bundle always uses the latter folder.

### Windows

Install Visual Studio 2022 or 2026 with **Desktop development with C++**, the Windows SDK with FXC and C++ CMake tools for Windows including Ninja. Install a Vulkan SDK containing `glslc` and set `VULKAN_SDK` to its root. Include DXC with Shader Model 6.5 support for DirectX Raytracing. The DX12 raster path also builds without DXC. The build scripts use `vswhere` to locate MSVC. All model code and game assets are in this repository.

#### Visual Studio solution

Open [TitanCommand.sln](TitanCommand.sln) directly in Visual Studio 2026. Select **x64** and a configuration, then press **Ctrl+Shift+B** to build or **F5** to launch **Titan Command**. The first build prepares the shaders, decoder and game assets automatically.

| Configuration | Edition | Executable |
|---|---|---|
| Debug | Full game with debugging enabled | `bin\x64\Debug\TitanCommand.exe` |
| Release | Optimized full game | `bin\x64\Release\TitanCommand.exe` |
| Demo | Optimized offline demo with built-in maps | `bin\x64\Demo\TitanCommand.exe` |

Use the [MSBuild and packaging commands](docs/engineering.md#visual-studio-solution) to build from a terminal or create a ZIP from one of these folders.

#### Batch scripts

The batch scripts use a separate CMake build tree under `build\Release`. Run these examples from the repository root.

```powershell
.\tests.bat
.\build\Release\bin\TitanCommand.exe --safe
.\run.bat
.\run.bat --options
.\run.bat --arena jungle --players 4
.\run.bat --arena pier --teams 1122 --colors 3471
.\run.bat --arena polar --teams 1222
.\run.bat --arena canyon --teams 11112222 --maps
.\run.bat --arena polar --demo
.\run.bat --shipyard
.\run.bat --demo --ticks 3900 --turn 1 --focus 339 464 --vehicles
.\run.bat --arena pier --infantry --lang ru
.\run.bat --lang uk --workshop
```

`--players N` creates a free-for-all. Each digit of `--teams` sets a slot’s team from 1 to 8. `--colors` accepts one unique digit per active slot in palette order. Specify the roster before its colors.

Use `--infantry`, `--vehicles`, `--naval` or `--air` to open a production tab at launch. Older commands using `--units` still open Vehicles. `--defense` and `--designs` open the other catalogs.

`tests.bat` builds Release and runs 44 CPU suites by default, plus the audio source checks if Python 3.11 or newer is available. The [extended Windows configuration](docs/engineering.md#build-and-test) adds 55 presentation and graphics checks and five multi-process network tests. Four optional loopback relay checks bring the total to 109. See the [verification results](docs/verification.md) for the tested configurations.

Run `.\tools\package.ps1` after `.\build.bat Release` to create the universal ZIP and a matching unpacked folder in `build\packages`. Both Windows editions put only `TitanCommand.exe` and `assets/` at the archive root. The 14 Vulkan modules live in `assets/shaders`. The decoder and its license live in `assets/lib` as `vorbisfile.dll` and `LICENSE.txt`.

The [packager](tools/package.ps1) checks the edition and verifies the ZIP contents. Use `-Output` to select a fresh directory or `-Replace` to refresh an existing package whose unpacked files still match its ZIP.

### Offline demo build

Select **Demo** in the solution or use the following batch commands. The batch build sets `TC_DEMO_EDITION=ON` in a separate Release tree under `build\Demo`. The `--demo` runtime switch starts an AI exhibition in either edition. Launch without arguments for the main menu.

```powershell
.\build.bat Demo test
.\tools\package.ps1 -Demo
```

Share the entire `build\packages\TitanCommand-0.15.0-Demo-Win64.zip` archive. The executable embeds all 19 maps and the [audio credits](assets/demo-credits.txt). The Windows demo keeps logs and F12 captures under `%LOCALAPPDATA%\TitanCommandDemo`. Pass `--safe` or `--windowed` to the same executable for troubleshooting.

On macOS, use `./build.sh Demo test` followed by `cmake --build build/macOS/Demo --target mac_app`. The target produces `build/macOS/Demo/TitanCommand-Demo-macOS.zip`. The app uses its 19 built-in layouts and includes audio credits in `Contents/Resources/assets/demo-credits.txt` and the decoder license in `Contents/Resources/assets/lib/LICENSE.txt`. Interactive logs and F12 captures go under `~/Library/Application Support/TitanCommandDemo`.

The demo keeps its own settings, vehicle designs and battle files in `%LOCALAPPDATA%\TitanCommandDemo` on Windows or `~/Library/Application Support/TitanCommandDemo` on macOS. It uses the built-in layouts even when extra or edited maps are present. Only Training and stock skirmishes can be saved or replayed.

## Project notes

[Audit R6 and regression coverage](docs/audit-r6.md) includes the map fixes and a visibility benchmark. On Normal and above, commanders send nearby missile teams to intercept air raids. Line tanks fire every 65 ticks. Production tabs show order counts and the purchase tooltip shows how a choice affects the power grid.

## Current scope

Local skirmishes support one human and up to seven computers. Network play is experimental. Internet rooms require a shared relay. Direct connections and LAN discovery remain available for trusted networks on stock maps. Large formations can congest narrow routes. Each faction has its own specialist parts and equipment. Access to technology depends on the buildings in play. [Release checks and remaining work](docs/playtest.md) · [Four-hour results with eight armies](docs/stress.md#four-hour-results-on-windows-x64) · [Windows graphics and package checks](docs/verification.md#eight-armies-on-giza-plateau)
