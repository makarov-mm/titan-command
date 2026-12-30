# Operations

## The convoy

Choose **Campaign** on the title screen or press **C**. The first mission opens on the docks. Start with **Space** or issue an order. The objective below the drill strip shows the current objective and the uninterrupted time held. Reaching the ordinary skirmish victory condition also ends a mission.

| Operation | Force and sector | Orders |
|---|---|---|
| 01 · The last shipment | Union, Pier 07 | The port has lost its fuel supply. Capture drill C and keep it for 45 consecutive seconds. The opponent plays on Easy. |
| 02 · Black ice | Caravan, Polar Station at night | Keep the convoy moving by holding any three drills at once for 60 consecutive seconds. The enemy plays on Normal. |
| 03 · Break the siege | Union, Red Canyon | The pass is blocked by two allied garrisons. Destroy both enemies’ headquarters and keep at least one of your own. |

A timer resets when ownership falls short. Pay attention to the drills behind you when attacking the next one. After a victory, **Next mission**, **Enter** or **Space** starts the following operation. The final victory returns to the title screen. Restart retries the current mission. Operations have separate armies and budgets. Use [F7 and F8](archive.md) to keep a checkpoint across sessions. Launch a specific operation with `--mission 1`, `--mission 2` or `--mission 3`.

## Reading the report

At the end of a battle, match the row color to the commander. **Built** counts construction completions, including individual wall sections. Starting buildings and captured properties do not count as new construction. **Kills** counts enemy unit kills credited to the side. **Lost** counts destroyed units. **Income** counts ore deliveries and drill credits accepted into storage. The opening balance, canceled orders and sales are excluded.

## Network play

Two to eight people can play on each of the twelve full-size stock maps. Knife Pass supports two commanders and Fern Basin supports up to four. Computers can fill remaining places within those limits. Choose the [forecast](weather.md) and daylight in Skirmish before opening Network. Everyone needs the same build. Use a trusted LAN or private routed VPN. Sessions have no sign-in, traffic encryption, relay, matchmaking or NAT traversal. The game leaves routers and firewall settings alone.

### Set up a room

1. Open **Skirmish** or press **F2**. Choose a map, lighting, victory condition and number of commanders. Click two circles to set starting positions. A plus marks a free position. Two occupied circles swap their commanders. Assign colors, factions and team letters independently. Set each potential computer player's difficulty and tactics.
2. Open **Network** or press **N**. Seat 01 belongs to the host. Initially the second seat is for a guest and the rest of the selected roster is computer controlled. Click an individual guest slot to cycle through **Human**, **AI** and **Closed**. Closed slots have no army. White rings on the map mark human positions.
3. The **2 humans**, **4 humans** or **8 humans** button reserves all places on this map for people. **Fill empty slots with AI** turns every closed slot into a computer while keeping human reservations. Return to **F2** to edit teams and colors. A legal network match needs at least two people and two opposing sides.
4. Choose **Host on LAN** or **Host by IP**. Guests fill the human slots in order. **Esc** cancels the wait. A departing guest frees their place until the match starts.

| Example | Setup on F2 | Seats on the network screen |
|---|---|---|
| Two friends against two computers | 2v2 | Keep 01 and 02 human and 03 and 04 AI |
| Three friends against five computers | Eight players, teams AAABBBBB | Keep 01–03 human and 04–08 AI |
| Two people on each team with four computers | 4v4 | Reserve 01, 02, 05 and 06 for people and set the rest to AI |
| Eight rivals | Eight players, teams ABCDEFGH | Click **8 humans** |

The match starts automatically once every human seat is taken and all clients confirm the roster. After the first guest connects, the host can start early. **Fill with AI** assigns the unclaimed reservations to computer commanders. **Start now** removes the unclaimed reservations and keeps the existing computers. This choice is disabled if everyone left would be on the same team. Removing slots can change starting positions.

A guest who disconnects while the room is still waiting frees one seat. If the connection fails during final confirmation, that start attempt ends. Players who launched from the setup screens return to **Network** or **Maps** with their local choices intact. The host can open the room again and the guests can rejoin.

![Two allies waiting for opponents on Pier 07. They can fill the other team with computers.](../preview/WaitingRoom.png)

### Find a game on the LAN

Choose **Find LAN games**, click the listing, then choose **Join game** or press **Enter**. Each row shows the map, address, port, human occupancy including the host, AI count, lighting and victory condition. **Co-op** means the next open seat is on the host's team. **Versus** means it is on another team. The left panel is your own potential host setup. When joining, you play with the selected host's settings.

