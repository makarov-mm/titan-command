# Titan Command 0.13.1 · Audit R4

The report covers a version from before eight-player rooms and host migration. We reproduced five issues in the current code. Four other findings already had fixes. The table records the current behavior and how to verify it.

| Finding | Status | Behavior and regression coverage |
| --- | --- | --- |
| S1 · Network walls | Fixed | [Order decoding](../src/net_orders.cpp) accepts the initial cell with the explicit start marker. Extensions resolve an owned wall by its world cell. Failed requests consume no packet space. [Packet tests](../tests/net_orders_tests.cpp) reject an invalid marker, a blocked cell and overflow. A [two-client match](../tests/network8_tests.cpp) places a four-cell line while the host takes the guest's predicted building ID. Both ends agree on ownership and cost. |
| S2 · Input between turns | Fixed | [The session](../src/duel.cpp) restores the synchronized state for each simulation step and reapplies unconfirmed input for the UI. A deployed vehicle links its selection to the eventual site. [Client tests](../tests/network8_tests.cpp) exercise deployment, evacuation, two stance changes, a purchase with an exact budget, an unaffordable second order and a refund. [Battle comparisons](../tests/duel_battle_tests.cpp) check both synchronized worlds. |
| S3 · Save and replay integrity | Fixed | [Snapshot validation](../src/archive.cpp) checks the order of both lookup tables and verifies shelter ownership. [Archive tests](../tests/archive_tests.cpp) use malformed states with valid checksums, including mixed or foreign occupants. A failed restore leaves the previous match intact. |
| M1 · Incompatible guest | Already fixed | Each accepted connection uses its own socket. The [lobby test](../tests/duel_tests.cpp) sends an incompatible join, checks the original listening port and then connects a compatible guest. |
| M2 · Multiple network adapters | Fixed | [LAN discovery](../src/lan.cpp) enumerates broadcast-capable IPv4 adapters on Windows and macOS. [Tests](../tests/lan_tests.cpp) use synthetic interface lists for subnet selection and loopback sockets for discovery and joining. |
| M3 · Divergence detection | Already fixed | [Fingerprint tests](../tests/duel_tests.cpp) vary passengers inside a carried vehicle, garrison health, capture state at neutral works, mines and bridge state. |
| L1 · Recovery controls | Already fixed | [Co-op tests](../tests/coop_tests.cpp) exercise Enter on the recovery panel and check that ending recovery clears the timer. |
| L2 · Metal fallback in lobby capture | Already fixed | The Apple branch of [CMakeLists.txt](../CMakeLists.txt) includes `lobby_view` in the capture tests that fail on an unexpected renderer fallback. This was checked in source on Windows. |
| L3 · Hosting a custom map | Fixed | [Direct session startup](../src/duel.cpp) rejects the selected or active custom map before opening a listener. [Tests](../tests/duel_tests.cpp) bypass the menu for both entry points. |

## Compatibility

Use match protocol **7** on every computer. LAN discovery still uses packet format **2** and filters by match protocol. Local saves and replays retain their existing formats. Speculative selections and outstanding network orders are temporary.

See [the verification record](verification.md#audit-r4) for the build and test environment and [network play](operations.md#network-play) for controls.
