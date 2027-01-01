# Friend play

## Local play

Choose Multiplayer → Local play → a stage. Co-op shares a camera, clock, terrain and enemies.
Local race runs independent copies of that stage side by side. The first player to finish or the
last player standing wins. Start pauses. Change stage returns to the list.

| Control | Player 1 | Player 2 | Controller |
|---|---|---|---|
| Move | Arrows | WASD | D-pad or left stick |
| Jump | Z | G | A |
| Run | X | H | X or B |
| Bubble in co-op | R | T | Left shoulder |

A single pad controls player 2. With two pads, the first controls player 1.
After picking co-op or race, choose both looks in turn. Left and Right cycle through
installed characters and costumes. The shoulder buttons skip eight. Confirm player 1,
then choose player 2 and select Start. Back returns to the previous choice.
Jump while your partner is grounded to rejoin, or wait for automatic rescue. If both players
fall before the rescue, retry. The camera follows the survivor when the lead player bubbles.
Companion support is experimental. Special forms, moving platforms, scripted hazards, mounts,
alternate exits and some clear conditions still need two-player handling.

## LAN play and spectators (2.0, Windows, Linux and Android)

This mode is for a trusted home network. Online stays the default. LAN sessions
are unencrypted and anyone with local access can join or watch an open room.
Use the private online mode instead on shared or public networks.

1. In Multiplayer choose Host a room, select the stage, then switch Network
   from Online to LAN before choosing 2, 3 or 4 players.
2. Spectators select Join a friend → Watch LAN and confirm the host address.
   Up to four spectators can join before the final player connects.
3. Players select Join a friend → Join LAN and confirm the host address.
   Discovery stops when player slots fill. Pick characters and ready up.
4. If a player or viewer is missing the selected stage or has a different version,
   the host sends a copy over LAN. The game verifies the copy and keeps it in
   memory for this room and its rematches. Leaving discards the copy. Your own
   stages stay untouched.
5. Everyone still needs compatible style packs. Each device simulates the same
   inputs. Viewers cannot send actions. Back disconnects the viewer without
   closing the room.

Only host a stage you are comfortable sharing with people on your network.
For co-op and Royale the host offers just the selected file, including its
embedded sub-stages.
Separate assets and other files stay local. Stages over 16 MiB and rooms with
older builds still require a matching installed stage. Online rooms are unchanged.

The host answers IPv4 broadcast discovery and accepts direct connections
on port 47628 (UDP and TCP). There is no external room service or need to
forward ports. Every open room on the network is listed with the host's name and
stage; Left and Right pick one. A player who leaves while the host waits gives the
place back. Windows may ask to allow the game through its firewall: allow private
networks. A guest Wi-Fi that separates its devices blocks LAN play.
Run `python tests/room_lan.py <mvr_cross_test>` to test loopback. Set
`MVR_TEST_LAN=1` for the SDL game walkthrough in `tests/room_menu.py`.
To test a transfer, set `MVR_TEST_LAN_HOST_DIR` to an extra data folder
with a unique first stage and the usual UI sprites. Only the host loads that
folder. The guest and spectator should reach gameplay without installing it.

