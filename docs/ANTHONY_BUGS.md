# Anthony's reported bugs: the Beta 5.1 gate

Rule: a row is DONE only with an in-game screenshot from the installed build (path in the Proof column).
"Coded" or "tests pass" is NOT done. Beta 5.1 ships only when every row is DONE or Anthony moves it.

| # | Bug (his report) | Owner session | Status | Proof (shot path) |
|---|---|---|---|---|
| 1 | Delete button is square (My Levels / Levels hub pop-up) | modals-kit | coded c5612857 | |
| 2 | Menu accent flashes red to blue entering Shop / Mail | modals-kit | coded f149131 | |
| 3 | Marimba Block 8-bit in NSMBWii (and HD styles) | platform-art | not done | |
| 4 | Sign low-res in NSMBWii | platform-art | not done | |
| 5 | Poison Mushroom 8-bit in NSMBWii | platform-art | not done | |
| 6 | Toad low-res in NSMBWii / HD styles | platform-art | blocked: no HD Toad art exists; needs a rip from his game copy | |
| 7 | Koopas don't turn at walls | parity-objects | not done | |
| 8 | Solid tile 1027 invisible / glitched | parity-objects | not checked | |
| 9 | Kicked shells break / hit blocks (SMB3 rule) | parity-objects | test fix only; behaviour unverified | |
| 10 | Mario hitbox too big (use real ROM boxes) | hitboxes | in ship 67, reviewed | |
| 11 | Airship plays overworld music (NSMBWii) | qa-bughunt | not done (sweep tool only) | |
| 12 | Theme picker slow | theme-picker-lag | not done | |
| 13 | Invisible platforms | (needs his level) | waiting on Anthony | |
| 14 | Mario pushed out from under a block | (needs his level + inputs) | waiting on Anthony | |
| 15 | Crouch-walk removed (Down + Left/Right) | crouch-lock | in ship 66 | |
| 16 | Camera froze in Thwomp Caves | camera-boundary | in ship 66 | |
| 17 | Decorations follow the ground, deleted with it | d7-decor | in ship 66 | |
| 18 | Save As doesn't show in My Levels / keeps the old title | d7-decor | in ship 66 | |
| 19 | UI scale inverted + slivers at the bottom/right | modals-kit | in ship 66 | |
| 20 | Signs auto-talk (needs Press to talk) | modals-kit | in ship 64 | |
| 21 | Yoshi drawn as a cloud | yoshi | in ship 64 | |
| 22 | Blurry cards, green lines on cards | sharp-scale / card-bleed | in ship 64 | |
| 23 | Bob-omb / POW fall through the floor; crates wrong size | batch 32 | in ship 64 | |
| 24 | Challenge Game Over: Main Menu or Continue | modals-kit | in ship 66 | |
| 25 | Adventure world map looks bad (SMB Deluxe map) | ui-design | in ship 67 | |
| 26 | Adventure Shop button (coins buy cards + lives) | ui-design | coding | |
| 30 | UI scale "Medium" looks huge; wants a % slider; "why does it keep changing the values" | modals-kit | coding (claude/ui-scale-percent) | |
| 31 | (AccAppsBlued) Jump sound missing: wall-jump first, then normal jump in every style | queue | queued (paused) | |
| 32 | (AccAppsBlued) Propeller suit: a normal jump lifts like the propeller spin | queue | queued (paused) | |
| 33 | (AccAppsBlued) Galoombas act like normal Goombas | b6-carry (Galoomba carry/throw) | in 20:21 ship; needs installed shot | |
| 34 | (AccAppsBlued) Ice freeze: no ice block, the enemy just stops | queue | queued (paused) | |
| 35 | (AccAppsBlued) NSMBU Dry Bones uses the SMW sprite | queue | queued (paused) | |
| 36 | (AccAppsBlued) SMW goal gate in other styles: Mario/enemies freeze oddly and the stage music restarts; needs a proper clear in every style (with queue job 5) | queue | queued (paused) | |
| 37 | (AccAppsBlued/Anthony) Layering like 7.8: player, enemies, items, goal posts, tiles, effects, Yoshi tongue | queue | queued (paused) | |
| 38 | (AccAppsBlued) Air Spin plays the regular spin sound; needs its own sound | queue | queued (paused) | |
| 39 | (AccAppsBlued) Holding spin does not change spin / air spin height | queue | queued (paused) | |
| 40 | (AccAppsBlued) Liked "the old menu" | - | feedback, kept by design (ours is closer to Demo 2.1, Anthony) | |
| 41 | (AccAppsBlued 10) Android: editor view in NSMBWii/NSMBU fills the screen with a whole sprite sheet (HD sheet over GPU max texture size or wrong atlas rect?) | queue | queued (paused) | |
| 42 | (AccAppsBlued 11) Cheep Cheeps AND Chain Chomps float in mid-air, all styles (gravity/spawn ground check); match 2.1/7.8 | queue | queued (paused) | |
| 43 | (AccAppsBlued 12) Big Mario held shell wrong position (believed fixed: shot or fix per 2.1) | queue | verify (paused) | |
| 44 | (AccAppsBlued 13) Yoshi tongue wrong position (believed fixed; overlaps job 4) | queue | verify (paused) | |
