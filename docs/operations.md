# Operations

## The convoy

Choose **Campaign** on the title screen or press **C**. Use the arrows beside the briefing to pick any operation. Press **Space** or give an order to begin. Each chapter starts with a fresh army and budget. A win advances your profile to the next chapter. Replaying a previous chapter keeps your furthest advance. The last chapter remains available after victory.

The counter below the drills shows the current objective. For a timed operation, keep every listed condition true for the entire interval. A ship or walker can serve anywhere on the battlefield. It must still be alive. A mobile radar must stay deployed. A production building must be complete, switched on and supported by enough power. Losing any requirement resets the timer. Destroying the opposing bases also wins. In operations 3, 5, 8 and 17 the headquarters decide elimination.

| Operation | Force and sector | Orders |
|---|---|---|
| 01 · The last shipment | Union, Pier 07 | Hold drill C for 45 seconds. |
| 02 · Black ice | Caravan, Polar Station at night | Hold any three drills for 60 seconds. |
| 03 · Break the siege | Union, Red Canyon | Destroy both enemy headquarters. |
| 04 · Dead air | Standard, Wind Cape | Power a Signal station and hold drill C for 60 seconds. |
| 05 · Evacuation | Standard, Concrete Jungle | Keep a headquarters standing for six minutes against two attackers. |
| 06 · The channel | Standard, Archipelago | Keep three Corvettes afloat and hold two drills for 45 seconds. |
| 07 · Crossfire | Standard, Jungle Ruins | Hold drills B and D together for 90 seconds. |
| 08 · After midnight | Standard, Flooded District | Destroy both headquarters in a night rainstorm. |
| 09 · Cold furnace | Union, Industrial Wasteland | Run a Walker forge and two factories for 60 seconds. |
| 10 · The iron road | Union, Autumn Frontier | Field four Ramparts and hold drill C for 45 seconds. |
| 11 · Whiteout | Union, Polar Station | Hold three drills in the snow for 60 seconds. |
| 12 · Seed money | Caravan, Breadbasket | Earn 6,000 credits. Spending does not reduce your progress. |
| 13 · Spare parts | Caravan, Sahara | Run a Reclamation yard and hold two drills for 75 seconds. |
| 14 · Night watch | Caravan, Flooded District | Deploy two Surveyors and hold drill C for 60 seconds. |
| 15 · The crossing | Caravan, Archipelago | Keep two Landing craft afloat and hold two drills for 60 seconds. |
| 16 · Closing ranks | Standard, Concrete Jungle | Hold four drills for 60 seconds. |
| 17 · The home port | Union, Pier 07 | Destroy the two garrisons' headquarters. |

**Next mission**, **Enter** or **Space** starts the following operation after victory. The final victory returns to the title. **Restart** retries the current mission. [Saves & replays](archive.md) preserves the actual forces and the objective counter. Launch a specific briefing with `--mission 1` through `--mission 17`.

![Archipelago campaign briefing](../preview/Campaign.png)

## Training

Choose **Training** or press **T** on the main menu. On Knife Pass the other side waits for your first base, production line and patrol. Follow the outlined controls. Click the objective to center the view and **Skip** to move past a step. Storage must have room for a delivery to pay out. Saving a usable ground design opens the Designs tab. Send tanks to drill B, garrison your riflemen, then return the marked tank to a repair pad. The instructor damages one tank for this exercise. Three riflemen approach once it is repaired. After the raid, click the final instruction to locate the opposing headquarters. The enemy can still defend its position.

## Reading the report

At the end of a battle, match the row color to the commander. **Built** counts construction completions, including individual wall sections. Starting buildings and captured properties do not count as new construction. **Kills** counts enemy unit kills credited to the side. **Lost** counts destroyed units. **Income** counts credits accepted into storage from ore deliveries, drills and wrecks salvaged by Caravan repair cranes. The opening balance, canceled orders and sales are excluded.

## Network play

