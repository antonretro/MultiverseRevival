# LAN Challenge, co-op and Royale

Use the same desktop build and Graphics Pack on each computer. Any player can host. Connect to the same trusted local network and choose distinct names under **Options → Online → Profile**. The LAN browser lists all three modes. Existing LAN protocol 3 builds can still join co-op rooms.

## Challenge race for 2–4 players

1. On the host, open **Challenge** on the main menu. Choose a difficulty and life mode, then select **LAN race** beside Start. On a controller press Left from Start and confirm. F9 on this screen opens the same menu.
2. Choose **Game levels** to race on three random single stages, or **My levels** to explicitly share three random maps from your personal library. The pool needs at least three playable maps. Press **M** or controller **X** to switch pools. Pick a character and choose **Host race**.
3. Each guest opens **LAN PLAY** or presses **F9**, picks a character, selects the **CHALLENGE** room and joins. The host sends the course for each planet to the other computers automatically. The guests play from memory. Every player has a separate camera, controls and pickups.
4. Wait for everyone to join, then choose **Ready** on every computer. A new arrival resets the host's Ready button. The roster locks when the three-second countdown begins. Get ready again before each planet.
5. **The lowest total time across three planets wins.** Loading, waiting for other racers and countdowns are excluded. Your timer stops at the goal, before the clear animation. Deaths and the pause menu keep the clock running. The board shows times and remaining lives while others finish. Identical totals share a place.
6. Choose **Replay** for the same course with restored lives and fresh times. All remaining players must agree. **Leave room** exits at any time during play or between planets. If the host leaves, guests return to the LAN browser.

| Difficulty | Lives for the whole race | Stage timer |
| --- | ---: | ---: |
| Easy | 5 | 100% |
| Normal | 3 | 100% |
| Hard | 2 | 75% |
| Hell | 1 | 50% |

**One life** overrides the life count at any difficulty. Lives carry across the three planets. Power-ups reset each planet. There are no skips or extra lives. A player who runs out of lives can follow the standings. The last racer with lives wins immediately. LAN results stay separate from solo Challenge records.

![Four racers ranked by total time after three stages, with one replay vote](screenshots_lan/challenge-results.png)

Challenge is a casual race for trusted players. The host tracks the roster, starts each planet and timestamps reported goals, with up to 100 ms of measured network delay compensation. Each device simulates its own level and reports deaths and goal contact.

## Start a two-player co-op or Royale game

1. Connect both computers to the same trusted local network. On each computer choose **LAN PLAY** on the main menu or press **F9**.
2. Select the character name at the top, press **C** or use **Y** on a controller to cycle through characters. Each computer remembers its choice. The usual level and style restrictions still apply.
3. On the host choose **Co-op** or **Royale**, then select **Host game**. Press **M** or controller **X** to switch modes. Pick a level as usual. You can also start hosting from **Pause → LAN games** while playing.
4. On the guest select the host under **Nearby games** and choose **Join 1/2**. A **Lobby** lets you join before the host picks a level. An active level loads even when the host has paused or is looking at LAN games. **Full 2/2** means a guest has already joined.

The list refreshes automatically. Use **Refresh** or **R** to check again. If discovery fails, open **LAN games** on the host and look for **Host IP**. On the guest select **Find by IP** or press **I**, type that local IPv4 address and press Enter. Select the room when it appears.

## Royale knockout race

1. Join a room marked **ROYALE** and choose **Ready** on each device. The three-second countdown starts when both runners are ready. Both players begin at the start of the level, even when the host opened the room partway through a run.
2. Race for the goal. Each runner gets **three lives**, shown by gold hearts for player 1 and blue hearts for player 2. A death or timeout costs one life. The first two deaths use the normal checkpoint or level start. Extra lives and unlimited-life maps leave the race limit unchanged. Power-ups still protect you from ordinary hits.
3. Finish first or be the last runner with lives left. The result is decided at the goal before the end animation. A goal that simply leads to another area of the same course continues the race. A tie at the same elapsed millisecond is a draw.
4. Select **Replay** on both devices for a fresh countdown and three new lives each. Select **Leave LAN game** to exit.

