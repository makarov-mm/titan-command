# Titan Command

Build a base, design combat vehicles and fight over mineral routes by land and water in a single-player isometric RTS. Destroy the opponent's last completed Headquarters to win. Both armies have the same roster, with every part available from the start. There are no factions, research prerequisites, population caps or production queue limits.

**0.3.0 · Windows x64 · C++20 · Vulkan 1.3**

[Buildings, units and vehicle parts](docs/field-guide.md) · [Simulation](docs/simulation.md) · [Renderer and tests](docs/engineering.md) · [Verification](docs/verification.md) · [Project origins](docs/lineage.md)

![A Gunboat and a custom hovercraft departing Pier 07](preview/Harbor.png)

## Play

**Portable archive** — Extract the folder and launch `play\TitanCommand.exe`. Keep the adjacent `assets` and `shaders` folders. A Windows x64 desktop and a Vulkan 1.3 driver with dynamic rendering are required. The portable game runs offline without a developer SDK.

**Source checkout** — Run `run.bat` after installing the [build prerequisites](#build-from-source). It launches `build\Release\bin\TitanCommand.exe` and builds it if missing.

**Language** — English is the default. Press **F6** or click the language code above the battlefield to choose Deutsch, English, Español, Français, Italiano, Русский or Українська. The game remembers this choice and your designs in `%LOCALAPPDATA%\TitanCommand\blueprints.txt`. Documentation is in English.

## Take to the water

1. Choose **Base → Shipyard**. Green markers show open shoreline sites on the battlefield and minimap. Move the preview onto a bank. The arrow shows the launch direction. Click to build for **360 credits**.
2. After 11 seconds, choose **Units → Gunboat**. The first boat costs 160 credits and takes nine seconds with full power. If the queue shows **Waiting for clear water**, move vessels away from the slip. The paid order launches automatically.
3. Select the Gunboat and right-click water or a blue part of the minimap. It steers around islands, headlands and docks. Right-click a hostile coastal target to approach a firing position without beaching the hull.
4. For a landing party, open **F4 → Hover**, choose the other parts and save a design. Order it from **Designs**. A Factory builds it. Right-click across the bank to cross in either direction. A hovercraft can capture the shore drill while the boat provides cover.

In a mixed selection, only units that can travel to the requested surface take the move order. Other units retain their orders. Infantry, trucks, wheels, tracks and walkers stay on dry ground. Gunboats stay afloat. Hovercraft use both surfaces, and helicopters fly above them.

| Place a Shipyard | Support the landing |
|---|---|
| ![Valid shore placement with launch arrow and minimap](preview/Placement.png) | ![Gunboat engaging a position across the channel](preview/Clash.png) |

## Your first minute

1. **Secure a drill.** You start with six combat vehicles selected, a working Harvester and 1,400 credits. Right-click drill **B** on the minimap to send the squad and start the clock. Hold the ring uncontested for five seconds to earn five credits per second until the enemy takes it.
2. **Protect the mineral route.** The gold diamonds mark eight finite fields. Your Harvester automatically brings loads of up to 220 credits to the Refinery. Select the truck and right-click another field to reroute it. Order a second truck from **Units** if the road is safe.
3. **Expand the base.** Click **Base → Barracks**, then click a clear site within 54 m of any completed friendly structure. Use **Defense** to cover the approach. Hold Shift to place another copy. Watch the power meter. A deficit slows production and shuts down defenses, radar and vehicle repairs.
4. **Train and attack.** Order Riflemen to guard the drill. Select the main force and Shift + right-click to advance while engaging enemies. Right-click a specific enemy unit or structure to focus fire. A raid on the enemy power grid can clear a path through the defenses.

The right sidebar combines a north-up minimap, storage and power meters, four production tabs, the active queue and the Workshop. An operational Radar reveals enemy units and secondary structures on the minimap. Enemy headquarters remain marked even when radar is offline.

![Opening deployment and construction sidebar on Pier 07](preview/Pier07.png)

## Design a vehicle

![A heavy walker with a laser, rotary gun and rocket rack in the Workshop](preview/Workshop.png)

1. Press **F4** or click **Workshop**. Select one combat vehicle first to start from its parts. Time stops while you design.
2. Choose wheels, tracks, legs or hover propulsion, then a light or heavy hull. Fit a rotary gun or laser on each side and rockets or a howitzer on the roof. These five choices give **64 configurations**. Drag the model to rotate it and compare cost, health, speed, range and build time.
3. Click the name field, type a name and press **Enter** or **Save blueprint**. Click its **Designs** card to order it at a Factory. The shortest compatible queue takes the order. Multiple factories work in parallel.
4. **Edit** a design to modify it, save a copy or remove it. Queued and deployed vehicles keep the name and parts they had when ordered. The four standard vehicle cards have separate balance values.

See the [field guide](docs/field-guide.md) for all ten base structures, three defensive weapons, infantry, support units, standard vehicles and custom design formulas.

## Controls

| Input | Action |
|---|---|
| Left-click or drag | Select a unit, building or group. Shift toggles a unit or adds a rectangle. |
| Right-click | Move, attack a target, assign a Harvester to a field or send an Engineer to repair a building. |
| Shift + right-click or T then click | Attack-move. |
| B / G or Ctrl + A / F | Stop, select the army except Harvesters, or center the selection. |
| Ctrl + 0–9 / 0–9 | Save or recall a group. Recall again to center it. |
| Z / X / C / V | Queue Brawler, Flanker, Marksman or Artillery. |
| Left-click / right-click the production queue | Jump to its producer or cancel its newest order for a refund. |
| Right-click during placement | Cancel the pending structure. |
| WASD, arrows or middle drag | Pan. Shift speeds up keyboard movement. |
| Wheel / Q or E | Zoom at the cursor or rotate by a quarter turn. |
| H / click a drill letter above the battlefield | Jump to your starting headquarters or a drill. |
| Left drag / right-click on the minimap | Move the camera or issue an order. |
| Space / Esc | Start or pause, cancel a pending action or close a panel. |
| R while paused or after a result | Restart the current sector. |
| F1 / F2 / F4 / F6 | Open help, choose a map, design a vehicle or change languages. |
| Tab / M | Toggle autopilot or mute game audio. |
| F3 / F5 / F12 | Show adapter and FPS, hide the HUD or save a PNG in `captures` beside the executable. |

## Battlefields

| Sector | Tactical feature | Launch code |
|---|---|---|
| Pier 07 | Eastern dock basins, a projecting quay and a container island | `pier` |
| Red Canyon | A western reservoir winds around sandstone spurs | `canyon` |
| Polar Station | An eastern sound splits around an icebound laboratory | `polar` |
| Jungle Ruins | Two headlands enclose an eastern lagoon and a temple island | `jungle` |
| Wind Cape | The western cape shelters a drill between battery banks | `wind` |
| Sahara | A flooded wadi bends around the western ruins and a sandbar | `desert` |

| Sahara | Jungle Ruins |
|---|---|
| ![Gunboats passing the ruins of the wadi](preview/Sahara.png) | ![A fight in the eastern lagoon](preview/Jungle.png) |

## Build from source

Install Visual Studio 2022 or 2026 with **Desktop development with C++**, the Windows SDK and C++ CMake tools for Windows including Ninja. Install a Vulkan SDK containing `glslc` and set `VULKAN_SDK` to its root. The build scripts use `vswhere` to locate MSVC. All model code and game assets are in this repository.

```powershell
.\tests.bat
.\run.bat
.\run.bat --arena jungle --demo
.\run.bat --shipyard
.\run.bat --demo --ticks 2010 --turn 1 --focus 78 87 --span 120 --units
.\run.bat --lang uk --workshop
```

`tests.bat` builds Release and runs six test suites by default. Use `build.bat Release` after editing code or shaders. The [engineering notes](docs/engineering.md) explain the optional Vulkan checks and command-line captures. The portable copy in the archive stays separate from developer builds.

## Current scope

Skirmishes are local against the computer. The main battlefield is fully visible. Each map has a connected coastal route with fixed banks. The Gunboat is the first dedicated naval unit. The game has no troop transports, multiplayer, campaigns or in-progress match saves. Large formations can congest narrow routes. Army size depends on income and production capacity in play, with practical performance limits determined by the machine.
