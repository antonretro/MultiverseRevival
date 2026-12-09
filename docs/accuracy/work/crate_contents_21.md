# Crate (6065, 0x17b1) contents in Demo 2.1, read from the real code

Exe: `recovery/bin/demo2.1/Mario.exe` (md5 f8937c3b). [C] = read from code/data, [I] = inferred.

Class Crate. Vtables: main 00c025ac, second base 00c02574 (at +0xc). The factory is FUN_004cdfc0 case 0x17b1, size 0x170.
The contents are a vector of shared_ptr (8 bytes each) at +0x13c / +0x140 (`param_1[0x4f]` / `[0x50]`).

## 1. Who fills the crate, and when [C]

- **When: once, at play start.** `Stage::OnLoadAfterSelectCharacter` (FUN_0057ec40, the name is in its own log string)
  calls FUN_0058ff30. It also runs for sub-stages through the list at +0x40c. The editor never fills crates.
- FUN_0058ff30 collects every 0x17b1 in the stage event list (+0xb4). For each crate it takes the crate rect
  (vf328, 0x520), shrinks it by 4 px on every side (DAT_00c327b8 = 4.0), and runs FUN_00590150 over four stage lists,
  in this order:
  - +0x90 items (2000-2999)
  - +0x84 enemies (3000-3999)
  - +0xb4 events (6000-6999, so other crates too)
  - +0xc0 8000-8999 (riding objects such as Yoshi, ClownCar and GoombaShoe [I])

  Effects (+0x9c, 5000s) and +0xa8 (4000s) are never scanned. The list-to-range mapping comes from the add-to-stage
  dispatcher FUN_0058e290.
- **Capture test** (FUN_00590150), for each object other than the crate itself:
  - The object's float rect is shrunk by 2 px on every side (DAT_00c326e0).
  - The object is captured when its vf272 (0x440, "can go in a crate") is true **and** that shrunk rect lies
    **completely inside** the crate rect shrunk by 4 px.
  - So this is full containment with 2 + 4 px of slack, not a centre test and not "any overlap".
- **Who can be captured** (vf272 = true, worked out from every main vtable; 99 classes):
  - Every item, coins included: ItemObjectBase, Mushroom, StaticCoin, BigCoin, flowers, suits, SuperStar, YoshiEgg,
    DoorKey, TurtleShell, and so on.
  - Every EnemyObjectBase enemy: Goomba, Koopa, the Bros, Boo, Thwomp, Wiggler, Bowser, CustomEnemy/MetaEnemy, and so on.
  - Bill Blasters / Cannons / BulletBill / CannonBall.
  - Yoshi (all colours), Cloud, ClownCar, GoombaShoe, VehicleObjectBase.
  - The events PSwitch, PowBlock, Spring, LightBlock, FrozenIce, ChainChompStake.
  - Not capturable: the other 140 classes, which include most events and VineLadder.
- **What capture does** (crate second-base vf12 @00503c10, then a list erase):
  - The object's state is saved (`+0x3c = +0x38`), and its state becomes **0x4f** ("in crate").
  - Its position becomes relative: `x -= crate.x` (+0x80), `y -= crate.y` (+0x84).
  - It is pushed onto the crate vector.
  - It is **erased from the stage list** (FUN_004d3b00 plus pop_back), so it no longer ticks or collides there.
  - Crate vf8 @005014f0 still passes the stage pointer on to every content (each content's vf8).
- **Partly overlapping objects are destroyed.** This covers an object that is not captured (not fully inside, or vf272
  false) but whose shrunk rect still overlaps the crate's full rect. If the object's vf254(0x10) says yes ("can be hurt
  by attack kind 0x10"), it gets vf61(0x4a, attack kind 0x10), the attack/kill message:
  - Enemies say yes (EnemyObjectBase @00568be0: yes unless the timers at +0x6c / +0x64 are running).
  - Items and most events say no (@0044e2b0 returns 0), so a half-overlapping item stays where it is.

## 2. Release [C]

- **Only when the crate breaks.** Crate vf61 @005019e0 turns hits (messages 0x33, 0x48, 0x4a with attack kinds) into
  damage:
  - FUN_00502b60(kind) gives the amount, which depends on SubType (+0x168).
  - FUN_00502d60 subtracts it from HP at +0x12c. The factory sets HP to 6. A change in damage picture spawns debris.
  - At HP < 1 the state becomes **0x97**.
- The handler for state 0x97 is vf189 (0x2f4) @005021f0, called from the state switch in FUN_00563c20. On the first
  tick (age +0xe8 == 0) it:
  1. Spawns debris with FUN_00502ee0 (effect 0x13cf pieces).
  2. Releases the contents with FUN_005037c0.
  3. Kills the crate (vf61).
  4. Plays a sound by SubType: 0 → FUN_004dbe20, 1-4 → FUN_00522000 [sound names I].
- **Release FUN_005037c0**, for each content:
  - State is restored (`+0x38 = +0x3c`, `+0x3c = -1`).
  - Position becomes absolute again: `x = (int)(crate.x + x)`, same for y.
  - **Coin 0x7d1 (2001):** vf63 (0xfc)(0xaa) collects it for the player, and object 0x7e7 is spawned at its place
    (FUN_0058d390). It is **not** put back into the stage.
  - **Other items (2000-2999):** vf64 (0x100), then `+0x88 = 0`, then vf61(0x29), the state-0x29 change [I: sprout / pop
    out]. Then the item is put back into the stage (FUN_004606b0).
  - **Enemies, Yoshi/vehicles, events:** nothing special. Old state and absolute position come back, and they are put
    back into the stage as they were.
  - Afterwards the vector is cleared.
- Nothing else calls FUN_005037c0. Contents are never dropped on any other trigger.

## 3. Draw priority [C]

Higher numbers draw on top [I].

| object | slot 320 (0x500) | priority |
|---|---|---|
| Crate | @00503f50 | **0x2e (46)**; 0x22 (34) when the stage flag (+0xd4)->+0xf8 is set; FUN_0056a060 state overrides win |
| Contents (drawn by crate draw vf55 @005015f0) | - | crate priority **- 2 (44)**, so behind the crate. Each is drawn at crate pos + relative pos, through its own vf55. |
| Items | @005b8410 | 0x2f (47); 0x2e in state 0; 0x20 while in state 0x26/0x27 |
| Enemies | @005ade80 | 0x3b (59) |
| Mario | @005e8bd0 | 0x43 (67); 0x1d in pipe states 0x2b-0x2e; 0x50 in state 0x46 |
| EventObjectBase default | @004f62d0 | 0x2e |

## 4. Does anything else hold contents? **No.** [C]

- 0x178a = **PowBlock** (ctor FUN_004d1190), 0x179f = **RedPowBlock**, 0x17a0 = **YellowPowBlock**.
- They share Crate's special cases only in collision code:
  - FUN_004686a0 (l.71473): an overlap is ignored when the vertical overlap is 0..2 px.
  - FUN_0047dd70 (l.87612): hits these four with message 0x4a when they overlap and vf254 allows it.
- None of them holds contents:
  - Their objects are 0x130 / 0x134 bytes, smaller than the crate's +0x13c vector.
  - Only FUN_0058ff30 fills containers, and it only collects 0x17b1.
  - Only Crate's second-base vf12 (@00503c10) does the relative push.