![Joining a four-seat room through LAN discovery on loopback](../preview/LanJoin.png)

Only a waiting LAN host with room for another person answers [discovery requests](../src/lan.cpp). While search is active, the browser sends a UDP query on port 34128 once per second to each distinct broadcast address on active IPv4 networks. It refreshes the adapter list every four seconds. If no suitable network is available or all sends fail, it tries 255.255.255.255. For a VPN without broadcast support, use a direct connection. It keeps at most 16 listings and drops an unanswered one after four seconds. The selected address stays in the input field even if the listing expires. **Stop search**, **Back** and joining a game close the browser. Opening the network screen alone creates no sockets.

### Direct duel

**Host by IP** works for all room sizes and skips LAN listings. Give guests your reachable IPv4 address and TCP port, normally 34127. Each guest enters the address and port and chooses **Join game**. **Tab** switches fields. Use **Backspace** to correct a digit. Space also enters a dot. The **1v1** setup has shortcuts for direct connections on the default port.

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

Use the same build on all machines. Guests exchange the IPv4 addresses observed by the original host and use temporary TCP ports for handover. The remaining players must be able to reach the new host directly over the LAN or private VPN. A network that isolates clients can prevent migration even if everyone can reach the original host. If the group cannot reconnect within 25 seconds, the game offers local play against AI. New players cannot join an ongoing match. Closing the host before the match starts cancels the room.

If you run a second copy on the host's PC while other players connect from separate machines, connect the second copy to the host's LAN or VPN IPv4 address. A guest who joins through `127.0.0.1` listens for handovers only on loopback. While anyone on another machine remains in the election, the game skips loopback listeners. If only local guests remain, they can host for each other.

### Protocol and tests

The game uses match protocol **20** and discovery format **3**. Update every player before hosting a match. Protocol 20 changes simulation math, turn fingerprints and orders for buildings awaiting confirmation. A command sent to a new building follows that building even if another player builds first and changes its ID. Synchronization checks include projectiles, movement queues, weapon cooldowns and reinforcements. Lobby announcements and match setup carry the map identifier, pad assignments, lighting and weather. Codes 0–5 name the original landscapes, 6 and 7 identify the compact sectors, and 8–13 identify the six new landscapes. Each client derives wind, precipitation and ground saturation from the match clock. The host checks the roster and limits the player count to the selected map. Pause ownership, pause acknowledgements and chat travel outside the turn payload. Incompatible initial requests leave the room open for another player. Only stock maps can be hosted because the session identifies an installed layout by sector and size. Each guest has a single [TCP connection](../src/transport.cpp) to the host. The host assigns its seat and sends the map, scenario settings and full roster. After every guest acknowledges, all clients simulate the same six-tick turns. The [host](../src/duel.cpp) gathers one [order packet](../src/net_orders.cpp) per participant, checks each turn number and simulation fingerprint, then broadcasts one combined packet. Commands are applied in seat order. Both host and guests see their unconfirmed input on top of the last synchronized tick. The simulation, fingerprints and event audio use the committed world. Each player replays their sent orders first and any newer orders second for the next local view. Each connection has its own recovery token and pending input. The host retains the last committed packet for a guest that missed a turn. A state mismatch ends the session.

[Host migration](../src/migration.cpp) keeps the simulation's original seat order even when a guest takes over. The next coordinator checks per-pair session keys and turn fingerprints. If the old host delivered its last turn to only part of the room, the other players replay that turn before confirming. The new host collects outstanding input from each surviving player once and preserves the following queued orders. Until the first input arrives from a guest, the new host keeps a copy of that guest's handover confirmation. If the confirmation gets lost, a matching repeat vote retrieves it on a fresh connection. A player with an isolated broken link cannot start a second network match alone.

The [eight-player tests](../tests/network8_tests.cpp) cover concurrent orders and purchases, simultaneous outages, repeated host changes, guest replacement, both early-start options and offline play. The [Windows room tests](../tests/room_process.ps1) run eight human slots or four human slots and four bots. The host drops the connection without notice. Surviving clients check the control of every army, new orders and a scripted result. [Graphical probes](../tests/duel_process.ps1) exercise direct play, LAN discovery, connection recovery and a three-person match whose host leaves via the menu. The [macOS runner](../tests/mac_process.py) checks the same five scenarios and pairs a Metal host with an OpenGL guest in cooperative play. See [Windows verification](verification.md#terrain-and-deployment) and [macOS verification](verification.md#macos-hardware-checks) for test conditions and coverage.