The LAN discovery and spectating ideas were inspired by
[grayskidevlab's desktop LAN project](https://github.com/grayskidevlab/MultiverseRevival/tree/feature/lan-coop).
This implementation uses the Revival room input protocol.

### LAN races

Use a build with friend rooms and race support on every device. Races appear
in the same **Join LAN** and **Watch LAN** lists as co-op. Older builds can
still play co-op. The player count includes the host.

- **Royale** — In Multiplayer choose **Host a room**, pick a stage, switch
  **Network** to **LAN**, change **Mode** to **Royale**, then choose 2–4 players.
  Each racer has three lives, even on an unlimited-lives stage. Reach the goal
  first or be the last racer standing. Finishing on the same tick is a draw.
- **Challenge** — Choose the difficulty, life mode and No HD filter in
  **Challenge**, then choose **LAN race** beside **Play**. Pick the number of
  players to host. The host draws three random stages from **Game levels**.
  Select **My levels** only if you want to share three of your own levels.
  The host transfers the whole course to players and spectators before the
  start. The three maps and their metadata must fit in 16 MiB together.
  Guests need the styles used on all three planets.

Each racer has a separate camera, enemies, items and checkpoints. Nearby
racers appear in your view. After finishing or running out of lives, use
Left and Right to follow a racer. Back leaves the room. If the host leaves,
the room closes.

Challenge carries lives between planets. Easy gives five lives, Normal three,
Hard two and Hell one. One Life ends a run on the first death. Hard uses 75%
of the stage time and Hell uses 50%. Survivors vote **Next planet** between
stages. The fastest total time over three planets wins, or the last survivor
wins early. Only gameplay ticks count, so transfers, loading, countdowns and
votes add no time. Connected racers can vote **Replay** to race the same course
again with fresh lives. Spectators never have to vote.

For an end-to-end test, build with `MVR_FRIEND_ROOMS=ON` and run these commands
one at a time on Windows. The scripts launch separate clients with test stages
installed only on the host.

```powershell
python tests/room_race.py build/MultiverseRevival.exe royale --spectator
python tests/room_race.py build/MultiverseRevival.exe royale --players 3 --drop
python tests/room_race.py build/MultiverseRevival.exe knockout
python tests/room_race.py build/MultiverseRevival.exe challenge --players 4 --spectator
```

## Private co-op rooms

For a desktop or Android build use `-DMVR_FRIEND_ROOMS=ON` at CMake configure time.
This pulls pinned libdatachannel and Mbed TLS sources and links the RTC transport statically.
Keep the switch off for targets without these dependencies. A compatible HTTP client with
HTTPS support is required for internet rooms. Use a signaling service you trust. See
[Self hosting](../server/SELF_HOSTING.md).

1. Everyone chooses the same server in Options → Server.
2. The host opens Multiplayer → Host a room, selects the level and chooses two, three or
   four players including the host. Share the ten-character code privately.
3. Guests choose Multiplayer → Join a friend → Enter room code. Each receives one player
   slot. The game checks for the same locally installed stage and style settings.
4. Choose a character and select Ready. Each friend sees your profile name, system, character
   and ready status. The countdown starts when everyone is ready. The defaults are Mario,
   Luigi, Yellow Toad and Blue Toad when installed. Peach depends on the style. Costumes use
   local numeric IDs. A missing sheet displays the stage's default look on that device.
   The selection is visual only and does not change movement or hitboxes.
5. Players use their first controller or the player 1 keyboard layout. Back leaves the session.
   Start a fresh room to retry. There is no host migration, mid-game join or reconnection yet.

The server exchanges one complete SDP offer and answer per guest. Codes expire after three
minutes. A WebRTC data channel connects each guest to the host. The host sends one ordered
input frame for the whole team. The game waits for all inputs before advancing, so slow peers
can stall play. There is a ten-input queue and a delayed checksum over player positions, bubble
state, size, team score, coins and time. On a mismatch play stops. This does not cover the
entire simulation. The working protocol uses reliable ordered SCTP and is independent of
the earlier two-player UDP loss/reordering test in PeerInputs.

A server may advertise a STUN URI via MVR_FRIEND_STUN. A local MVR_STUN overrides it.
Clients can set MVR_TURN to a TURN UDP URI with temporary credentials and MVR_RELAY_ONLY=1
to require a relay. A relay is a separate service and consumes bandwidth. Direct peers learn
each other's network addresses. A server operator can see connection descriptions. No assets,
game saves or absolute filesystem paths are sent.

## Checks

* Run `python -m unittest discover -s tests` from server.
* Build mvr_room_tests and run `python tests/room_clients.py <path-to-mvr_room_tests>` from
  the repository root. Set MVR_ROOM_DATA to the local game data folder. Set SDL_VIDEODRIVER
  and SDL_AUDIODRIVER to dummy for headless tests. This creates a temporary loopback service
  and launches 2, 3 and 4 clients using a real LevelViewer with a flat test stage.
* For Android, configure game/net as a standalone CMake project with the Android toolchain,
  MVR_JSON_INCLUDE pointing to the nlohmann include directory and ANDROID_STL=c++_static.
  Build mvr_cross_test on desktop and Android. On a device authorized for testing, run
  `python tests/room_adb.py <pc-binary> <android-binary> <adb>`. The native Android test
  uses localhost signaling through ADB, the engine socket backend and the same RTC and Player
  code. It does not install or launch the APK. Check the installed game's Java HTTP bridge,
  touch controls and real network path separately.

## Beta 8 release checks

Verify complete levels on separate networks using direct and relayed connections. Check
different aspect ratios and frame rates, scripted stage transitions, special forms, moving
platforms, simultaneous collectibles, death, retry and clear conditions. Add comprehensive
state and sublevel fingerprints before relying on compatibility across different game builds.
Test interruptions, cancellation, expired codes, missing assets and Android suspend/resume.
