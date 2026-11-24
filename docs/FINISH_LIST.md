# Finish list: the 54 partial objects, then the open roadmap items

Source: `docs/AUDIT.md` (partial = spawns / draws, but no Mario interaction). Order: batch 1 (Yoshi) first by request, then by
levels using the object (sum in brackets). Batches share code. Run with the `multiverse-finish-loop` skill: it ticks a batch when
it is built, tested, shipped and committed. Done = spawn + update + Mario/world interaction + draw + a test (+ no crash in a real level).
`site/tools/gen_objects.py` flips an object to built only when it is removed from its STUB / PARTIAL tables, so remove each id there.

## Objects

- [x] B1 Yoshi family [24]: Yoshi 8001, Red 8005, Yellow 8006, Blue 8007 (mount, ride, eat, colour abilities; `game/objects/Vehicles.h`, `YoshiEgg.h`)
- [x] B2 Stage gizmos [36]: Camera Boundary 6053, Animated Pixel Art 6044, Pixel Art Wall 6063, Magnet 6059, Crate 6065
- [x] B3 Walkers [24]: Monty Mole 3035, Magikoopa 3041, Rocky Wrench 3036, Rex 3083
- [x] B4 Ghosts + Fish Bone [21]: Boo 3033, Eerie 3085, Stretch 3044, Fish Bone 3034
- [x] B5 Bosses [20]: Bowser Jr. 3032, Boom Boom 3042, Dry Bowser 3082
- [x] B6 Classic variants [16]: Goombrat 3060, Goombud 3074, Aggressive Piranha 3051, Jumping Piranha 3084
- [x] B7 Wearables [10]: Shoe 8004, Clown Car 8003, Buzzy Shell 9001, Spiny Shell 9002
- [x] B8 Weird form [4]: Weird shroom 2026, Weird shroom or Mushroom 2103 (Player must read `WeirdMarioForm`)
- [x] B9 Chuck group [3]: Chargin' Chuck 3031, RugbyBall 3076, Boulder 3075, Pokey 3080
- [x] B10 Heavy Bros [3]: Heavy Boomerang 3077, Heavy Fire 3078, Heavy Ice 3079 (reuse the Bro classes)
- [x] B11 On/Off [2]: On/Off Switch 176, On Block 178, Off Block 183, On/Off Button 6062
- [x] B12 Custom Enemy [2]: Custom Enemy 3068 (run the level's CustomEnemyTemplate)
- [x] B13 Banzai [0]: Banzai Bill 3069, Banzai Bill Blaster 6054
- [x] B14 P blocks [0]: P Block 80, P Block (Inactive) 81 (P-Switch toggles them)
- [x] B15 Block tiles A [0]: Donut 64, Flip 152, Ice 120, Spike 66
- [x] B16 Block tiles B [0]: Death 136, Safe 138, Vertical Line 145, Music Block Tuner 6061

## Non-object roadmap items (after the objects)

- [x] R1 Camera Boundary rules in play + editor (if B2 left anything)
- [x] R2 Auto-scroll (finish) and lighting modes (dark cave, lighthouse)
- [x] R3 Luigi / Toad / Peach as playable characters (+ per-style character limits) [selector, sheets, HUD, power-up limits done; per-character physics not decoded]
- [x] R4 HP mode polish + mini game [HP mode already matches the decomp; the mini game is a shell in the Demo and not in any build we have, so nothing to build]
- [x] R5 Pixel art editor (Manage dialog: draw, not just view / remove)
- [~] R6 Avatar painter + profiles (2019): local profile + avatar painter built; server parts and extended avatars (7.4) not built
- [x] R7 Touch controls (Android) [implemented; not tested on a real device]

## Enemies to make faithful (guessed numbers -> decomp constants)

Correction to the brief: docs/AUDIT.md no longer lists any enemy as "spawn and draw only". B3-B12 gave all 23 of them stomp / hurt /
attack code, but many numbers are `[guess]`, not read from the original. This section replaces the guesses with decomp constants
(movement, attack timers, HP, stomp rules, frames) where the decomp has them. Where the original cannot be recovered (Demo-only
classes with unnamed vtable slots, e.g. Rex, Eerie) the agent says so in docs/object_index.md and leaves the label `[guess]`; nothing is
presented as original when it is not. Each enemy needs a test that checks the recovered numbers. Order: levels using it.

- [x] E1 Bowser Jr. 3032 [11], Boo 3033 [10], Boom Boom 3042 [8], Goombrat 3060 [8]
- [x] E2 Monty Mole 3035 [7], Magikoopa 3041 [7], Fish Bone 3034 [6], Rocky Wrench 3036 [6]
- [ ] E3 Stretch 3044 [5], Aggressive Piranha 3051 [4], Rex 3083 [4], Goombud 3074 [3]
- [ ] E4 Heavy Fire Bro 3078 [3], Chargin' Chuck 3031 [2], Custom Enemy 3068 [2], Dry Bowser 3082 [1]
- [ ] E5 Boulder 3075 [1], Jumping Piranha 3084 [1], Eerie 3085 [0], Rugby Ball 3076 [0]
- [ ] E6 Pokey 3080 [0], Heavy Boomerang Bro 3077 [0], Heavy Ice Bro 3079 [0]