Two to eight people can play on each of the seventeen full-size stock maps. Knife Pass supports two commanders and Fern Basin supports up to four. Computers can fill remaining places within those limits. Choose the [forecast](weather.md) and daylight in Skirmish before opening Network. Everyone needs the same build. Choose **Internet** for public or private rooms on a shared relay, or **LAN / IP** for direct play on a trusted network. The game leaves routers and firewall settings alone. Direct TCP is unencrypted.

### Set up a room

1. Open **Skirmish** or press **F2**. Choose a map, lighting and number of commanders. Click two circles to set starting positions. A plus marks a free position. Two occupied circles swap their commanders. Assign colors, factions and team letters independently. Set each potential computer player's difficulty and tactics.
2. Open **Network** or press **N**. Seat 01 belongs to the host. Initially the second seat is for a guest and the rest of the selected roster is computer controlled. Click an individual guest slot to cycle through **Human**, **AI** and **Closed**. Closed slots have no army. White rings on the map mark human positions.
3. The **2 humans**, **4 humans** or **8 humans** button reserves all places on this map for people. **Fill empty slots with AI** turns every closed slot into a computer while keeping human reservations. Return to **F2** to edit teams and colors. A legal network match needs at least two people and two opposing sides.
4. On **Internet**, choose **Host public** or **Host private**. On **LAN / IP**, choose **Host on LAN** or **Host by IP**. Guests fill the human slots in order. **Esc** cancels the wait. A departing guest frees their place until the match starts.

| Example | Setup on F2 | Seats on the network screen |
|---|---|---|
| Two friends against two computers | 2v2 | Keep 01 and 02 human and 03 and 04 AI |
| Three friends against five computers | Eight players, teams AAABBBBB | Keep 01–03 human and 04–08 AI |
| Two people on each team with four computers | 4v4 | Reserve 01, 02, 05 and 06 for people and set the rest to AI |
| Eight rivals | Eight players, teams ABCDEFGH | Click **8 humans** |

The match starts automatically once every human seat is taken and all clients confirm the roster. After the first guest connects, the host can start early. **Fill with AI** assigns the unclaimed reservations to computer commanders. **Start now** removes the unclaimed reservations and keeps the existing computers. This choice is disabled if everyone left would be on the same team. Removing slots can change starting positions.

A guest who disconnects while the room is still waiting frees one seat. If the connection fails during final confirmation, that start attempt ends. Players who launched from the setup screens return to **Network** or **Maps** with their local choices intact. The host can open the room again and the guests can rejoin.

![Two allies waiting for opponents on Pier 07. They can fill the other team with computers.](../preview/WaitingRoom.png)

### Internet rooms

Use the [relay setup guide](../relay/README.md) to start the service. In the absence of configuration the client uses `ws://127.0.0.1:38619/tc`, which only reaches a server on the same machine. For a service shared across networks, put its `wss://` URL on one line in `relay.txt` in the profile directory or in `assets/relay.txt` for the whole installation. A profile setting takes priority. Restart the game and check the address at the bottom of the Internet tab. The relay operator can see messages. Use a service you trust.

**Host public** makes a waiting room visible to others using the same server. **Refresh** takes a snapshot of open rooms. Click the row you want, then **Join game**. The first number counts connected humans, including the host. **Host private** omits the listing. Share the ten-character **Room code** in the waiting room with the group. Guests can type it in **Room code** and press **Enter**. Keep the code private until launch. Anyone who knows it can take a free place. Changing tabs or going back cancels a pending request.

The host can choose a local [custom map](map-editor.md). A guest receives a validated layout in memory at the start of the match. The game accepts up to 16 KiB of plain map data and never installs a file from another player. Only the original map author needs a local copy. No new players can join after the roster locks.

![Waiting for two guests after creating a Mill Pond room](../preview/InternetHost.png)

Each player makes one outbound WebSocket connection. The latency figure is the round trip from this computer to the relay. The relay routes game traffic, including recovery and handover, within one room. It never gives players another player's IP address. If the relay itself is shut down, all rooms on it are lost.

