# Audit R7 follow-up

The report describes 0.13.1 with match protocol 18. This review started at `bd9707f`, which already uses protocol 20. The tables separate changes made during this pass from safeguards found in that revision. See [Windows verification](verification.md) for the runs and platform limits.

## Changes in this pass

| R7 | Reproduction and correction | Evidence |
|---|---|---|
| 2.2 | The game uses a short Vorbis lookup table with a bounded index. In the optional 32-bit configuration, entry 65536 became entry 0. The assignment now preserves the full index. | A separate MSVC check built [the decoder](../third_party/stb_vorbis.c) with and without `STB_VORBIS_FAST_HUFFMAN_INT`. The short table still defers the large entry to the slow path. The wide table returns 65536. |
| 2.7 | Windows screenshots had an opaque but redundant alpha channel. [WIC export](../src/graphics.cpp) now copies three color bytes per pixel into a reusable scanline and leaves mapped memory unchanged. | A 3 × 2 image with varying alpha round-tripped all six RGB values. |
| 2.8 | Normal exit finishes an active F9 recording on both desktop platforms. Failed archive writes and renames clean up their own temporary files. Loading rejects invalid health, including nested passengers, and depot flags that disagree with the map. A city ruin can still have zero health. | [Archive tests](../tests/archive_tests.cpp) use invalid snapshots with valid checksums, verify atomic replacement and replay the final frame after a simulated exit. |
| 2.8 | The [Mac packaging script](../tools/package-macos.sh) creates the parent directory of each resource. Mesh lofts reject missing, undersized and unequal rings. The mech hull builder also checks the section count and height before computing UVs. | Git Bash syntax and staging checks used both root and nested resources. [Model tests](../tests/model_tests.cpp) include malformed lofts. The sample size calculation in [sound files](../src/sound_files.cpp) already widens before multiplication. |
| 3.5 | A guest could miss a paused departure just before the host left. Its first vote differed from the other survivors and successive choices could remain out of phase. Each round now starts at a common index in the committed roster. Peers skip unreachable candidates. | [Network tests](../tests/network8_tests.cpp) exercise a missing pause update with local guests and with the last LAN guest leaving. |
| 3.7 | Authored refineries reserve dock space against HQ pads and drills. Aircraft no longer block a ground placement made later. Field editing offers every valid owner while keeping the selected match roster and ore layer. Save failure preserves the scene. Right-click stops a stroke without deleting its last object. | [Editor tests](../tests/editor_tests.cpp) cover both placement orders, dock obstruction, vacant pads, stroke cancellation, the save button and Ctrl+S. |
| 4.3 | A hidden weapon firing at the very edge of sight could still place its light in the fog. The effect now starts at the target and traces back only over visible samples. | [Effects tests](../tests/effects_tests.cpp) exercise a hidden flame source and a target at the visibility boundary. |
| 5.9 | A passenger could disembark before the next missile update and retain the original lock. Transport, garrison and recovery boarding now drop incoming battery locks immediately. | [Special unit tests](../tests/special_tests.cpp) cover boarding and immediate release. |
| 5.10 | Air presets now restore the selected aircraft kit. Custom changes clear the selected preset. The portrait uses the faction's aircraft. The turntable leaves room for Naval and Air presets in the main menu. | [Client tests](../tests/client_tests.cpp) cover the faction, platform and design changes. |
| 5.11 | Escape and editor undo/redo hints use translated labels. The field guide lists eight map keys per page. The battle report explains salvage income. The English and Russian Flame turret entries distinguish primary and secondary damage. | [Translation checks](../tests/translation_tests.cpp), [field guide](field-guide.md), [operations](operations.md) and the regenerated [catalog](catalog.html). |

## Already present in the starting revision

| R7 | Review result |
|---|---|
| 2.1, 2.3 | Vorbis setup rejects empty codebooks and sparse books with no live entries. AudioQueue submission and shutdown use the same synchronization. |
| 2.4–2.7 | Vulkan barriers and ray tracing descriptor cleanup, portrait worker exception handling, GL resource release, fallback buffers and empty geometry guards were already in place. The Windows PNG change is listed above. |
| 3.1–3.4, 3.6 | The current network code filters refused commands, resolves same-turn construction references, retains city destruction effects and uses deterministic simulation ordering and math. It also checks more turn state, accepts early reconnects and handles AI handover, guest reports and lobby changes. |
| 4.1–4.5 | The DXR shader output uses no double-precision instructions. Both Direct3D backends apply shadow bias. Planar reflections and ambient shading respect fog. Wave offsets, degenerate vector cases and shadow samples already have corrections. The remaining effect boundary case is listed above. |
| 5.1–5.9 | Replay focus loss, refit prices, Kestrel targeting, grenade arcs, wire wall clearance, field refits, wall anchors, AI orders, patrol recovery, Carrier orders and ground splash against aircraft already had fixes. The extra boarding case closes a gap between simulation ticks. |

## Performance proposals

Section 6 lists optimization ideas. The existing code already builds shore data and layouts per arena, checks generated lots against cliffs and uses spatial filtering in combat. Other proposals, including a fixed cap on firing-position probes, need separate timing and gameplay comparisons. A hard search limit can change which firing position a unit finds. This review leaves those tradeoffs unchanged.
