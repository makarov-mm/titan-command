# Audit R5 · Titan Command 0.13.1

All five findings were confirmed. These changes keep match protocol **7**, discovery format **2** and the existing save and replay formats.

## Network recovery

### M1 · A guest reconnects before the host detects a break

The [host](../src/duel.cpp) checks incoming connections while it is still collecting orders. A replacement must identify a joined seat and present its session key and a valid turn number. During normal play the host only replaces a connection while that seat still owes an input. An incomplete handshake expires after two seconds. Accepting a replacement leaves the other players' timers and menus alone.

A newly elected host also handles a [repeated vote](../src/migration.cpp) while waiting for the first turn. It resends the original decision only if the previous host, participants, pairwise key, turn and simulation fingerprints agree. The first accepted input retires that decision.

The [network suite](../tests/network8_tests.cpp) keeps the old socket open in two cases. One guest loses its uplink before submitting a purchase. Another loses the handover confirmation after the successor sends it. Both sessions advance without the host entering timeout recovery. Both clients verify that the player's balance reflects a single purchase.

### M2 · A guest drops during final confirmation

[Startup](../src/duel.cpp) keeps each player's setup until the session is ready. If confirmation fails, the room closes and players return to the screen where they started. The host can reopen the room with the same settings. Other players must reconnect. A disconnect during the earlier waiting period still frees just one seat.

The [three-client check](../tests/duel_tests.cpp) disconnects one guest before acknowledgement. It checks the host's network seats, the other guest's local map and the Escape path back to the main menu.

## Other findings

* **L1 · Local and LAN guests.** [Elections](../src/migration.cpp) skip loopback listeners when any surviving player joined over the network. The next election reevaluates that choice. A [four-client test](../tests/network8_tests.cpp) simulates one LAN seat on a single PC, verifies that it becomes host first, then checks that the two local guests can host after it leaves. The [connection guide](operations.md#automatic-host-migration) explains which address to use.
* **L2 · Recovery button.** The [panel](../src/interface.cpp) and the [action](../src/duel.cpp) share one check for a remaining online guest. The [co-op](../tests/coop_tests.cpp) and [multiplayer](../tests/network8_tests.cpp) tests cover losing one guest, losing every guest and continuing with computer commanders.
* **L3 · Source navigation.** The [project map](engineering.md#project-map) now lists the networking, migration, archive, map, editor, tactics, neutral production and audio modules.

See the [verification record](verification.md#audit-r5) for the tested environments and limits.
