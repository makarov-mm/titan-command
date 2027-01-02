# Titan Command 0.15.0 field guide

Open the [illustrated catalog](catalog.html) in a browser to compare models, prices, health, power, build time, speed and range. The field roster includes the faction variants and neutral objectives. The catalog pairs English and Russian descriptions and shows Workshop parts individually. Choose a portrait to see the model and its details.

**Eliminate all opposing commanders to win.** Your faction determines your Line tanks, infantry specialists, fortifications, deployable vehicles, naval escorts, gunships and exclusive Workshop parts. Build a Radar and a Technology center to unlock advanced designs. Army size is unlimited. Each production tab accepts 50 pending orders, including jobs in progress.

## Campaign and field controls

Press **C** on the main menu for [17 linked operations](operations.md). Each faction leads five missions before the two-part finale. **F7** saves a local game, **F8** loads it, **F9** toggles recording and **F11** opens the [replay viewer](archive.md).

Use **Shift + right-click** for a queued attack-move or attack. Add **Ctrl** for a travel waypoint. Press **P** to patrol to the cursor, **K** to cycle stance and **L** to set the next formation. Each unit can store 32 extra legs. Idle Repair trucks service nearby machinery automatically. [Order details](tactics.md)

## Set up a skirmish

The menu shows an independent battle. The two sides replace losses and reinforce the center. Your current match stays paused while the menu is open.