### Find a game on the LAN

Choose **Find LAN games**, click the listing, then choose **Join game** or press **Enter**. Each row shows the map, address, port, human occupancy including the host, AI count, lighting and victory condition. **Co-op** means the next open seat is on the host's team. **Versus** means it is on another team. The left panel is your own potential host setup. When joining, you play with the selected host's settings.

![Joining a four-seat room through LAN discovery on loopback](../preview/LanJoin.png)

Only a waiting LAN host with room for another person answers [discovery requests](../src/lan.cpp). While search is active, the browser sends a UDP query on port 34128 once per second to each distinct broadcast address on active IPv4 networks. It refreshes the adapter list every four seconds. If no suitable network is available or all sends fail, it tries 255.255.255.255. For a VPN without broadcast support, use a direct connection. It keeps at most 16 listings and drops an unanswered one after four seconds. The selected address stays in the input field even if the listing expires. **Stop search**, **Back** and joining a game close the browser. Opening the network screen alone creates no sockets.

### Direct duel

**Host by IP** works for all room sizes and skips LAN listings. The host can share the **Invite code** shown in the waiting room. If the machine has several active network adapters, click the arrows or use **Left** and **Right** to select the IPv4 address reachable by the other players. The list comes from the machine's interfaces when hosting starts. No external service looks up an address.

Guests enter the code beginning with **TC** in **Host IPv4 or invite code**. Hyphens and spaces are optional. The panel shows the decoded destination. Check it before choosing **Join game**. The embedded port takes precedence over the TCP field, including on the **1v1** shortcut. The final two digits detect typing errors. Anyone with a code can read the address and port, so share it only with trusted players. A direct route to the host is still required.

You can also type the reachable IPv4 address and TCP port manually. The default is 34127. **Tab** switches fields. Use **Backspace** to correct a digit. Space also enters a dot in a numeric address. The **1v1** shortcut uses the default port for a plain address.

### Reading latency

Each LAN listing shows milliseconds between the discovery query and the reply. The result includes time spent waiting for both games to poll the network. A waiting guest sees the round trip to the host. **Peak latency** on the host shows the highest current reading among connected guests. Values refresh with the existing waiting-room heartbeat. A two-person room may start before its first reading.