**The race keeps running while the menu is open.** Press **Esc** or **Start** to resume control or leave. If a guest leaves, the host can wait for a replacement and start a fresh race. If the host leaves, the guest returns to the room browser.

The host resolves finishes using elapsed times from each runner's countdown. It waits up to 120 milliseconds for a competing report. This is for casual races on trusted local networks.

## Co-op

- Each device runs the full level with its own controls, camera, timer, checkpoints, lives, damage, power-ups and goal. A pipe, door, death or pause only affects the player who triggered it.
- The other player's character and numbered name tag show where they are in the same area. An indicator helps locate a player who is ahead, behind or in another area. Players pass through one another.
- Each player has their own enemies, blocks, moving platforms and pickups. Breaking a block or collecting an item leaves the other player's copy alone. Shop rewards follow the normal rules on the computer that earned them.
- Press **Esc** or **Start** to resume or leave during play. The guest can leave without ending the host's run. Closing the room, leaving as host or losing the host connection returns the guest to LAN games.
- The first finisher can **Spectate** the other player or **Leave LAN game**. While spectating, press **Esc** to return to these choices. Once both finish, each can choose **Replay** or **Leave LAN game**. Replay starts at the original level when both vote.
- The guest loads the level in memory. **F6** saves a separate copy of the main map and embedded sub-stages in **My levels**. It does not install linked files. The room can transfer older multi-file courses when the linked maps are in the same built-in game catalogue folder. Personal maps should use embedded sub-stages.

## Connection notes

The browser uses IPv4 on directly connected private networks and loopback. UDP port 41761 handles discovery. TCP port 41761 carries the session. LAN works independently of the online level service. Challenge rooms allow up to three guests. Co-op and Royale allow one. Rooms have no password or encryption. Use a trusted network. Anyone on the supported subnet can see the room and join an available slot.

Allow the game executable on the private network on Windows. On macOS check **System Settings → Privacy & Security → Local Network** if prompted. Guest Wi-Fi isolation or a VPN may prevent the two devices from reaching one another. No port forwarding is needed.

Ordinary play exchanges the course, names, character poses and round status. Only spectating streams the running player's game view and sound. The game never captures the desktop or microphone. Clear checks and title-screen demonstrations are excluded from shared play.

## Verify a build

From the repository root, with port 41761 free, run the loopback tests using the corresponding executable for your build.

```sh
cmake --build build --target MultiverseRevival mvr_lan_tests
./build/mvr_lan_tests
```

The test uses SDL's dummy video driver and built-in levels. It covers discovery, joining lobbies and paused levels, direct lookup, transfers, independent cameras, power-ups, deaths, linked areas, spectating, voting, capacity and disconnects.

To test Challenge with separate game instances, run these commands one at a time. The first races three host-only test maps through the results, rematch vote and host exit. The second checks the default built-in pool and leaving during play. The third checks elimination after three falls on a map with unlimited solo lives. Screenshots and isolated profiles are in a new `challenge-*` folder beside the executable.

```powershell
python tests/challenge_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --players 4
python tests/challenge_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --players 2 --built-in
python tests/challenge_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --players 3 --knockout
```

For a two-process Windows test, place the executable and pack on the same volume and run these separately. Adjust paths to match your build.

```powershell
python tests/lan_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak
python tests/lan_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --host-first
python tests/lan_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --paused
python tests/lan_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --royale
python tests/lan_walk.py build/lan/MultiverseRevival.exe build/lan/MultiverseRevival.pak --knockout
```

Each run uses isolated profiles and a virtual controller, restricts traffic to loopback and saves logs and screenshots to a fresh `lan-test-*` folder beside the executable. The paused case keeps the host in the LAN menu over Pause while the guest joins and finishes first.

The Royale runs test a goal win and a knockout from three falls on a level configured for infinite lives. Add `--host-first` to either race command to make the host the winner. Combine `--royale --paused` to start a race through the pause menu. Both runs check voting, another countdown and the return to the room browser.

For a Windows-to-Mac check, repeat that scenario over Wi-Fi. Compare characters, go through a door on one device, collect a power-up and lose a life on the other. Finish in each order, try spectating and replaying, then end the room from the host.