Choose **Skirmish** from the main menu or press **F2** to configure a match. You command slot 1. The computer commands the other slots. Open [Settings](#settings) to adjust the display, mouse sensitivity, language or sound.

1. Pick a sector with the mouse or keys **1–8** on the current page. Each preview marks the starting positions in player colors. A white ring identifies yours.
2. Choose **1v1**, **2v2**, **1v3**, **4 / Free for all** or **4v4**. In 1v3 the three AI players fight together against you. Use **−** and **+** for any count from two to eight.
3. Use the arrows in each **Team** column to give allies the same letter. Keep at least two different letters in play. Give everyone a different letter for a free-for-all.
4. Click the **Difficulty** and **Tactics** cells on each computer-controlled row to choose its behavior. Allies can use different strategies too.
5. Pick a color on each row. Choosing an occupied color swaps the two players’ colors. Check the preview, then select **Deploy** or press **Enter** to start a new battle. **Esc** returns without replacing the current match.

Allies share vision and appear on your minimap even without a Radar. They help defend drills and cannot damage your forces. Each player commands their own army and manages their own credits, power grid, production queues and construction sites.

### Victory

**Destroy all enemy buildings.** A commander stays in the match while they control any building. This includes defenses, walls, captured structures, construction sites and powered-down buildings. A garrison in a civilian building, a drill or a service point cannot keep a commander in play.

**Losing construction access.** If your last completed HQ falls or changes hands, all building projects pause, including a second HQ under construction. You cannot buy a replacement HQ, place defenses or extend walls, even at a held drill. Your troops can still fight and your production buildings can still train units. Deploy an **HQ crawler** from a surviving Factory or use an Engineer to take a completed HQ. Work resumes on existing foundations without a second payment. An ally's HQ only serves its owner.

**Enemy recovery.** On every difficulty a computer opponent can use a crawler already in the field or prioritize one in a Factory queue. A new crawler costs 1,050 credits and takes 28 seconds to produce, or 80 seconds on backup power. Look for it near a surviving Factory and intercept it before it reaches a clear 3 × 3 plot. Destroying the Factory after launch leaves the crawler operational.

Each commander is eliminated separately. If other teams are still fighting, your remaining units and buildings are destroyed. Your drills and service sites become neutral. Allies in the capture ring can finish taking a site you started to claim. You can watch the rest of the battle. Your team wins when all opposing commanders are out. **Restart** keeps the sector, teams, colors and AI settings.

### Battle report

Select a chart after victory or defeat. **Left** and **Right** cycle through the tabs. Hover over the plot to compare values at the nearest sample. The time above the player list follows the cursor. Hover over a row to highlight its line. Click a row to hide or restore the line. Hiding the last visible line restores everyone. **Summary** shows all eight final values and **Charts** returns to the plot.

| Chart | What it measures |
| --- | --- |
| Income | Credits earned from resource deliveries, controlled drills and salvaged wrecks. Starting funds, sales and refunds are excluded. |
| Harvested | Credits paid for delivered cargo, including the premium for rich crystals. |
| Spent | Construction, production, repairs and refits. Cancelled orders reduce the total when their payments are refunded. Selling a building does not undo the cost of constructing it. |
| Credits | Credits available to spend at that point. |
| Units | Current unit count, including harvesters, transported units and garrisons. |
| Built | Buildings completed since the start of the battle. |
| Kills | Enemy units destroyed by this commander. |
| Lost | This commander's unit losses. |

Each row uses the commander's original player number, alliance letter and map color. A diamond marks your row.

### Factions, light and neutral buildings

Select the faction cell in a slot to cycle through Standard, Union and Caravan. A Union Factory can feed **45** power into the grid while production is disabled. A stationary Caravan Repair truck within **18 m** can refit a compatible vehicle in **nine seconds**. The [faction guide](factions.md#choosing-a-faction) compares the rosters. Standard specializes in sensors and precision weapons, Union in heavy armor and artillery, Caravan in mobility and inexpensive troops. Finish a Factory and your faction's specialist building to order a Kestrel, Rampart or Wayfarer from **Vehicles**.

Choose **Night** for vehicle headlights and street lighting. Attack street furniture with **T** and a click. A section of cable falls when a supporting pole breaks. A neutral Factory or Helipad becomes yours after five uncontested seconds in its ring. [Capturing production sites](city.md#neutral-production-sites)

For a network game with two to eight people, choose a stock map on **F2**. Set team letters, colors and computer settings, then press **N**. The host plays seat 01. Guests take the available **Human** seats in order. Click **8 humans** for a full room or click an individual seat to switch between **Human**, **AI** and **Closed**. For two friends against two computers choose **2v2** and leave the default seats as they are. [Hosting and joining](operations.md#network-play)

If your last base falls, you can still watch through your allies’ sensors. Once your entire team is out, you can follow the remaining armies. Keep the game open during a brief outage. The connection panel counts down 25 seconds for automatic recovery. If a guest leaves, a computer takes over that army while the remaining players continue together. If the host leaves mid-match, another player automatically takes over hosting. A computer commands the former host's army. Your units, orders, alliances and camera stay with you. If only one guest remains when the host leaves, play continues locally and **F7** becomes available. [How host migration works](operations.md#automatic-host-migration)

### Computer opponents

Difficulty changes how often a commander gives orders and how many military orders it tries to keep in production. All commanders start with the same credits and forces. They pay the same prices and obey the same sight, range and damage rules.

| Difficulty | Decision interval | Military queue target | First assault timing |
|---|---:|---:|---|
| Easy | 8 s | One basic reinforcement every 48 s at most | 240–420 s |
| Normal | 4 s | 1 | 35 seconds later |
| Hard | 2 s | 2 | Standard |
| Very Hard | 1 s | 3 | 10 seconds earlier |

Choose **Easy** for a first game. This opponent runs one Harvester, leaves the drills to you and maintains up to six basic fighters. Rush waits four minutes before raiding, Balanced five, Economy six and Fortress seven. Each raid can send one tank and one infantry unit. Follow-up raids wait at least two minutes. Try building a Refinery, a Power plant and a Factory, then send four more Line tanks with your starting patrol.

**Normal** is the default. From Normal upwards, a visible air raid within 120 m of home can draw up to two nearby missile units. An opponent without local missile cover can order a rocket vehicle or, for Standard and Union, a Rocketeer. A scouted anti-air emplacement can prompt an artillery purchase instead of a bomber. The following tactics describe Normal through Very Hard. Very Hard commanders also repair damaged buildings, react to nearby threats and use visible service sites to recover wounded vehicles. Tactics set opening priorities and the earliest time for a concerted attack. Patrols can make contact much sooner. Actual departure depends on the decision interval and available forces.

| Tactics | First assault on Hard | What to expect |
|---|---:|---|
| Balanced | 75 s | Contests drills while developing the base, then sends regular attack waves. |
| Fortress | 180 s | Builds defenses and a Repair pad, patrols the perimeter and retains a home guard after sending its main force out. |
| Economy | 120 s | Orders extra Harvesters, expands storage and rushes Radar and Technology center construction. Raid its mineral routes early. |
| Rush | 18 s | Advances early with fast vehicles and cheap infantry, adding Flame tanks while delaying fixed defenses. Defend the approach to your Refinery. |

For a cooperative match, give your ally **Fortress** if you want to take the lead in raids. Try **Rush** alongside **Economy** for a pair of rivals who put pressure on you at different times.

See [tactical playtests](tactics.md) for twelve AI matchups and examples of using forward posts, refits and crossings.

## First orders

1. Place a Power plant and a Refinery. Their combined cost is 620 credits. Leave the striped unloading bay clear so the included Harvester can roll out after 12 seconds.
2. Send your Line tanks to a drill. Use **Shift + right-click** for attack-move, or right-click the ground to keep driving under fire.
3. Build a Barracks and a Factory for 660 credits. With the remaining 120, buy a Medic and a Rocketeer (Grenadier for Caravan), or save toward Radar.
4. Right-click a hostile building to focus fire. Taking out a Power plant can shut down automated defenses and disable the Radar range bonus. Keep moving when enemy howitzers fire.

Every player on every map starts with **1,400 credits**, one completed Headquarters, **two Line tanks** and **three Riflemen**. Computer commanders pay the same prices and build their own production lines.

## Settings

Open **Settings** from the main menu or the pause menu. Click the arrows beside a value, or use **↑ / ↓** to select a row and **← / →** to change it. The display mode lasts for the current session. Other changes save automatically. **Enter**, **Esc** and **Back** return to the previous menu. **Restore defaults** resets the display, controls and audio while keeping your language and saved designs.

### Display and mouse

- **Display mode** starts in borderless fullscreen on Windows and macOS. While focused, the game stays on top and draws its own pointer. The hidden system pointer stays at the center of the display. **Alt+Tab** on Windows or **Command+Tab** on macOS releases the mouse until you return. Choose **Windowed** for the system pointer.
- **Mouse speed** controls relative motion in fullscreen. On Windows, absolute input from a tablet or remote desktop keeps its pixel scale. The default is **150%**. Adjust it from **50% to 300%** in steps of ten percentage points. Lower it for finer selection, or raise it to cross a wide display faster. Windowed play uses the system pointer speed.
- **Camera speed** controls keyboard and edge scrolling separately. It starts at **100%** and ranges from **50% to 180%**. Hold **Shift** to pan faster.
- **Show FPS** keeps the frame rate on screen. In battle, press **F3** to see the active renderer, adapter, scene resolution and FPS.

### Graphics on restart

Choose a mode and restart Titan Command. **Automatic** is the default.

On macOS, choose Metal or OpenGL 4.1. Metal offers **Off**, **Adaptive** and **Full resolution** ray tracing on supported hardware. Adaptive adjusts scene and lighting resolution to target 60 FPS. The interface stays at the display resolution. MSAA can be changed independently. OpenGL uses raster lighting.

Windows modes are listed below.

| Mode | Behavior |
|---|---|
| Automatic | Tries Vulkan first on higher-performance hardware and DX11 first on integrated or low-memory adapters. If Vulkan fails to start, it tries DX11. If DX11 fails, it tries WARP. |
| DX11 | Starts with Direct3D 11 hardware rendering and keeps WARP available as a fallback. |
| DX11 Lite | Reduces scene resolution and shadow detail for slower hardware, with WARP as a fallback. The interface stays at the window resolution. |
| Vulkan | Selects Vulkan 1.3 directly. Supports optional hardware ray tracing. |
| DX12 | Selects Direct3D 12 directly. Supports optional hardware ray tracing. |
| OpenGL | Selects OpenGL 4.3 directly. Uses up to 4× multisample anti-aliasing. |
| WARP | Uses the Windows software renderer on the CPU. Useful for troubleshooting when hardware rendering fails. |

**Ray tracing** is on by default and takes effect on restart. Vulkan and DX12 use it for shadows and reflections on supported hardware. If those features are unavailable, the game uses raster lighting. DX11, DX11 Lite, OpenGL and WARP always use raster lighting. Look for **RT** in the renderer name to check whether ray tracing is active.

If a selected renderer prevents startup, run `TitanCommand.exe --safe --lite` and choose **Automatic** or **DX11 Lite** before restarting. The [GPU guide](GPU_COMPATIBILITY.md) explains how to check the startup log.

### Language and audio

Choose **Language** to switch the interface. Set **Master volume** for the entire mix, then adjust **Battle sounds**, **Unit voices (DE)**, **Interface sounds**, **Ambience** and **Music** independently. Press **M** to mute or restore audio without changing the saved levels.

[German radio calls](radio.md) play at 85% by default with every interface language. Set **Unit voices (DE)** to 0% to keep the battle effects and silence the crew. When a group receives a command, only one participant responds. An Engineer in a mixed squad can confirm a takeover and a Medic can confirm treatment. A Carrier pilot reports rescue flights and delays at a busy Repair pad. Rapid orders and automatic reports share one channel, so some replies are intentionally skipped.

## Reading the battlefield

The camera stays at one height. The current framing enlarges objects near the center by 13% at the same resolution. Landing craft are a further 24% larger, submarines 22%, HQ crawlers 16%, Striders and Siege legs 14%, Bastions and Atlas launchers 12%, and other heavy custom ground hulls 7%. A one-cell street still fits the largest land chassis. Its vertical span is 184 m at the focus plane, so wider windows show more terrain on either side. Pan with **WASD**, the arrow keys, the screen edges or a middle-button drag. Hold **Shift** to speed up keyboard and edge panning. Edge panning stops while dragging a selection or using a menu. Rotate a quarter turn with **Q** or **E**. **H** centers on a completed HQ, or another surviving base if all your HQs are gone. **F** centers on the selection.

Click or drag on the minimap to move the camera. Right-click a point there to send selected units. The five letters above the map jump to individual drills. The coastal drill is **E** on eastern shores and **A** on western shores. A Gunboat can cover its ring from offshore.

On **Knife Pass**, the southern base sits closer to the center of the canyon. Drill C is accessible by routes of similar length from both starts. The nearest ore on each side lies east of the southern base or west of the northern base.

On **Fern Basin**, the default duel pits the two coastal bases against each other. Place the refinery west of headquarters and the factory east to extend your construction radius toward the shore. In a four-player match, the inland commanders can support their coastal allies at the central drills.

On **Industrial Wasteland**, the southern force can approach drill A without crossing the canal. The northern force has a similar route to B. The three inland drills C, D and E have approaches of comparable length from the two coastal bases. In a default duel the northern rear ore field lines up with the refinery bay. Ore grades and field sizes are unchanged.

Press **F5** to hide or restore the interface. Hiding it cancels pending placement, building tools and attack targeting. **M** mutes or restores game sound. In a crowded battle, command clicks, captures and match results take priority over weapon sounds.

In a duel, both players start on the coast. In 2v2, each team has one coastal base and one inland base. In 4v4, each team has two of each. The southern and northern teams face each other across the central drills. Changing team letters keeps the same starting positions for each slot.

## Wildlife

Keep an escort near Engineers and Medics when crossing bear country. Brown bears and polar bears charge human infantry within 27 m of a clear approach. Each bite deals 110 damage, once per second within 4.4 m. A lone Rifleman can die in four bites. An armed soldier under attack fires back. Right-click a charging bear to send help, or retreat behind a building. Bears stay within reach of their home range and ignore robots and vehicles.

Hover over a visible animal to see its name and health. To fire deliberately, select armed units, press **T** and left-click the animal. A normal right-click near peaceful wildlife still gives a movement order. Shells and bombs can also hit animals. Killing one earns no experience or kill credit.

| Animal | HP | Where to look |
|---|---:|---|
| Deer | 85 | Blossom Pass, Timberland, Pripyat, Autumn Frontier, Breadbasket, Wind Cape |
| Brown bear | 260 | Blossom Pass, Timberland, Pripyat |
| Polar bear | 295 | Icebreaker, Polar Station |
| Gazelle | 65 | Giza Plateau, Sahara, Red Canyon, Knife Pass |
| Wild boar | 135 | Blossom Pass, Pripyat, Jungle Ruins, Fern Basin, Autumn Frontier, Breadbasket, Flooded District, Industrial Wasteland, Concrete Jungle |
| Tapir | 120 | Jungle Ruins, Fern Basin, Archipelago |
| Orca | 360 | Icebreaker, Polar Station, Timberland, Wind Cape, Archipelago, Pier 07 |

Deer, gazelles, boars and tapirs flee approaching ground forces. Orcas turn away from boats and hovercraft. Look for their dorsal fins, wakes and occasional bursts of mist. The animals start at different locations each match. Death leaves a temporary stain on land or a ripple at sea. Both disappear within nine seconds.

## Selecting and commanding units

A selection box keeps all controllable escorts with your armed troops, including Repair trucks, Medics, Engineers, unarmed transports and mobile bunkers. If the only selectable units are Harvesters, the box selects them across every drive and hull. Enemy units and automatic Carriers do not count.

**Shift + click** toggles a unit. Use Shift to add a support escort to a combat group. Harvesters always stay separate from other types. **G** or **Ctrl + A** selects the army, including support units, and falls back to Harvesters when no other controllable units remain. Press **B** to stop or **T** and then click a destination for attack-move. **F1** opens the controls in battle.

- **Double-click** one of your units to select all of that type in the current view. For Bunker trucks, hold **Ctrl** during the double-click to avoid deploying the truck. Harvesters count as one type across all drives and hulls. Ships and aircraft match others of the same family and weapon or mission module, regardless of deck or airframe. Custom land combat units match by roof module and number of lasers, even if the left and right weapons swap sides. Each standard land role has its own type.
- The portraits at the bottom center count the units of each selected type. Click one to keep only those units selected. Hover to check combined health. A single unit also shows details such as range, terrain speed, cargo or remaining bombs.
- Use **Ctrl + 0–9** to save the selection in one of ten groups for this battle. Save an empty selection to clear a number. The lower left shows each live group with its number and surviving count.
- Press a **number** or click the matching portrait to recall a group. Repeat while it is selected to center the camera. Hold **Shift** to add a group. You can group Harvesters together, but adding combat units removes the Harvesters from the selection.

## Scouting, fog and jamming

Black ground is unexplored. Reconnaissance reveals terrain, mineral cells and enemy contacts to everyone on your team. As soon as you lose sight, opponents vanish and your units stop tracking them. The terrain stays bright for two seconds and darkens over the next three. An explored mineral field shows the amount you last saw until you scout it again.

With a powered Radar, the minimap tracks enemies your team can currently see. Without one you still see allied forces and spotted enemy headquarters. A drill’s letter stays available for camera navigation. Scout the site to identify its owner.

| Sight source | Radius |
|---|---:|
| Deployed Surveyor | 265 m |
| Powered Radar | 202 m |
| Scout legs | 184 m |
| Powered Signal station | 180 m |
| Headquarters | 157 m |
| Flanker | 151 m |
| Warden, Rotorcraft, Bomber and custom combat aircraft | 143 m |
| Gunboat, Corvette, Gatling boat, Flak boat and custom ships | 127 m |
| Submarine | 120 m |
| Dropship, Carrier and Landing craft | 110 m |
| Occupied house or bunker | 110 m |
| Harvester | 92 m |
| Other units | 110 m or their current weapon range plus 20 m, whichever is greater |
| Wall or Wire wall | No sight of its own |
| Other active buildings and defenses | 94 m or their base firing range plus 30 m, whichever is greater |
| Captured drill | Its entire sector, including coastal waters |
| Forward service site | 76 m |
| Construction site or manually disabled building | 42 m |

Each [drill](../preview/Drill.png) has a rotating radar dish. Its sector contains every map cell closer to that drill than to any other. Capture it to reveal the sector immediately for your whole team, even without a Radar building. Holding a contested drill keeps the feed live. Losing it ends the feed, so leave a scout if you want to keep watching a key road. Enemy jammers can block the drill's signal.

A powered **Jammer** blacks out a 126 m radius for opponents, including previously explored ground. A vehicle or ship carrying a jammer covers 94 m even during a power shortage. A nearby enemy unit can still see within 68 m of itself and an enemy building within 38 m. Send scouts into the blackout to spot targets for artillery. When the jammer leaves or stops operating, explored terrain becomes available again. Spotting a target does not guarantee a clear shot through a ruin. Select a Jammer or a single mobile jammer to display its [radius](../preview/Range.png).

## Minerals and drills

Full-size maps have **24 fields**. Knife Pass has eight and Fern Basin has twelve. Each stock field holds 4,800 units of ore. All 40 cells in a field are traversable. The eight densest cells hold 200 units each. Moving outwards, twelve hold 150, ten hold 100 and the ten sparsest hold 40 each. The small clusters along the edge run out first if you harvest from that side.

| Field | Credits per unit | Full 220-unit load | Whole field |
|---|---:|---:|---:|
| Gold | 1 | 220 | 4,800 |
| Rich (violet, blue and teal) | 3 | 660 | 14,400 |

Duels have six rich fields. Matches with three to eight players have four, near the center. A truck can mix ore grades. The colored crystals in its bed and the colored segment of its cargo bar show the rich fraction. A load of 100 rich and 120 ordinary units pays 420 credits.

Every **new Refinery includes one Harvester** in its 400-credit price. At completion a light wheeled truck rolls out of the striped bay and starts mining automatically. If a unit blocks the bay, move it away. The truck waits for the bay to clear and the Refinery to be enabled. It takes no production time or queue slot. Capturing a Refinery grants the building alone. Order additional Harvesters from a **Factory**, including saved designs. With a Harvester selected, hover over a mineral cell on the map or minimap for the collection cursor. Right-click to send the truck.

A Harvester lowers its toothed drum on a cell, loads 60 units per second and rolls to a nearby cell when the crystals run out. The bed fills in about 3.7 seconds of actual gathering, plus driving time. It returns with a partial load if no nearby cell is available. The striped bay on the south side of a completed, enabled Refinery receives up to five units per tick from each truck. Rich cargo unloads first. Keep the cross lane and exit clear. The field loses minerals during loading and the balance increases on delivery. A destroyed truck loses its cargo.

Select a Harvester and right-click a live field to set its source. A truck seeks another reachable field when its current field runs dry. **B** parks it. A move order sends it to the destination and resumes mining afterward. Double-click one truck to redirect all your Harvesters in view.

Hold a drill with a ground unit or hovercraft within **18 m** for **five unopposed seconds**. Allied troops can continue the capture if the first player leaves the ring. They cannot take a drill from an ally. Opposing teams in the ring freeze capture progress while the current owner keeps earning **five credits per second**. Only the owner receives credits and can use the drill to build an outpost. Holding all five earns 25 credits per second. Drill income continues after the mineral fields run dry.

Base storage holds 3,000 credits. When full, trucks retain the surplus and drills stop adding credits. Spend credits or finish another Silo to resume income.

![A Harvester working the rich seam on Pier 07](../preview/Mining.png)

## Technology and purchase cards

Use **Base** for structures and **Defense** for fortifications. Hover over any purchase card to see its name, statistics and any missing requirement. A gray picture with a padlock means a building or technology is missing. A red price means you need more credits. The tables here cover all three factions. Your production tabs offer only your faction's equipment.

| Required buildings | Unlocks |
|---|---|
| Factory | Signal station (Standard), Walker forge (Union) or Reclamation yard (Caravan). |
| Signal station | Resonator, Laser tower, Kestrel, Scout legs and Target designator. |
| Walker forge | Crucible, Rampart, Siege legs and Heavy mortar. |
| Reclamation yard | Tempest, Wayfarer, Half-tracks and Recovery crane. |
| Radar | Technology center, Marksman, Artillery, second land laser, howitzer, heavy ship deck and aircraft laser. Standard gains the Missile battery, Corvette and naval missiles. Union gains the Crucible, Rotary battery, Gatling boat and naval Gatling guns. Caravan gains the Surveyor. Standard and Union gain the Listener. All three unlock the Counter-battery station. |
| Radar and Technology center | Reactor, Jammer, Strider, Bomber, Bastion (Standard) and Atlas launcher (Union). Enables mobile jammers on land and at sea, heavy airframes and bomb racks on either airframe. |

Each unit also needs its own production building, listed below. Keep its exit clear. A completed Factory vehicle waits in the paid queue if it cannot deploy near the gate. Only your completed, enabled buildings count. The main-menu Workshop is independent of the last match. During a battle you can still preview and save a locked design. Its entire card stays locked until you meet every requirement.

Losing, selling or switching off a required building locks the affected cards and pauses dependent construction and queued jobs. Restore the building to resume progress. Existing units and finished structures remain in service. A general power shortage affects automatic defenses, production speed and sensors but preserves technology access while the prerequisites remain enabled. Each commander starts with two Line tanks and three Riflemen.

## Base structures

Choose a card in **Base** or **Defense**, then left-click a clear site. Right-click to cancel placement. The new building's center must lie within 54 m of one of your completed structures or one of your uncontested drills. Both wall types and Field bunkers provide no construction radius. Other completed buildings keep theirs even if the enemy takes the drill later. Every bunker placed from **Defense** requires a nearby building even when you hold a drill. A forward Refinery shortens the return trip from distant fields. Leave room around the Refinery for two-way traffic. A site blocks movement immediately and starts with 20% of its final health. Its functions and power balance come online at completion.

Foundations snap to 10 m cells at the cursor. One open cell between foundations fits infantry and every ground vehicle in single file. Buildings can touch. Bordering pads then form a wall. Keep clear of the refinery bay and the Shipyard launch channel.

| Cells | Structures |
|---|---|
| 3 × 3 | Headquarters, Refinery, Factory, Reactor, Technology center |
| 2 × 2 | Power plant, Barracks, Radar, Repair pad, Shipyard, Helipad, Jammer, Signal station, Walker forge, Reclamation yard |
| 1 × 1 | Silo, both wall types, all bunkers and all gun emplacements |

Power values below show output as positive and demand as negative. When demand exceeds supply, **Low power** shows the deficit. The command post announces the outage and the return of power. The warning adds **Defenses offline** when an active gun loses power. All automatic gun emplacements darken, drop their targets and stop reloading. Once power returns they find fresh targets and resume their remaining reload time. Bunker and building occupants can still fire.

A shortage cuts unit production to **35%**. Radar bonuses, stationary jamming and Repair pads go offline. Construction, mineral deliveries and drill income continue.

| Structure | Cost | Power | Time | HP | Function |
|---|---:|---:|---:|---:|---|
| Headquarters | 850 | +20 | 22 s | 13,000 | Provides power and enables construction. A second HQ keeps construction running if the first falls. |
| Power plant | 220 | +100 | 8 s | 3,600 | Feeds the entire base. Spread plants apart to make simultaneous attacks harder. |
| Refinery | 400 | −25 | 12 s | 5,400 | Includes one light wheeled Harvester. Accepts mineral deliveries. Build near a distant field to shorten the return trip. |
| Barracks | 180 | −10 | 7 s | 3,200 | Trains four human [infantry](#infantry) types and one combat bot per faction. |
| Factory | 480 | −30 | 14 s | 6,200 | Builds combat vehicles, Harvesters, Repair trucks, Minelayers, HQ crawlers, Bunker trucks and saved combat blueprints. Additional factories run in parallel. |
| Silo | 100 | 0 | 5 s | 2,500 | Adds 2,500 credits of storage. Amber gauges show the fraction of total capacity used. Hover to read the percentage, capped at 100%. Losing one leaves existing funds intact but may prevent further deposits. |
| Radar | 210 | −15 | 8 s | 2,600 | Enables enemy tracking on the minimap and adds 8 m of engagement range to armed units and defenses. Multiple radars provide redundancy. |
| Repair pad | 230 | −15 | 8 s | 3,500 | Provides a Carrier and services one vehicle at a time at 85 HP/s. Shares its bay with refits. |
| Shipyard | 360 | −20 | 11 s | 4,900 | A coastal production building. The landward platform needs dry ground and the slip must point into open water. Builds Gunboats, faction escorts, Submarines, Landing craft and custom ships. |
| Helipad | 360 | −20 | 11 s | 3,800 | Builds Wardens or Caravan Rotorcraft, Bombers, Dropships, additional Carriers and custom aircraft. Rearms bomb racks for free. |
| Technology center | 500 | −30 | 16 s | 4,600 | Requires Radar. Unlocks the Reactor, jamming equipment, Bastion (Standard), Atlas launcher (Union), Strider and advanced aircraft. |
| Reactor | 760 | +410 | 21 s | 7,100 | Supplies slightly more than four Power plants. Protect it against sabotage to avoid a sudden power deficit. |
| Jammer | 360 | −40 | 12 s | 3,500 | Denies enemy sensors within 126 m. Keep a patrol nearby to intercept scouts. |
| Signal station | 290 | −15 | 10 s | 2,900 | Standard, 2 × 2. Unlocks the Resonator, Laser tower, Scout legs and Target designator. The powered station sees 180 m. |
| Walker forge | 390 | −25 | 14 s | 4,700 | Union, 2 × 2. Unlocks the Crucible, Siege legs and Heavy mortar. Powered forging improves anchored armor. |
| Reclamation yard | 320 | −15 | 11 s | 3,700 | Caravan, 2 × 2. Unlocks the Tempest, Half-tracks and Recovery crane. Doubles the salvage fraction while powered. |

## Managing buildings

Choose a tool above the **Base** and **Defense** tabs, hover over one of your completed buildings or defenses to preview the effect, then left-click to apply it. **Repair** changes the pointer to a wrench until the next click. It clears even on empty ground. Right-click or press **Esc** to cancel. Hold **Shift** with **Sell** or **Power** to keep those tools active for further targets.

| Tool | Effect |
|---|---|
| **Repair** | Restores up to 100 HP per second at one credit per two HP. Work pauses if credits run out and ends at full health. A wrench marks the building while repairs are enabled. Apply Repair again to stop early. |
| **Sell** | Immediately removes the structure and returns half its construction price at full health, less if damaged. Orders move to surviving lines. Selling the last line refunds its pending orders. You cannot sell your last completed HQ or your last building that counts toward victory. |
| **Power** | Switches a power consumer off or back on. Switching off frees its power demand and suspends its function. A Factory passes work to the remaining lines, a defense stops firing and a Refinery stops accepting deliveries. Repairs can still proceed. |

Click a damaged unit with the wrench to seek appropriate help. Vehicles use a reachable powered Repair pad or allied Garage. Infantry bots can visit the Garage, human infantry can visit a Hospital and ships can use a Dry Dock. An available Medic, Engineer or Repair truck can assist a compatible casualty in the field. A Harvester sent for service waits for a new mining order afterward.

For example, if you lose a Power plant, turn off an idle Factory to free 30 power. Switch it back on after replacing the plant.

### Rally points

1. Select an owned production building. You can set its destination during construction or while a queue is running.
2. **Right-click** a clear position in the world or on the minimap. The pale blue flag and dashed line appear while you have that building selected. The line shows the destination. Units follow a navigable route around obstacles.
3. Right-click a new position to move the flag. Press **B** or right-click the selected building itself to remove it. An invalid destination leaves the previous flag in place.

| Producer | Valid rally point | Behavior |
|---|---|---|
| Barracks and Factory | Open land | Troops and vehicles gather near the flag. A Factory needs a common destination reachable by both land and hover chassis. |
| Refinery | Open land, including mineral fields | Set the flag before the included Harvester leaves. The flag disappears at launch. The truck visits that point before mining. Purchased trucks use the Factory flag. |
| Shipyard | Navigable water at least 12 m from the launch point | Vessels leave the slip and gather offshore. |
| Helipad | Land or water | Aircraft fly to the point. Rescue Carriers stay in reserve for emergencies. |

Every line uses its own destination at launch, even for an order transferred from another building. Changing a flag leaves deployed units alone. A direct order overrides their trip. Capture clears the former owner's flag. If later construction cuts off the route, a red marker signals a failed dispatch. Set a reachable point for future launches.

![Two successive Factory orders arriving on Pier 07](../preview/RallyArrival.png)

## Fixed defenses

Completed weapons automatically engage the nearest eligible enemy unit within range and line of sight. If no such unit is visible, they attack enemy buildings in reach. A blocked target does not prevent fire on a different exposed target. The Missile battery, Rotary battery, Flak battery and Laser tower can hit air, land and sea targets.

**Protect a column from aircraft.** Standard and Union can garrison Rocketeers or send them with the column. Caravan Grenadiers cannot hit aircraft. All factions can use rocket vehicles, naval escorts or aircraft with a gun or laser. The Brawler, Flanker and Marksman fire only their roof rockets at aircraft. Switching to a howitzer or jammer removes that protection. Infantry bots, deck cannons and bombers cannot hit aircraft.

Select a gun or start placing one to see its firing radius. Your color shows normal operation, pale blue shows the potential range of an unpowered gun and red marks an invalid placement. The circle includes the powered Radar bonus. Cover can still block a shot. The table gives base ranges and full-power reload times.

| Defense | Cost | Power | Time | HP | Range | Fire control |
|---|---:|---:|---:|---:|---:|---|
| Machine gun turret | 140 | −10 | 6 s | 1,350 | 46 m | Fires every eight ticks. Deals 30 damage to infantry and 14 to other units. Covers a narrow approach efficiently. |
| Cannon | 230 | −15 | 9 s | 1,750 | 63 m | Hits ground targets for 180 every 1.33 s. Pair with your faction's air defense. |
| Missile battery | 310 | −20 | 11 s | 1,500 | 92 m | Standard, requires Radar. A guided missile follows its target and deals 390 damage to aircraft or 210 to surface targets. Fires every 2.17 s. |
| Laser tower | 395 | −35 | 13 s | 1,700 | 84 m | Standard, requires a Signal station. Each beam hits for 100 damage every 0.7 s. |
| Counter-battery station | 275 | −20 | 10 s | 1,550 | 320 m | All factions. Requires Radar. Passive detection only, occupies one cell. |
| Rotary battery | 340 | −20 | 11 s | 2,100 | 82 m | Union, requires Radar. Twin six-barrel guns fire every 0.1 s with 95% accuracy. A hit deals 22 to aircraft or 13 to surface targets. |
| Flak battery | 145 | −10 | 7 s | 1,150 | 86 m | Caravan. Fires every 2 s with 70% accuracy. A hit deals 210 to aircraft or 130 to surface targets. |
| Bunker | 260 | 0 | 10 s | 4,200 | Crew | Standard. Concrete emplacement for five infantry. |
| Steel bunker | 390 | 0 | 15 s | 6,300 | Crew | Union. A reinforced steel frame protects five infantry. |
| Sandbag bunker | 130 | 0 | 5 s | 2,100 | Crew | Caravan. Sandbag firing position for five infantry. |
| Field bunker | Included with truck | 0 | Immediate | 2,600 | Crew | All factions. Holds five infantry. Deploy a Bunker truck on open land. |
| Wall | 36 | 0 | 3 s | 1,800 | — | Standard and Union. Blocks vehicles and low shots. Takes 15% damage from machine guns and full cannon damage. |
| Wire wall | 18 | 0 | 2 s | 900 | — | Caravan. A lighter barrier topped with braided barbed wire. The solid lower 2.6 m stops shots. Elevated fire can pass through the coils. |
| Flame turret | 190 | −15 | 8 s | 1,450 | 32 m | Emits a jet every 0.25 s. Each hit deals 80 to infantry and 39 to other targets. The widening stream deals 42 damage to other exposed infantry and 17 to other exposed vehicles. |

**Coastal defense.** As Standard, place a Missile battery where it has a clear shot across the water. It can return fire even when a Corvette with Radar attacks from its maximum range of 86 m. Your own powered Radar extends the battery's reach to 100 m.

![Flame weapons in action in Jungle Ruins](../preview/Flames.png)

### Wall placement

Choose **Defense → Wall** or **Wire wall** for Caravan. Click one valid cell or click an existing owned segment to set an anchor. Move along a row or column. A translucent line shows up to seven new segments. A full seven-cell extension costs 252 credits for Standard or Union and 126 for Caravan. Green means the whole order is legal. A blocked cell turns red and the rest of a rejected line turns pale blue. Click to place all segments together, then continue from the new end or turn a corner. An unfinished anchor only allows new cells within normal construction range. Finish the anchor before extending beyond that range. Each cell still needs vision. **Esc** or right-click ends placement.

Each cell takes damage independently. The top section drops as health falls below 66% and again below 33%. A destroyed cell becomes a vehicle-width opening. Walls cannot extend the construction radius of other buildings or scout through fog.

## Units

With armed units selected, a red reticle marks enemy units or structures you can order them to attack. Right-click to pursue the target. An order can require movement before the first shot. The reticle also appears over enemies shown on the minimap. Only units with a suitable weapon accept the order. For example, a Flame tank cannot attack a Warden. The range shown when hovering over a single selected gun unit includes the active Radar bonus. The tables below list base ranges.

Select a production building to open its tab, or click an icon in the row below Repair, Sell and Power. Hover to identify a tab and its producers. The first three icons open Base, Defense and Designs.

The four unit icons light up as soon as a completed, enabled building you own can produce at least one of their units. A Factory unlocks Vehicles and builds every purchased Harvester. Losing or disabling the last suitable producer dims the icon. You can still open the tab and inspect the locked cards. A red price means you need more credits to place an order.

| Tab | Production building | Available units |
|---|---|---|
| [Infantry](#infantry) | Barracks | Four human roles and one faction-specific combat bot. |
| [Vehicles](#vehicles) | Factory | Tanks, walkers, Harvesters and other support vehicles. |
| [Naval](#naval) | Shipyard | Gunboat, faction escort, Submarine and Landing craft. |
| [Air](#air) | Helipad | Warden or Rotorcraft, Bomber, Dropship and Carrier. |

Order saved blueprints from **Designs**. Each tab has room for **50 orders** across all cards and production buildings, including active and paused orders. All pages of Designs share one limit. Hover over the tab to see the total. The number on each card counts matching orders. A thin strip shows progress on the most advanced matching unit.

Completed production buildings work in parallel. When a new line opens, it takes work from busier lines automatically. If a line is disabled, sold, destroyed or captured, surviving lines take over and preserve progress. If all lines are disabled, the orders wait. Selling your last line refunds its remaining orders. Destruction or capture of the last line loses them.

| Input on a purchase card | Result |
|---|---|
| Left-click | Order one. |
| Right-click | Cancel the newest matching order and refund its purchase price. See [legacy saves](archive.md) for older Flankers. |
| Ctrl + left-click | Add up to five, limited by available credits and remaining slots. |
| Ctrl + right-click | Cancel up to five matching orders. |

At 48 orders, Ctrl + left-click adds at most two more. If a card has three orders, Ctrl + right-click cancels just those three. A blueprint edited or removed during production leaves a temporary card on Designs so its existing orders can still be canceled.

### Infantry

| Unit | Producer | Cost | Time | HP | Speed | Range | Employment |
|---|---|---:|---:|---:|---:|---:|---|
| Rifleman | Barracks | 35 | 3 s | 410 | 10 m/s | 36 m | Deals 9 damage every 0.2 s (45 DPS). A low-cost drill guard. |
| Rocketeer | Barracks | 60 | 4 s | 570 | 9 m/s | 58 m | Standard and Union. Fires a 108-damage rocket every 1.5 s (72 DPS). The only infantry unit that can shoot down aircraft. |
| Grenadier | Barracks | 40 | 3 s | 450 | 10 m/s | 50 m | Caravan. Throws an arcing grenade every 2 s. Tall buildings and cliffs can block the arc. The blast hits surface targets for up to 125 damage within 10 m. |
| Engineer | Barracks | 60 | 5 s | 510 | 10 m/s | — | Repairs bots and vehicles at 35 HP/s. Restores a building in 3 s or captures it in 5 s. |
| Medic | Barracks | 55 | 4 s | 470 | 10 m/s | — | Heals one other human soldier at 48 HP/s within 7.8 m. |
| Gunner bot | Barracks | 85 | 6 s | 900 | 7 m/s | 55 m | Union. Sustained machine gun fire deals 22 damage every 0.25 s (88 DPS). Use its armor to screen other troops. |
| Flame bot | Barracks | 90 | 6 s | 810 | 9 m/s | 24 m | Caravan. Sprays a cone every 0.4 s. The primary hit deals 80 damage to infantry (200 DPS) or 39 to other targets (97.5 DPS). Other exposed units in the stream take 42 or 17 damage per hit respectively. |
| Laser bot | Barracks | 110 | 7 s | 880 | 8 m/s | 62 m | Standard. Deals 52 damage every 0.6 s (86.7 DPS). Fire down an open lane from behind a tank. |

Damage per second (DPS) assumes continuous fire with no veteran bonuses or wall resistance. For 120 credits, two Standard or Union Rocketeers have 1,140 HP between them and deal 144 DPS at up to 58 m. A Brawler at the same price has 1,500 HP and deals 114.8 DPS against ground units within 40 m. Keep the Rocketeers apart to limit splash damage. Losing one halves their firepower.

### Vehicles

| Unit | Producer | Cost | Time | HP | Speed | Range | Employment |
|---|---|---:|---:|---:|---:|---:|---|
| Kestrel | Factory | 210 | 14 s | 870 | 22 m/s | 107 m | Standard scout. Requires a Signal station. Marks one target for allied artillery, including an enemy-occupied house. Twin rotary guns reach 40 m. |
| Rampart | Factory | 480 | 32 s | 3,100 | 7.02 m/s | 103 m | Union walker. Requires a Walker forge. **R** increases range to 135 m after 2.5 seconds and reduces incoming weapon damage. |
| Wayfarer | Factory | 330 | 22 s | 1,950 | 12.48 m/s | 40 m | Caravan workshop. Requires a Reclamation yard. **R** deploys the crane for automatic repairs and salvage. |
| Line tank | Factory | 130 | 8 s | 1,250 | 14 m/s | 54 m | Tracked direct-fire cannon. Deals 100 damage every 65 ticks (about 1.08 s). Union has 1,400 HP and 12.5 m/s. Caravan has 1,125 HP and 16 m/s. |
| Brawler | Factory | 120 | 8 s | 1,500 | 8.5 m/s | 40 m | Heavy legs, twin rotary guns and rockets. Lead a push or hold a drill under fire. |
| Flanker | Factory | 115 | 6 s | 1,000 | 15 m/s | 48 m | Tracks, left laser, right rotary gun and rockets. Intercept trucks or take an open flank. The same loadout costs 115 in the Workshop. |
| Marksman | Factory | 140 | 9 s | 1,150 | 11 m/s | 69 m | Light legs, twin lasers and rockets. Support a slower front line from an open lane. |
| Crucible | Factory | 350 | 19 s | 2,050 | 10 m/s | 83 m | Union only. Requires a Walker forge and Radar. Mortar every 5 s. Up to 165 damage within 12 m and six 32-damage heat pulses on land. |
| Tempest | Factory | 275 | 14 s | 1,280 | 17 m/s | 57 m | Caravan only. Requires a Reclamation yard. Fires every 5 s. Deals 65 damage to one machine, including aircraft and infantry bots. Two seconds of paralysis followed by two seconds of immunity. |
| Resonator | Factory | 320 | 18 s | 1,800 | 11 m/s | 68 m | Standard only. Requires a Signal station. Fires every 3 s. A widening wave deals 210, 145 and 95 damage in contact order. A targeted structure takes 60%. No anti-air fire. |
| Flame tank | Factory | 160 | 10 s | 1,550 | 13 m/s | 30 m | Armored tracked chassis. Uses the Flame turret’s damage and firing interval. Secondary hits deal 42 to infantry and 17 to other vehicles. |
| Artillery | Factory | 170 | 11 s | 1,000 | 15 m/s | 94 m | Tracks, twin rotary guns and a howitzer. Fire over cover at a stationary position. Side guns reach 40 m, or 48 m with Radar. |
| Bastion | Factory | 480 | 23 s | 3,450 | 13 m/s | 64 m | Standard tracked siege vehicle. Requires Radar and Technology center. Deployed reach is 34–145 m. |
| Atlas launcher | Factory | 520 | 26 s | 3,300 | 10 m/s | 45–185 m | Union. Requires Radar and Technology center. Fires a vertical missile from deployed supports. |
| Listener | Factory | 160 | 8 s | 930 | 17 m/s | — | Standard and Union. Requires Radar. Deploy to locate artillery launches within 320 m. |
| Surveyor | Factory | 175 | 9 s | 1,050 | 17 m/s | — | Caravan. Requires Radar. Deploy for 265 m of shared vision and fire control for your Striders. Unarmed. |
| Strider | Factory | 430 | 24 s | 3,100 | 7 m/s | 94 m | Heavy assault walker. Requires Radar and Technology center. A deployed Caravan Surveyor extends its owner’s Strider howitzers to 140 m with up to 324 damage every 4 s. Extra dishes do not stack. A howitzer covers the approach and two 69 m lasers each deal 38 damage every 25 ticks. Protect it from flanking attacks. |
| Harvester | Factory | 180 | 9 s | 1,400 | 12 m/s | — | Unarmed mineral carrier. Escort it when the nearest field is across a firing lane. |
| Repair truck | Factory | 150 | 8 s | 950 | 17 m/s | — | Wheeled mobile crane. Repairs one bot or vehicle at 110 HP/s. |
| APC | Factory | 145 | 9 s | 1,650 | 17 m/s | — | Armored tracked infantry transport with 6 seats. |
| Minelayer | Factory | 195 | 11 s | 1,350 | 12 m/s | — | Tracked mine dispenser. Press **N** at the desired location. |
| Bunker truck | Factory | 230 | 12 s | 1,750 | 10 m/s | — | Unarmed wheeled vehicle. Click the selected truck again or press **J** to deploy a permanent five-seat Field bunker. |
| HQ crawler | Factory | 1,050 | 28 s | 4,200 | 5 m/s | — | Deploys a completed Headquarters outside normal building range. |

### Naval

| Unit | Producer | Cost | Time | HP | Speed | Range | Employment |
|---|---|---:|---:|---:|---:|---:|---|
| Gunboat | Shipyard | 160 | 9 s | 1,100 | 17 m/s | 58 m | Water only. Its stabilized twin gun deals 83 damage every 0.75 s. Cover a landing or shell coastal structures. Cannot capture drills. |
| Corvette | Shipyard | 300 | 16 s | 1,850 | 13 m/s | 78 m | Standard heavy deck with missiles. Requires Radar. Deals 178 damage every 1.5 s against ships, aircraft or shore targets. |
| Gatling boat | Shipyard | 320 | 16 s | 1,850 | 13 m/s | 72 m | Union heavy deck. Requires Radar. Twin six-barrel guns use the Rotary battery's damage, accuracy and firing interval. |
| Flak boat | Shipyard | 175 | 10 s | 1,100 | 17 m/s | 78 m | Caravan light deck. Fires once per second with 70% accuracy for 210 damage to aircraft or 175 to surface targets. |
| Submarine | Shipyard | 285 | 16 s | 1,200 | 21 m/s | 72 m | Fires a missile for 176 damage every 1.5 s. Sonar reaches 120 m. |
| Landing craft | Shipyard | 200 | 12 s | 1,950 | 16 m/s | — | Water-only infantry transport with 12 seats. |

### Air

| Unit | Producer | Cost | Time | HP | Speed | Range | Employment |
|---|---|---:|---:|---:|---:|---:|---|
| Warden | Helipad | 310 | 9 s | 670 | 23 m/s | 50 m | Standard and Union light gunship. The rotary gun deals 9 damage every eight ticks. Scout behind enemy lines or escort a Bomber. |
| Rotorcraft | Helipad | 310 | 9 s | 670 | 23 m/s | 50 m | Caravan helicopter with a main rotor and tail rotor. Same rotary gun and performance as the Warden. |
| Bomber | Helipad | 600 | 16 s | 1,060 | 18 m/s | 13 m | Heavy airframe with three bombs. Requires Radar and Technology center. Targets ground and water, then returns to rearm. |
| Dropship | Helipad | 460 | 14 s | 1,040 | 29 m/s | — | Tandem-rotor transport helicopter with 8 seats. |
| Carrier | Helipad | 520 | 15 s | 750 | 62 m/s | — | Automatic recovery aircraft. Buying one also requires a completed, enabled Repair pad. |

## Combat experience

Stars appear beside the health bar. Hover over a fighting unit for its next threshold. Shots, blasts and mines count the HP removed from enemy units, buildings and enemy-held posts. Excess damage beyond a kill earns nothing. Simultaneous hits share credit proportionally. Damage to friendly forces, neutral buildings and scenery earns nothing.

| Total enemy HP removed | Stars | Maximum HP and weapon damage | Line tank HP / damage per shot |
|---:|---:|---:|---:|
| 0 | 0 | Base | 1,250 / 100 |
| 2,000 | 1 | +10% | 1,375 / 110 |
| 6,000 | 2 | +20% | 1,500 / 120 |
| 12,000 | 3, Veteran | +30% | 1,625 / 130 |

Promotion preserves the current health percentage. Repair, lifting, boarding and a compatible refit preserve experience. Bonuses do not change range, movement speed or reload time.

## Forward operations

**Medic.** An idle Medic treats the nearby human soldier with the lowest percentage of health. It stays put if that patient leaves. To have a Medic follow a wounded soldier until treatment finishes, select the Medic and right-click the patient. For a damaged bot, give the same order to an Engineer or a Repair truck.

**Minelayer.** **N** or **Lay mine** places a mine under each ready vehicle. A pale blue ring marks a fresh charge. It arms after two seconds, reloads in six seconds and needs 8 m of separation from allied mines. Friendly troops pass safely. Enemy ground units trigger the mine. Aircraft, hovercraft and ships pass over it. The blast deals up to 900 damage, tapering to zero at 13 m. Cover blocks the blast. The mine retains its layer's firepower at planting. Mines remain hidden from enemies and stay armed after losing the vehicle.

**HQ crawler.** Escort the slow tracked machine to a clear, visible 3 × 3 plot. Select it alone to check the footprint, or point to **Deploy HQ**. Clear nearby troops if the grid is red. Press **J** or click the button to convert the first selected crawler. The Factory price includes the whole Headquarters. It immediately supplies 20 power and allows nearby construction. Damage carries over, so repair a battered crawler first. A traveling crawler cannot keep a defeated commander in play.

| [Minelayer and fresh charge](../preview/Minelayer.png) | [HQ deployment grid](../preview/Crawler.png) | [Completed second Headquarters](../preview/ForwardHQ.png) |
|---|---|---|
| ![Charge and reload indicator](../preview/Minelayer.png) | ![Clear site on the road](../preview/Crawler.png) | ![The new headquarters supplies power](../preview/ForwardHQ.png) |

## Recovery flights and repair queues

The first completed **Repair pad** brings one free Carrier. Each additional pad adds one. Idle Carriers stay in reserve outside the playable map. They fly automatically and cannot be selected as part of the army. Point to a pad to check its queue and the available and total Carrier counts.

A powered pad can dispatch an aircraft when a ground or hover vehicle falls to **30% health or less**. The most badly damaged eligible vehicle gets priority. The Carrier flies in from the boundary, picks up the vehicle and carries it under the lift frame. It prefers a pad with no other reservations, including refits. With all pads occupied, loaded aircraft wait overhead and can divert when another bay becomes available. A Harvester keeps its cargo and resumes its previous mining order once clear of the pad or after an emergency drop. A stopped Harvester stays idle. An APC keeps its passengers.

Avoid anti-air batteries, Laser towers, naval escorts, rockets and armed aircraft. Losing an aircraft destroys its load. A powered pad can restore one missing Carrier every **30 seconds**, up to the number of completed pads. With two pads and four Carriers, losing two aircraft leaves two and triggers no free replacements. Losing a third restores one after the delay. Buy extra Carriers from **Air** after building a Helipad. Losing the last pad during a flight causes the aircraft to attempt an emergency drop on passable terrain.

Select one or several damaged vehicles and **right-click your completed Repair pad**. Vehicles approach the apron, enter one at a time, heal and leave the bay. A repaired vehicle parks nearby. Click another destination or press **B** to leave the queue. Hover vehicles approach as ground traffic. Ships need water near the pad and aircraft stay alongside it. Loss of power suspends service. Allied Garages provide local vehicle repairs.

## Troop transports

All infantry types can ride in an APC, Dropship or Landing craft. Each soldier or bot takes one seat. Select the troops and right-click one of your transports. The nearest troops take the available seats. Troops walk to the vehicle before boarding. If a Dropship crosses inaccessible terrain, troops keep their seat reservations for up to five seconds while looking for a new approach. Their health and identities survive the trip. Passengers cannot fire, capture, provide vision or take separate orders during the journey.

Select a loaded vehicle and press **U** or click **Unload**. An APC needs a clear path beside it, a Dropship needs open land underneath or nearby, and a Landing craft needs an accessible beach within 22 m. Troops without a legal landing spot stay aboard. Move the transport and try again. A transport destroyed with passengers aboard loses the entire load.

## Submarine contacts

A submerged Submarine can see an enemy submarine within its 120 m sonar range. Allies share contacts. Radar and a captured drill alone cannot reveal a silent hull. Firing exposes the boat as a surface target to enemies with sight for **2.5 seconds**. Each shot restarts the timer. When it dives again, ordinary units lose the target unless a friendly Submarine maintains contact. Submarines cannot engage aircraft.

## Bastion siege mode

As Standard, select one or more Bastions and press **R** or click **Siege mode**. Deploying the supports takes 2.5 seconds. The mobile cannon deals 162 damage every 1.3 seconds. The stationary howitzer fires a 490-damage shell every 3 seconds. Deployed Bastions cannot fire inside 34 m. A working Radar adds 8 m to the outer reach in either mode. Neither mode attacks aircraft. Press **R** again to pack up or send a move order. Packing takes 2.5 seconds and the tank cannot fire while changing modes.

## Counter-battery detection

Every faction can place a **Counter-battery station** from Defense after building a Radar. Keep it powered. Standard and Foundry Union can also order a **Listener** at the Factory. Press **R** to raise its antenna. Caravan uses its existing Surveyor for the same job. The Listener has no weapon or long-range scouting dish.

A detector listens for heavy launches within 320 m. Howitzers, mortars, the Atlas launcher and the deployed Bastion leave a marker at the firing position for five seconds. Grenades and aircraft bombs do not trigger it. A marker records one shot. It does not expose the unit under fog, follow a retreating launcher or order return fire. Move after firing or jam the detector or launch site.

## Atlas launcher and Surveyor

**Foundry Union.** Select an Atlas launcher and press **R** or click **Deploy launcher** to extend the stabilizers and raise the missile. A direct attack order also deploys it once the target is in range. The launcher takes 2.5 seconds to set up and cannot fire while moving. Targets must be 45–185 m away, or up to 193 m with powered Radar. Each missile deals up to 800 damage in a 22 m radius. A new missile is ready eight seconds after launch. Cover the launcher against aircraft and units inside its minimum range.

**Caravan.** Press **R** or click **Deploy radar** to unfold the Surveyor's dish. It takes 2.5 seconds and increases shared sight from 110 to 265 m. This reveals terrain for your allies while the Surveyor remains deployed. Enemy jamming still masks distant contacts. Your deployed Surveyor also extends the range of your Strider howitzers from 94 to 140 m. Allies share the sight bonus only.

Press **R** again or give a move order to pack either vehicle. Allow 2.5 seconds to pack up from full deployment.

## Engineers and field service

Watch for [blackened armor, smoke and intermittent sparks](../preview/Damage.png) when a vehicle drops below half health. Heavier damage produces darker smoke and occasional flames. Repairs to half health or above clear these signs.

Select an Engineer or a Repair truck and right-click one of your damaged bots or vehicles. The helper moves into reach and follows a moving target. Both helpers survive the job. Boats need to come close enough to shore for a land crew. Aircraft can use a powered Repair pad. Mobile repairs work through a power deficit.

An Engineer can also enter a completed building. Right-click one of your damaged structures to restore it to full health, or a hostile one to take ownership. The Engineer must remain alive and in reach for the entire progress bar. Moving, stopping or losing the Engineer interrupts the job. Successful entry consumes the Engineer. Taking a commander's last building eliminates that commander. In a mixed group, Shift + right-click on the target forces armed units to attack instead.

### Garrison a house or bunker

Select infantry and **right-click** in the main view to enter a vacant house, an occupied house you control or your completed bunker. Both human troops and infantry bots can enter. The nearest troops take the available seats. A roof flag shows the owner and the seat count. Houses hold 4–10 troops depending on their floor count and footprint. The garrison has 110 m sight, shares it with allies and keeps its usual weapon ranges and target restrictions. Enemies must destroy the occupied structure to force the defenders out.

To move a mixed group past a vacant or friendly shelter, right-click its location on the minimap. A normal right-click with vehicles alone never orders demolition of a vacant house. A visible facade lets your forces identify and fire on a hostile garrison even if the center is jammed.

Select the shelter and press **U** or use **Evacuate**. A right-click on open ground orders the squad to leave and move there. A house becomes neutral when vacated. A bunker stays yours. Clear its exits before evacuating and empty it before selling. Use the repair wrench on a friendly bunker, or select only Engineers and right-click the damaged bunker to spend one Engineer on repairs. A mixed infantry squad enters if there are seats. At full capacity, its Engineer can still repair the bunker. Engineers cannot take over an occupied enemy bunker.

The **Bunker truck** leaves the Factory as a vehicle. Move it to a clear 1 × 1 land cell. Select just the truck, point at it and click again with either mouse button when the bunker cursor appears. Red indicates a blocked site. You can also press **J**. It keeps its remaining health percentage and permanently deploys a Field bunker. The Bunker, Steel bunker and Sandbag bunker on **Defense** also take one cell. Each of the four variants holds five troops and relies on its occupants for firepower. See [city combat](city.md#hold-a-building).

### Forward service sites

Hold a neutral site for five uncontested seconds. A **Garage** services ground vehicles, hovercraft and infantry bots. A **Hospital** treats human infantry. Look for a **Dry Dock** on selected coasts to repair ships and submarines. Ground units and hovercraft can capture all three. Ships can also claim a dock.

All 19 maps have a Garage and a Hospital. The five newest sectors all have a dock. Red Canyon, Polar Station, Wind Cape, Autumn Frontier, Knife Pass and Fern Basin have no shared dock.

| Service | Capture radius | Service radius |
|---|---:|---:|
| Garage | 30 m | 36 m |
| Hospital | 30 m | 36 m |
| Dry Dock | 42 m | 48 m |

Stop within range. Each site restores 70 HP per second to one stationary allied unit, starting with the lowest percentage of health. Service is free and stops during a contest. A captured site grants 76 m of shared sight. None can refit equipment. Each has 1,400 HP. Press **T** and click a neutral or hostile site to destroy it permanently.

### Opening a crossing

Select an Engineer and right-click either end of a broken road bridge. The Engineer can work from the near bank. Allow **eight uninterrupted seconds** to open the direct route across the drainage cut. An enemy ground unit near either approach or a hit on the Engineer interrupts work. Guard both ends until the crossing opens. The Engineer survives a successful job. The restored approaches share 720 HP. Destroy the span to close the route until the next repair.

Use **T** and click a neutral or enemy building to order demolition. A collapsing garrison scatters its occupants and costs each 15% of current health. Shells and bombs can damage buildings near an impact. Buildings show two damage stages before collapse. The wreckage becomes traversable after the final collapse.

### Refitting weapons

1. Save a **Combat** plan with the same drive and hull as a Brawler, Flanker, Marksman, Artillery vehicle or custom combat vehicle. Change at least one weapon or the roof module. Keep any required technology available.
2. Select that single vehicle and Ctrl + right-click a completed Repair pad. Alternatively, open **Designs** and select **Refit** to use an available pad automatically.
3. Pick a compatible saved design. In refit mode the card shows the conversion price. The vehicle travels to the pad, waits its turn and spends **six seconds** fitting the new equipment. It keeps its identity, command groups, chassis speed and health.

A field refit starts within 18 m of a stationary Caravan Repair truck. The truck reserves the job and tolerates separation up to 21 m during the refit. Moving the truck cancels the job.

The price is 20 credits for labor plus the cost of each changed mount. A rotary gun costs 10, a laser 25, rockets 30, a howitzer 65 and a jammer 100. A Target designator costs 65, a Heavy mortar 145 and a Recovery crane 115. For example, replacing one rotary gun with a laser costs 45 credits. Losing power or a technology pauses work. While a prerequisite is missing, other vehicles can use the bay. A repair already in progress finishes before the refit resumes. **B** cancels the refit and refunds the payment. Losing the pad also refunds the job if the vehicle survives. A refit preserves existing damage. Order repairs separately.

## Terrain and speed

[Weather by sector](weather.md) explains when snow accumulates, meltwater spreads and roads dry out. Wind carries loose debris and moves cloud shadows across the map.

The speed column gives each chassis rating. Multiply it by the surface factor under the vehicle. Select a single vehicle and hover over its portrait to read the current percentage. A faster road route can be worth a detour around mud.

| Surface | Wheels | Tracks | Legs | Hover |
|---|---:|---:|---:|---:|
| Asphalt | 125% | 100% | 100% | 98% |
| Soil | 88% | 114% | 100% | 95% |
| Mud | 38% | 105% | 100% | 104% |
| Sand | 70% | 97% | 96% | 106% |
| Settled snow | 53% | 82% | 95% | 102% |
| Exposed ice | 42% | 76% | 93% | 108% |
| Rubble | 45% | 79% | 104% | 67% |
| Slope | 52% | 74% | 98% | 64% |
| Loose rock | 38% | 71% | 100% | 77% |
| Shallows | Blocked | 45% | 78% | 108% |
| Open water | Blocked | Blocked | Blocked | 108% |

The wading limit is the horizontal distance from shore. Tracks and Half-tracks can enter the first 5 m, legs including Scout and Siege legs the first 10 m. Pier 07, Industrial Wasteland, Flooded District and Concrete Jungle have hard quays. Use hovercraft there. Only walkers can take the steepest surveyed hillside shortcuts. Solid cliffs block all ground chassis. A mixed order to a shoal leaves vehicles that cannot enter on their current orders.

On Icebreaker, exposed ice replaces ordinary ground off road when snow cover drops below 60%. Infantry walk at 88% in mud, on ice or in settled snow and at full pace on other accessible ground. Ships and aircraft keep their rated speeds. Sand applies off road on Sahara and Giza Plateau. Rubble slows traffic after demolition. Paved roads retain their grip.

Wheels leave tire marks, tracked vehicles leave wide tread impressions and walkers and infantry leave individual footprints. The marks are deepest in mud and fade faster on roads. They are visible only on ground currently in sight.

Damaged apartment blocks, broken viaduct approaches, rock outcrops and shipping containers occupy solid plots. Use the streets between them for movement and the corners for cover. Destroy a block or have an Engineer restore a viaduct to create a shortcut. Howitzers can arc over low obstacles, but a building tall enough to intercept the shell will detonate it early.

## Coastal operations

The seventeen full-size sectors have a navigable coast connecting the coastal bases. The compact sectors cover only part of the parent shoreline. An inland player can reach the shore by capturing the coastal drill or extending their construction radius. The shoreline is on the **east** of Pier 07, Polar Station, Jungle Ruins, Autumn Frontier, Flooded District, Archipelago, Blossom Pass, Icebreaker and Pripyat. It is on the **west** of Red Canyon, Wind Cape, Sahara, Industrial Wasteland, Concrete Jungle, Breadbasket, Giza Plateau and Timberland. Watch for inlets extending inland on both sides of the map center. The minimap rotates with the camera. The white outline marks the camera footprint and clicks outside the diamond have no effect. Blue water, pale shallows and triangular vessel markers help you plot an approach.

**Build a port.** Choose **Base → Shipyard**. Green icons suggest valid sites near your completed structures. The camera brings a site into view if needed. The yard faces the water automatically. Its center must be within 5.1 m of the bank. Both ends of the landward platform must be dry and both ends of the slip must reach water. A site still needs the ordinary 54 m build radius, room for its 20 × 20 m footprint and a clear launch point 17 m in front of its center. The shipyard and the arrow turn together as you move the preview.

**Launch.** Choose a vessel under **Naval** or order a saved ship from **Designs**. A blocked exit holds the paid vessel at 100% and pauses the next job in that yard. Move the obstruction away or destroy a blockading enemy. The vessel launches automatically and tries to clear the slip. Set a [rally point](#rally-points) offshore to keep the launch channel clear.

**Command a fleet.** Right-click water to sail, or use Shift + right-click to engage on the way. The foredeck gun tracks its target independently as the hull turns and rolls. The rotating scanner is part of the ship model. Build a Radar on land for the range and minimap bonuses. A Gunboat needs about 5.8 m of clearance around its center. It cannot sail across a strip of land even if both endpoints are in water. Right-click a hostile building or unit to seek a firing position. Terrain, structures, range and the shoreline can put a target out of reach. A boat cannot occupy a drill. Use hovercraft to take it and screen them with the boat.

**Cross the bank.** Select **Combat → Hover** in the Workshop, save the design and order it from a Factory. Both hulls and all weapons can cross. A hovercraft can take a shortcut over a peninsula, return to a Repair pad on land or cut across the water to the other bank. Buildings and solid cover still block it. Conventional ground vehicles cannot follow a water order. Aircraft fly over both surfaces.

![A Gunboat deployed at the edge of a Shipyard](../preview/Harbor.png)

## Workshop and blueprints

Press **F4** or click **Workshop** at the bottom of the sidebar. Select a single Brawler, Flanker, Marksman, Artillery vehicle, Harvester, custom combat vehicle, ship or aircraft first to copy its parts. The Strider is a dedicated assault model with its own chassis and weapons.

1. Choose **Combat**, **Harvester**, **Naval** or **Air**. Pick components and watch the price and statistics under the model. Drag the preview or press the left and right arrow keys to rotate it.
2. Enter a name, then save the design. **Enter** also saves. A missing building prevents production but still lets you plan ahead.
3. In **Designs**, click the picture to order a unit. Hover over the name below the picture and click **Edit** to change the plan. **Save as new** keeps the original too. Removing a design takes two clicks.

Existing units and queued jobs retain their original names and parts. Designs, settings and the selected interface language (**F6**) survive restarts in `%LOCALAPPDATA%\TitanCommand\blueprints.txt`. On macOS, the file is in `~/Library/Application Support/TitanCommand/blueprints.txt`. Older land and Harvester plans still load.

### Harvester plans

In the **Harvester** tab, choose any drive and hull. The drum and cargo bed occupy the weapon positions. Order these eight designs through **Designs** at a Factory. The **Vehicles → Harvester** card builds the light wheeled version. Cargo capacity stays at 220.

| Drive | Light cost | Light HP | Light speed | Light build time |
|---|---:|---:|---:|---:|
| Wheels | 180 | 1,400 | 12.0 m/s | 9 s |
| Tracks | 195 | 1,580 | 9.5 m/s | 10 s |
| Legs | 200 | 1,730 | 6.9 m/s | 11 s |
| Hover | 225 | 1,520 | 11.4 m/s | 12 s |

Heavy Harvesters cost 40 more, gain 400 HP and run at 82% of their light version’s speed. Build time is nine seconds plus one second per 15 credits above 180, rounded up.

![A light hover Harvester blueprint](../preview/Prospector.png)

### Combat plans

Four shared drives, two hulls, two choices per side weapon and three roof modules yield **96 common designs**. Each faction offers a fifth drive and fourth roof, for 160 options per commander and 288 distinct designs across all three. The two special parts can be used separately. A plan with parts from different factions is invalid. Only Standard can use Kestrel's Scout legs, only Union can use Rampart's Siege legs and only Caravan can use Wayfarer's Half-tracks. These rules also apply when refitting a vehicle. Stock vehicle cards have their own production prices and stats. The following rules apply to custom designs.

| Drive | Base cost | Light HP | Light speed | Best use |
|---|---:|---:|---:|---|
| Wheels | 80 | 820 | 19 m/s | Fast reconnaissance and inexpensive raids |
| Tracks | 95 | 1,000 | 15 m/s | Durable line vehicles |
| Legs | 100 | 1,150 | 11 m/s | Holding positions and absorbing fire |
| Hover | 125 | 940 | 18 m/s | Cross water, land behind a defensive line and capture a coastal drill |
| Scout legs | 145 | 870 | 22 m/s | Standard. Fast two-legged scout with 184 m sight. |
| Siege legs | 295 | 2,700 | 9 m/s | Union. Press **R** to anchor or pack up. |
| Half-tracks | 175 | 1,550 | 16 m/s | Caravan. Tracked traction with a faster, tougher chassis. |

- A **heavy hull** adds 40 credits and 400 HP, and multiplies speed by 0.78. A light hull keeps the drive's base values.
- Each **rotary gun** deals six damage every eight ticks. Each **laser** costs 20 extra and deals 20 damage every 25 ticks. Fitting zero, one or two lasers gives both side weapons a range of 40, 48 or 69 m respectively. A powered Radar adds 8 m. Range against buildings is measured to the nearest wall.
- **Rockets** fire four rounds of 31 damage every five seconds. A **howitzer** costs 65 extra and fires every six seconds at up to 94 m. Its longer reach leaves the side weapon ranges unchanged. A shell that hits terrain or a roof bursts there immediately. Surface splash does not hit aircraft overhead. Its blast deals up to 180 damage within an 18 m radius. Height and cover matter, so an airburst can miss ground units directly underneath.
- A roof **Jammer** adds 100 credits. It projects a 94 m blackout and leaves both side weapons available. A light tracked jammer with two rotary guns costs 195 credits and takes 13 seconds to build.
- Standard's **Target designator** adds 65 credits. Four steady turquoise corners mark a target within 107 m for allied artillery. The marker is silent and deals no damage. Allied artillery leads moving targets and gains 15% shell damage. Side weapons fire independently within their own range.
- Union's **Heavy mortar** adds 145 credits. It fires every four seconds, reaches 103 m and delivers up to 324 damage in an 18 m blast before modifiers.
- Caravan's **Recovery crane** adds 115 credits. Deploy to restore 36 HP every half second to one stationary allied vehicle within 36 m. Recover 12.5% of a ground vehicle's price when it is destroyed within 44 m, or 25% with a powered yard. Credits round down and respect storage.
- Custom land combat build time is total cost divided by 15, rounded up to whole seconds. A heavy tracked vehicle with one laser and a howitzer costs 220 credits, takes 15 seconds, has 1,400 HP and travels at 11.7 m/s.

![A ground combat design in the Workshop](../preview/Workshop.png)

### Naval plans

Choose a deck and one of three modules for your faction. A cannon or jammer fits any faction. The third option is Missiles for Standard, Gatling guns for Union or a Flak gun for Caravan. A light deck has **1,100 HP** and sails at **17 m/s**. A heavy deck has **1,850 HP** and sails at **13 m/s**. It always needs Radar. Both decks stay in water. Use a hovercraft for a landing and a ship to cover it.

| Deck | Module | Cost | Time | Range | Required in addition to Shipyard |
|---|---|---:|---:|---:|---|
| Light | Cannon (Gunboat) | 160 | 9 s | 58 m | — |
| Light | Missiles | 215 | 12 s | 78 m | Standard, Radar |
| Light | Gatling guns | 235 | 12 s | 72 m | Union, Radar |
| Light | Flak gun (Flak boat) | 175 | 10 s | 78 m | Caravan |
| Light | Jammer | 260 | 12 s | — | Radar and Technology center |
| Heavy | Cannon | 245 | 13 s | 58 m | Radar |
| Heavy | Missiles (Corvette) | 300 | 16 s | 78 m | Standard, Radar |
| Heavy | Gatling guns (Gatling boat) | 320 | 16 s | 72 m | Union, Radar |
| Heavy | Flak gun | 260 | 14 s | 78 m | Caravan, Radar |
| Heavy | Jammer | 345 | 16 s | — | Radar and Technology center |

The deck sets speed and endurance. A cannon delivers 83 damage every 0.75 s to surface targets. All three faction weapons also hit aircraft. Missiles deliver 178 damage every 1.5 s. Gatling guns fire every 0.1 s with 95% accuracy for 22 damage to aircraft or 13 to surface targets. Naval flak fires once per second with 70% accuracy for 210 or 175 damage respectively.

A jammer ship is unarmed. Keep it behind a gun line and within 94 m of ships you want to screen. The **Naval** tab offers the Gunboat and your faction's escort without requiring a saved design.

| Missile loadout | Jammer loadout |
|---|---|
| ![Heavy missile deck](../preview/Naval.png) | ![Unarmed jammer ship](../preview/Jammer.png) |

### Air plans

Build all aircraft at a Helipad. A light airframe has **670 HP** and flies at **23 m/s**. A heavy airframe has **1,060 HP** and flies at **18 m/s**. Standard and Union use four or six rotors. Caravan uses a helicopter design for these loadouts, including the Bomber. Prices and performance are identical across factions. Aircraft fly at 24 m above map datum and cannot hold a drill.

| Airframe | Weapon | Cost | Time | Range | Required in addition to Helipad |
|---|---|---:|---:|---:|---|
| Light | Rotary gun (Warden or Rotorcraft) | 310 | 9 s | 50 m | — |
| Light | Laser | 400 | 12 s | 66 m | Radar |
| Light | Bombs | 470 | 12 s | 13 m | Radar and Technology center |
| Heavy | Rotary gun | 440 | 13 s | 50 m | Radar and Technology center |
| Heavy | Laser | 530 | 16 s | 66 m | Radar and Technology center |
| Heavy | Bombs (Bomber) | 600 | 16 s | 13 m | Radar and Technology center |

The rotary gun deals 9 damage every eight ticks. The laser deals 32 damage every 0.4 s. Both can attack aircraft. Bombs hit ground and water targets only. Each aircraft carries three and can drop one every 19 ticks. A bomb falls for 0.52 s and deals up to 245 damage within 14 m. Aim at structures or a stalled column. Fast targets can drive clear.

After the last drop, the aircraft automatically flies to the nearest completed, enabled Helipad you own. It needs three seconds within 12 m to rearm. If no pad is available, restore one to bring the flight back. If its target still exists and is hostile, the aircraft revisits the last observed position and resumes tracking once the team has sight again. Give a new move or stop order to interrupt the sortie.

![A six-fan bomber in the Workshop](../preview/Air.png)

### Example blueprints

Try these combinations in the Workshop. The unlock column assumes the production building is already available. Where a Technology center is listed, keep Radar enabled too.

| Design | Parts | Cost | Unlock | Field use |
|---|---|---:|---|---|
| TC-1 | Heavy legs, one laser, one rotary gun, rockets | 160 | — | Hold a drill with 1,550 HP. |
| Skipper | Light hover, one laser, one rotary gun, howitzer | 210 | Radar | Attack from across an inlet. Move after each shot. |
| Signal | Heavy legs, two rotary guns, jammer | 240 | Technology center | Walk beside a Strider to screen it from distant scouts. |
| Quartz | Light hover Harvester | 225 | — | Cut across the water to a rich field. |
| Mistral | Heavy deck, missiles | 300 | Standard, Radar | Escort a hover column and cover its landing. |
| Galleon | Heavy deck, jammer | 345 | Technology center | Hide a shipyard or an exposed coastal drill. |
| Osprey | Heavy airframe, bombs | 600 | Technology center | Fly past walls to hit a Reactor. Keep a second Helipad ready. |

The simulation runs at 60 ticks per second. See [Simulation](simulation.md), the [balance tables](../src/battle.cpp), [sight rules](../src/vision.cpp), [mineral placement](../src/deployment.cpp) and [delivery rules](../src/logistics.cpp) for the implementation.
