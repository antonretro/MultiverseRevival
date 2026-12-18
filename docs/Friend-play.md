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
