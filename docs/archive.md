# Battle saves and replays

Earlier saves retain deployed units and their original Workshop designs. When loading a bunker with more than five occupants, the last arrivals return to nearby open ground without taking damage. Queued equipment that has become exclusive to another faction is refunded. A temporary loss of a required building still pauses the order until that building returns.

## Profile recovery

The game stores controls, settings, language, campaign progress and Workshop plans in `blueprints.txt`. A successful save replaces the primary file atomically, then attempts to refresh `blueprints.txt.bak` using a separate temporary file. The primary save can succeed even if the backup volume is full. New records include a checksum independent of Windows line endings and the UTF-8 byte order mark. Legacy profiles remain readable.

A missing or damaged primary can be recovered from the backup. The next successful save repairs the primary. If both copies are unreadable, or the primary declares a different format version, the game blocks writes to protect the original data. Close the game and copy the whole profile folder to a separate location before attempting manual recovery. Restore a known good profile, or use a game version that understands the newer file. Removing just the primary can make the backup reappear.

Maps, saves and recordings live in separate folders. Back up these folders along with the profile. Replacing the game installation should leave all of them intact. Existing recordings still use snapshots. Movement between older snapshots can differ slightly when the game engine changes.

## Browse your games

The title screen offers **Continue** when it finds a saved game. A game suspended in the main menu takes priority over files. If loading fails, use the browser to choose an earlier checkpoint.

Open **Saves & replays** from the main menu, pause screen or battle report. Choose **Saved games** or **Replays**. Entries are sorted by the file's last modification time, newest first. The list shows the local date, time, map and elapsed game time or recording length. Select a row to inspect the game mode, faction, player count and tactical map. The map shows the saved positions or the first frame of a recording. Unseen enemy units stay hidden.

* **New save** opens a name field for the current local game, including a match paused in the main menu. Enter up to 22 characters. Leaving the field empty creates a **Quick save**. Each manual save creates a new file even when the name matches another entry.
* **Load game** asks before replacing an unfinished battle. **Watch replay** temporarily sets the current battle aside and restores it when you leave playback.
* **Delete** asks for confirmation. A damaged entry remains available for deletion even if its preview cannot be read.
* **Tab** changes the list. Use **Up** and **Down** to select a row, **Left** and **Right** to change pages, **Enter** to open or confirm, **F7** to name a save and **Esc** or right-click to go back.

## Automatic checkpoints

Each campaign operation has a separate checkpoint at its start. Retries reuse that slot. Every five minutes of game time, local play rotates through three additional slots. Skirmishes, training and each campaign operation have independent sets. A manual save keeps a particular checkpoint indefinitely. Automatic saves are suspended in network games and during playback.

## Quick keys

These controls work in local matches. On a keyboard that assigns media or desktop functions to the top row, use the function modifier as needed.

| Key | Action |
|---|---|
| F7 | Save the current battle to a new file. |
| F8 | Load the newest save from the title screen, battlefield, pause or result screen. This replaces the active match. Save it first if you intend to resume it. |
| Shift + F8 | Step through older manual and automatic saves in descending modification time. |
| F9 | Start recording from the current tick. Press F9 again to finish and write the replay. A match result or a normal exit from the game also finishes the recording. |
| F11 | Open the latest replay. During playback this returns to the previous match or title screen. |
| Shift + F11 | Open the previous replay. Leave playback before selecting another file. |
| Space | Pause or resume playback. |
| 1, 2, 4 | Choose normal, double or quadruple speed during playback. |
| Q, E | Rotate the replay camera. Use the minimap or middle mouse button to look around. |
| Esc | Leave playback, including a replay that has reached its last frame. |

A recording begins only when requested. If you enter the map editor during a recording and quit the game while testing a draft with **F5**, the suspended match is saved through its last recorded tick. The draft does not replace the original replay. The replay indicator shows the playback state and speed. Troop orders and purchases are disabled during review. Local saves and recordings are unavailable during network play. After an offline handover each remaining player can save locally. Guest saves include the original deployment order so AI scouts head for the correct starting sites after loading.

## Files

Manual saves and replays use timestamped filenames. Named saves store the UTF-8 label in a hex suffix, so characters such as slashes cannot change the path. The file contents retain the standard TCG1 checkpoint format. A temporary file replaces its destination only after a successful close.

| Platform | Profile folder |
|---|---|
| Windows | `%LOCALAPPDATA%\TitanCommand` |
| macOS | `~/Library/Application Support/TitanCommand` |