The game reads TCP statistics locally through [Windows socket information](https://learn.microsoft.com/en-us/windows/win32/winsock/sio-tcp-info) or [macOS TCP connection information](https://raw.githubusercontent.com/apple-oss-distributions/xnu/main/bsd/netinet/tcp.h). Without socket statistics the guest uses the first join response as an estimate and the host omits unavailable readings. Neither invitations nor latency readings alter the match protocol or the simulation.

![Direct connection controls on the stock 1v1 setup](../preview/Direct.png)

For a direct match from the command line, the host can reserve the first six seats for people and the last two for computers. Run the first command on the host. Guests run the second with the host's address.

```powershell
.\TitanCommand.exe --host 34127 --arena polar --teams 11112222 --humans 6 --night
.\TitanCommand.exe --join 192.168.1.25 34127
```

With only `--host 34127 --humans 8` the game creates an eight-person free-for-all. Use the network screen to interleave human and computer seats.

### During a match

Each commander controls one army, economy and camera. Allies share sight. A commander who loses their last qualifying building can watch through surviving allies' sensors. Once all members of that team are out, they can watch the remaining armies fight. Opening Help or minimizing the game does not request a pause. **Esc → Leave match** disconnects. Existing Workshop designs can be produced. Live blueprint editing, autopilot, saving, replay recording and restarting are disabled during network play.

To build a wall, place its first segment and then choose a point along a row or column. A line can add up to seven segments. The game follows the last cell even if a different player builds in the same turn. If that cell disappears before the order takes effect, the extension is skipped.

When you press **U** to evacuate a shelter, the crew stays selected. Press **J** to deploy a bunker truck or command crawler and select the new site. Repeated **K** presses advance from the last stance you requested. Production counts and available credits reflect your pending purchases and cancellations. The shared turn can still reject an order if the battlefield changes.

### Wildlife in a match

The host picks one starting seed for the room. All players get the same animals in the same places, subject to each player's fog of war. A change of host continues the same encounters. Animals have no faction, cannot capture a drill or hold a building, and never count towards victory.

Select armed units and **right-click a charging bear** to help a nearby squad. Use **T**, then **left-click** for a deliberate attack on any visible animal. A kill by a bear counts as a casualty for the victim's army. No opposing commander gets credit. See the [wildlife guide](field-guide.md#wildlife) for habitats and attack ranges.

### Shared pause and chat

Any player can pause with **Space**, **Esc** or the pause button. Cancel an active tool or close a text field first. The host stops releasing orders at the next six-tick boundary. Every player sees the seat number of the person who paused. Only that player can resume, even if a different player hosts the match.

**Leave match** remains available to everyone. If the person who paused leaves, the remaining players can continue automatically. A temporary outage starts the usual recovery period. The pause survives reconnection or host migration when its owner stays in the match. If AI permanently takes over that seat, the game releases the pause.

Press **Enter** or click **Chat** to type. Press **Enter** again to send to all players, including opponents. **Esc** cancels and **Backspace** removes a character. Messages use the sender's seat number and color. The limit is 160 UTF-8 bytes per message. Open chat to see recent lines. Messages are local to the match and stay available during a manual pause.

Pause keeps the same six controls in every game. Locked buttons stay visible and ignore clicks. **Restart** and **Watch demo** are disabled online. **Resume** is locked for everyone except the player who paused.

| Player who paused | Other player |
|---|---|
| ![Guest with Resume enabled](../preview/SharedPause.png) | ![Host with Resume locked](../preview/LockedPause.png) |

### When a connection drops

Keep the game open. A closed link or eight seconds without the next turn triggers automatic recovery. The battle pauses at a turn boundary and the **Reconnecting** panel counts down from 25 seconds. If the link comes back, the match resumes automatically. A guest who notices the break first can reconnect while the host is still waiting for orders. Restarting the process loses its session.

![Automatic recovery in a local test using a temporary port](../preview/Reconnect.png)

* If a guest leaves or recovery expires and at least one other guest remains, the host continues with the remaining players. AI takes over the absent army at a shared turn boundary. The host can choose **Replace with AI** during recovery to skip the countdown. In a room with three or more human seats, the button changes to **Continue offline** if the host loses contact with every guest.
* If the last guest leaves, the host can choose to continue locally. If the host leaves a two-person match, the remaining player automatically continues locally with a computer commanding the other army. After an unexpected two-person connection loss, the guest waits for the recovery countdown first. Local games can be [saved with F7](archive.md).

### Automatic host migration

If the host leaves a running match with at least two other people, the game briefly pauses and selects a new host. Keep your game open. You keep your seat, units, buildings, resources, team and camera. A computer takes command of the previous host's army. The same process can run again if the replacement host leaves.

A menu exit starts the handover immediately. After a broken connection the game first tries to restore the previous host for two seconds. If that fails, the remaining players try the first eligible seat in roster order. They can try another candidate if the first cannot accept incoming connections. An observer can still host the simulation. The new host first waits for all remaining players to confirm the same turn and game state. If another player drops out at the same time, a strict majority of the previous guest roster can continue together after a grace period. At least two players must agree. AI takes over the missing armies.

![Players wait for the next host to confirm the last turn](../preview/Migrating.png)

[New host's screen](../preview/NewHost.png) · [Other player's screen](../preview/HostChange.png)

On Internet matches, all surviving players use the same relay for handover. On LAN and direct IP matches, guests exchange the IPv4 addresses observed by the original host and use temporary TCP ports for handover. In direct games the remaining players must be able to reach the new host directly over the LAN or private VPN. A network that isolates clients can prevent migration even if everyone can reach the original host. If the group cannot reconnect within 25 seconds, the game offers local play against AI. New players cannot join an ongoing match. Closing the host before the match starts cancels the room.

If you run a second copy on the host's PC while other players connect from separate machines, connect the second copy to the host's LAN or VPN IPv4 address. A guest who joins through `127.0.0.1` listens for handovers only on loopback. The first election rounds prefer LAN addresses. If no LAN host takes over, guests on the same PC can try each other’s loopback listeners. Guests on other machines never connect to a loopback address.

### Protocol and tests

The game uses match protocol **30** and discovery format **3**. Update all players and the room relay together. Protocol 30 counts every building for its current owner in skirmishes. Protocol 29 added the Crucible and Tempest, thermal damage and electric lockout. Protocol 28 added the Resonator, its pressure waves and AI production decisions. Protocol 27 changed column movement, firing positions and AI orders. A protocol 26 client will disagree with these decisions and must update before joining. Protocol 26 synchronizes weapon poses, cover, destructible street objects and neutral production sites on edited terrain. Protocol 25 changed AI repair routing and included the sequence number and payment of each production order in the synchronization check. Protocol 23 introduced the host-selected wildlife seed. All participants simulate the same encounters and include the animals in their synchronization checks. It retains terrain layers and custom map transfer from protocol 21. A command sent to a new building follows that building even if another player builds first and changes its ID. Synchronization checks include projectiles, movement queues, weapon cooldowns and reinforcements. Lobby announcements and match setup carry the map identifier, pad assignments, lighting and weather. Codes 0–5 name the original landscapes, 6 and 7 identify the compact sectors, 8–13 cover Industrial Wasteland through Archipelago, 14–18 cover Blossom Pass through Pripyat and 19 identifies a custom layout. Each client derives wind, precipitation and ground saturation from the match clock. The host checks the roster and limits the player count to the selected map. Pause ownership, pause acknowledgements and chat travel outside the turn payload. Incompatible initial requests leave the room open for another player. LAN and direct games use an installed stock layout. Internet games can append a map to the host's offer. Each guest uses a [logical connection](../src/transport.cpp) to the host over TCP or the room relay. The host assigns its seat and sends the map, scenario settings and full roster. After every guest acknowledges, all clients simulate the same six-tick turns. The [host](../src/duel.cpp) gathers one [order packet](../src/net_orders.cpp) per participant, checks each turn number and simulation fingerprint, then broadcasts one combined packet. Commands are applied in seat order. Both host and guests see their unconfirmed input on top of the last synchronized tick. The simulation, fingerprints and event audio use the committed world. Each player replays their sent orders first and any newer orders second for the next local view. Each connection has its own recovery token and pending input. The host retains the last committed packet for a guest that missed a turn. A state mismatch ends the session.

[Host migration](../src/migration.cpp) keeps the simulation's original seat order even when a guest takes over. The next coordinator checks per-pair session keys and turn fingerprints. If the old host delivered its last turn to only part of the room, the other players replay that turn before confirming. The new host collects outstanding input from each surviving player once and preserves the following queued orders. Until the first input arrives from a guest, the new host keeps a copy of that guest's handover confirmation. If the confirmation gets lost, a matching repeat vote retrieves it on a fresh connection. A player with an isolated broken link cannot start a second network match alone.

The [eight-player tests](../tests/network8_tests.cpp) cover concurrent orders and purchases, simultaneous outages, repeated host changes, guest replacement, both early-start options and offline play. The [Windows room tests](../tests/room_process.ps1) run eight human slots or four human slots and four bots. The host drops the connection without notice. Surviving clients check the control of every army, new orders and a scripted result. [Graphical probes](../tests/duel_process.ps1) exercise direct play, LAN discovery, connection recovery and a three-person match whose host leaves via the menu. The [macOS runner](../tests/mac_process.py) checks the same five scenarios and pairs a Metal host with an OpenGL guest in cooperative play. See [Windows verification](verification.md#terrain-and-deployment) and [macOS verification](verification.md#macos-hardware-checks) for test conditions and coverage.
