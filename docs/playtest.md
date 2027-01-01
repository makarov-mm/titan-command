# Titan Command 0.15.0 playtest

This is a local Windows playtest candidate. The version number tracks the build. Work on later milestones can land before they are complete. No installer, server account or telemetry collector is required.

## Production, repair and laser feedback

* Queue a Flanker for 115 credits. Open another Factory, save the game, load it and cancel the order. The refund should equal the purchase price. Try the same test by selling the last Factory. See [older saves](archive.md) for the 90-credit exception.
* In a team game, have two allied Laser bots hit the same unarmored target at the same instant. Expect one damage number for both shots. Each bot earns only its share. A deer with 85 HP should show 85 damage when both lasers hit, with no experience awarded.
* Give a Hard commander two nearby powered Repair pads. Enclose the nearest one with walls. A withdrawing vehicle should use the open pad if it is in range and has room.

## Five new skirmish maps

* In Blossom Pass, compare a walker's route across a hillside with a wheeled column's route by road. In Giza Plateau, try breaking line of fire behind a pyramid.
* Take the Hospital or Garage at Timberland and bring the wrong unit class first. Only the matching unit should receive treatment. At Icebreaker, send a damaged submarine to a held Dry Dock and watch how snow changes traction ashore.
* In Pripyat, deploy a Listener or Surveyor with **R**. Watch the radar and battlefield when an enemy howitzer fires within 320 m. Check that the mark expires after five seconds even if the enemy moves. Repeat with an active enemy jammer.
* Compare the opening force with a late-game column at the same camera height. Check one-cell streets, aim points, selection rings and overlapping vehicles at both ends of the screen.

## Changes since 0.13.1

* Follow the guided first match on Knife Pass. Replay or skip a lesson and resume a checkpoint after restarting.
* Browse local saves and replays, name a save, inspect its tactical map and delete unwanted files with confirmation.
* Change battle keys, interface size, team color assistance, graphics detail, frame limit and edge scrolling. Keep German radio calls with localized captions.
* Use the convoy briefings to choose from seventeen operations. Progress persists in the profile. Missions four through seventeen reuse the existing battlefields and add objectives and enemy configurations.
* Factories clear their exits. The movement tests cover opposing columns and a blocked destination. Scouts, production counters, flank routes and transports give the AI alternatives when an attack stalls.
* Headquarters, factories and refineries have faction-specific shapes. Look for activity on an unfinished site and at an active production line.
* The network lobby shows latency when available. A direct invitation code encodes a reachable address and port. Treat it as private.
* Check routes and try a working map in the editor without saving it first.

## First session

Recruit ten people who have never played the game. Give each a fresh profile and thirty minutes. Keep observers silent until a player asks for help. Record the time at each step and where the player first looked for the command. Do not send recordings or personal details without permission.

| Checkpoint | Observation |
|---|---|
| Launch | Can the player enter Training, pick a language, change the controls and return to the game? |
| Economy | Note the time to the first refinery delivery and whether power loss is understood. |
| Workshop | Does the player discover, save, order and recognize their own machine? |
| Field orders | Can they capture a drill, garrison infantry, repair a tank and stop the raid? |
| Return | Can they save, quit, reopen the same battle and find a second match? |
| Debrief | Ask what they would do differently in another game and where they hesitated. |

## Before a public demo

Use a fresh Windows account without a compiler or graphics SDK. Extract the package under a path that contains spaces and non-ASCII characters. Start the EXE normally, then with `--windowed` and `--safe` separately. Confirm music, German unit speech and weapon effects still play when launching from another working directory. Try two displays at different DPI settings. Check Alt+Tab, minimizing, audio device replacement, mouse release, pointer confinement after returning and exiting from a shared pause. Repeat on low-memory Intel and AMD integrated graphics. Record the actual adapters, driver versions and frame times.

Keep a backup of an older profile and test the update on a disposable copy. Verify blueprints, settings, maps, local saves and one replay after replacing only the game directory. Check that removing an unreadable save does not remove a neighboring save. Verify that quitting a test map leaves the player's ordinary saves untouched.

Compare a future eight-hour run on an idle machine with the [four-hour measurements](stress.md#four-hour-results-on-windows-x64). Extend the [rendered test](verification.md#rendered-endurance-run) with audio, weather and effects. Track committed memory, GPU memory, frame time percentiles and open handles. Investigate long individual frame intervals and document reproduction steps for any growth.

## Before open beta

* Repeat the full build and the Metal presentation tests on actual macOS hardware. Match a Mac against Windows over a real network and test disconnection, recovery, migration and the pause owner leaving.
* Use the [mirrored trials and opening samples](balance-27.md) to review travel times and late-game combat with human players. Start with Fern Basin, Knife Pass, Wind Cape and the exposed middle positions in eight-player matches. Track the first ore delivery and the first engagement on both starts.
* Test direct connections only on trusted networks. [Internet rooms](../relay/README.md) need a deployment before cross-network play. Test TLS, connection recovery, real-world latency, traffic limits and version upgrades on a staging service. Spectators remain outstanding.
* Test the terrain brushes across all nineteen templates. Assess the 256-edit limit, the available house slots and editing of built-in terrain. Design custom mission objectives. Review all campaign chapters with human players, including the time budget, unclear objectives, naval access and late-game difficulty.
* Publish only after the owner has chosen the distribution channel, approved the build and arranged signing. Keep the release build hash, known issues and a rollback package. Verify the supported system requirements against real devices.

## Local issue report

Copy these fields into a file and review it before sharing. Omit addresses, room codes, chat and personal file paths. Nothing is submitted automatically.

```text
Build / package hash
Operating system, GPU, driver and renderer
Resolution, display arrangement and interface scale
Mode, mission or map, faction, difficulty and opponents
Game clock and most recent action
Steps to reproduce
Expected outcome
Actual outcome
Frequency and workaround
Optional redacted screenshot, save or replay
```