Look inside `saves` for manual `.tcsave` files, `autosaves` for rotating `.tcsave` checkpoints and `replays` for `.tcreplay` files. Copy a file to the corresponding folder to transfer it to another installation of the same version. The original custom map file is unnecessary. Use the same game build to avoid differences in simulation rules and terrain templates.

## What is preserved

Saves include faction facilities, vehicle parts and deployment progress. In TCS1 through TCSA effect records, code 20 still means that an effect has no building. Codes 21 through 23 refer to the Signal station, Walker forge and Reclamation yard. Use a current build to load a match containing these additions.

A checkpoint includes the authored map layer, skirmish and mission rules, night state, weather, players, AI schedules, alliances, doctrines, scores, objectives, resources, fog memory, damage, queues, unit paths and orders. Passengers, garrisons, repair reservations, carriers, mines and projectiles are included. The local view records the map focus, rotation, production tab, formation, selection and numbered groups.

The saved game reconstructs navigation and transient caches from the restored state. Camera drags, unfinished cursor operations, cosmetic tire tracks and the audio playback position are temporary. Settings and saved workshop designs continue to use the current profile.

Replays record the initial state, local input boundaries and periodic checkpoints at most two simulated seconds apart. The game runs its ordinary simulation between checkpoints and reapplies recorded state at each boundary. Playback keeps the original player's fog of war. The starting camera comes from the recording and remains under the viewer's control. The original match is restored when the viewer leaves playback.

New saves and replay frames use **TCSA**. They preserve the battle report, including each player's previous samples and running totals. A new match records the starting state, samples every five seconds of game time and adds the result tick. After 360 samples the game keeps every other point and doubles the interval to bound memory use. Loading a TCS1 through TCS9 save starts the chart at the restored time. Existing income, construction, kills and losses carry over. Separate delivery and spending counters start at zero. Older builds cannot open TCSA files.

Since TCS9 each unit stores the tick when its electric lockout ends. Molten pools retain their originator, age and damage multiplier so they cool on schedule.

TCS8 introduced pressure waves. An active Resonator pulse stores its source, path, launch bonus, age, intended site and the IDs of contacts already hit. Reloading a battle cannot hit the same unit twice with that pulse.

Since TCS7 each production order stores its own payment. Cancellation, sale of the last producer and removal of an unavailable order on load use that amount. Moving work to another line preserves the payment. Earlier builds cannot read TCS7.

TCS1 through TCS6 did not record the payment. Both 90-credit and 115-credit Flankers used TCS6. The loader assigns 90 credits to each pending stock Flanker in a legacy file to avoid paying out extra credits. A 115-credit order in such a file therefore refunds 25 credits less. Other legacy orders, including Workshop designs, use the price calculated from the role and parts. New orders in a restored match record the actual price.

Since TCS6 each snapshot stores the match's wildlife seed and up to 12 animal slots. Positions, health, pending damage, movement, targets and timers survive a load. An animal that died before the save stays dead, and any remaining trace fades on the original schedule. TCS1 through TCS5 snapshots load without adding animals. Older builds cannot read TCS6.

The binary codec uses explicit widths, bounded counts, lossless compression and checksums. TCS1 and TCS2 snapshots load with dynamic weather. TCS2 introduced the battlefield size and complete pad assignment, including unoccupied starts. TCS3 added the weather mode. TCS4 included the pad, type and position of each authored object. TCS5 added up to 256 ordered terrain stamps to that map data. The loader validates these stamps, rebuilds the height grid, cover and shoreline, then restores city damage and rebuilds movement routes. On a load or replay exit the map selector looks for an exact match in the library, preferring the original path when available. A missing custom map stays local even if its name matches a stock sector. The game restores the current conditions and resumes the local weather cycle from the saved simulation tick. Replays use the same snapshot codec. Changes in terrain and navigation may cause recordings from older builds to diverge. Guest snapshots after an offline handover add an optional byte for the guest's original seat (1 through 7) at the end of the state. The earlier two-player flag still decodes as seat 1. Builds predating guest layouts cannot load these snapshots. Every checkpoint is decoded before replacing the active state. A failed write or rename triggers cleanup of the temporary `.part` file. The loader checks the health of active units, passengers, garrisons and buildings against their maximum. A ruined city lot can have zero health. Service types and bridge flags must agree with the map. The loader requires strictly increasing IDs within the building list and within the active unit list. This preserves the ordering used for lookups. Passengers and garrison crews keep their boarding order. Each shelter must have a valid owner, and every occupant must be infantry belonging to that owner. The same checks apply to replay checkpoints. A simulation snapshot is limited to 32 MiB. Replay recording is buffered in memory and limited to 256 MiB per file. For long battles, stop and restart recording to save separate sections.
