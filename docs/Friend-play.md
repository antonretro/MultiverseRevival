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
Jump while your partner is grounded to rejoin, or wait for automatic rescue. If both players
fall before the rescue, retry. The camera follows the survivor when the lead player bubbles.
Companion support is experimental. Special forms, moving platforms, scripted hazards, mounts,
alternate exits and some clear conditions still need two-player handling.

## Online development

Host and Join are previews. PeerHello checks the session, seed, opposite slot and matching
level, rules and pack fingerprints. Its platform field supplies the display name. The client
still needs to compute the resolved fingerprints and connect the lobby to gameplay.

The server has an opt-in signaling prototype (Settings.friend_rooms). Keep it disabled in
production until the encrypted transport is ready. A host POSTs a complete offer to
/api/rooms/create and shares only the returned code. A guest claims /api/rooms/join once and
POSTs /api/rooms/answer. The host polls /api/rooms/poll every three seconds then calls
/api/rooms/close. Stop on expiry, cancellation or connection. No game ticks use the levels service.
Each side keeps its own token private. Use HTTPS. Codes expire in three minutes. The service
holds descriptions in memory and does not run the simulation. Use a single server process
until room storage is shared. Run python -m unittest discover -s tests from server.

Build mvr_peer_tests on desktop and run the executable. It creates two UDP endpoints bound to loopback. Each advances a separate pair of Player instances on a flat floor, using the same ordered controls. The test deliberately interrupts traffic for 22 updates and also injects loss, duplicates and stale packets. The test runs simulation ticks as fast as possible. It does not measure network latency.

PeerInputs queues up to 16 inputs. Send a packet every tick, including while stalled and while draining the final inputs. When queue returns false, retry the same simulation frame. Drain next in order. The first version waits for both players. It makes no predictions.

The 37-byte packet uses little-endian integers. Bytes 0 and 1 identify protocol version 2 and the player slot. Four 32-bit fields identify the session, level fingerprint, first included frame and next expected remote frame. The count at offset 18 selects up to 16 masks at offset 19. Controls match clear replay with an additional spin bit at 128. Bytes 35 and 36 carry one bubble bit per frame, low bit first. Existing clear replay files are unchanged. New attempts use new sessions. These tags catch mismatches and provide no authentication. Keep the raw test sockets local.

## Remaining work before online release

1. Extract per-player state from LevelViewer. Run two local controllers first. Each player owns movement, vine attachment, power-ups, damage, death and respawn. Both share one stage clock, object list, switches and goal. Resolve contested objects in stable slot order. Start with a shared camera and respawn at the surviving player on safe ground.
2. Give the simulation a fixed 60 Hz clock and seeded randomness. Serialize the state needed for a restart and replay. Verify hashes every 60 frames against recorded inputs on Windows and Android. Investigate differing physics before enabling cross-platform rooms. Exclude audio, camera and particles from hashes.
3. Add Multiplayer → Host level and Join friend. Verify protocol version, build, complete level and sublevel digests, physics settings, required pack versions and seed before Ready. Show missing pack names and let users return to Theme Packs. Exchange identifiers only. Disable ranked clears, uploads and progression for test sessions.
4. Use the level service for short-lived room invites and authenticated signaling. Connect through an encrypted WebRTC data channel using ICE, with TURN relay when direct connection fails. Bind identities to player slots, expire invites and limit failed joins. Offer relay-only connections for players who want to conceal their address from other peers. Never expose the loopback test transport.
5. Start with a small negotiated input delay. Measure stalls, round-trip time and jitter. Add bounded rollback after restores match across platforms. Replay without duplicating sound, rewards or effects. Pause on a persistent mismatch and allow a clean restart. On disconnect, pause briefly for reconnection, then offer a return to the lobby.

## Readiness checks

Require two real machines to finish, retry and leave a level over both direct and relay paths. Test one-way platforms, pipes, simultaneous item grabs, pause, death, checkpoints and goal transitions. Simulate packet bursts, a suspended Android app, a wrong pack and an expired invite. Measure frame times and snapshot memory on slower hardware before enabling additional platforms.
