# PixelArtWall (6063) in Demo 2.1, read from the real code

Exe: `recovery/bin/demo2.1/Mario.exe` (md5 f8937c3b). [C] = read from code/data, [I] = inferred.

## Why it looked "missing"

The 2.1 export only made per-class files for MFC/std namespaces. Every game class (PixelArtWall, Goomba, ...) has its
methods as plain `FUN_xxxxxxxx` in `decomp/_global.c`, so nobody knew which ones were PixelArtWall's. The methods were
never missing; they were unattributed. A vtable walk now joins every RTTI vtable slot to its function (see "Gap stats").

PixelArtWall derives from **PixelArt** (6040), which is EventObjectBase + PixelArtAttachable (mixin at +0x12c) [C]:

| vtable | object offset | slots | role |
|---|---|---|---|
| 00c01ec8 | +0x0 | 359 | main (EventObjectBase) |
| 00c02468 | +0xc | 13 | second base |
| 00c01ea4 | +0x12c (`puVar6[0x4b]`) | 8 | PixelArtAttachable |

What PixelArtWall changes compared with PixelArt (vtable 00bfc79c) [C]:
vf0 dtor @00500cc0, vf1 property list @00500a10, vf2/vf6 class info @00500a00/@005009f0, vf5 editor property hide
@00501270, **vf55 draw @00500d20**, **vf332 size @00500f70**, vf351 resize flags @004f2960 (returns 0xf0, same as Crate,
Wind, Rain, MapObjectSolid), vf352 editor resize @00501030, vf354 property clamps @005010a0.
Shared with PixelArt / PixelArtAnimation: **vf40 tick = Behavior @004f6720**, vf58 editor draw @004f6920, vf334
Brightness getter @004f6e30, vf357 editor range circles @004f6960, vf358 @004f6bb0, second-base vf6 "troll" check @004f6bd0.

## Fields (property list vf1 @00500a10, factory FUN_004cdfc0 case 0x17af) [C]

| key | offset | default (factory / attachable ctor FUN_005af700) |
|---|---|---|
| PixelArtID | +0x13c (NaString, attachable [4]) | empty |
| IsFront | +0x17a byte | 0 |
| Opacity | +0x154 | 100 |
| Scale | +0x150 | 2 |
| FlipH / FlipV | +0xf0 / +0xf1 bytes | 0 / 0 |
| Angle | +0xa0 (EventObjectBase) | 0 |
| Behavior | +0x17c | **0 = "Fade if near"** |
| Brightness | +0x180 | 0 |
| Width / Height | +0x184 / +0x188 | 1 / 1 |
| Delay / Loop / AnimationBase | +0x134 / +0x138 byte / +0x130 | 16 / 1 / 1 |

Runtime: +0x158 = current alpha in percent (attachable [0xb], starts 100), +0x179 byte = hidden (blink), +0x178 byte =
"able to troll" flag (factory 1), +0x168 = picture list mode, factory 1 (whole PixelArtID list is used).

Editor clamps (vf354 @005010a0) [C]: Scale 1..4 (draw clamps again to 1..16), Opacity 50..100, Behavior 0..5.
Editor (vf5 @00501270): Delay / Loop / AnimationBase / Animation are hidden unless PixelArtID has 2 or more IDs.

## 1. Solid? **No.** [C]

- Object collision asks vf247 (0x3dc, "solid on side n", used by the object sweep FUN_00561b80 and Mario code
  FUN_0060ada0) and vf246 (0x3d8). PixelArtWall keeps the EventObjectBase versions: @005c90d0 returns byte +0x128,
  @005c90c0 returns byte +0x129.
- Factory case 0x17af writes `*(short*)(obj+0x128) = 0`, so both are 0. Nothing in its own methods sets them.
  Crate (case 0x17b1) by contrast sets +0x128 = 1 and +0x129 = 1, and overrides vf247 with @00503db0.
- vf252 (0x3f0) and vf255 (0x3fc) return 0 (@0044e200) where EventObjectBase returns 1. PixelArt does the same.
- The behavior name "Fade if near & able to troll" fits: it is a fake wall that you walk through. Revival treats it as
  solid (`GizmosBatch4.h`, batch3_objects_test "3 x 2"), which is wrong for 2.1.

## 2. Size, anchor, drawing [C]

- Size (vf332 @00500f70): 16 x 16 when there is no picture; otherwise
  `W = Width * Scale * picW`, `H = Height * Scale * picH`, from the first picture.
- Rectangle (EventObjectBase vf328 @00483ed0): position (+0x80, +0x84) is **X centre, Y bottom**:
  `left = x - W/2`, `right = x + W/2 - 1`, `top = y - H + 1`, `bottom = y`.
- Draw (vf55 @00500d20), skipped while +0x179 (hidden) is set:
  - The picture is the attachable's current frame (attachable vf7).
  - Scale is clamped to 1..16. Tile size is `tw = Scale * picW`, `th = Scale * picH`.
  - The picture is drawn Width x Height times. Tile (col, row) is drawn at
    `X = left + col*tw + tw/2` and `Y = top - 1 + (row+1)*th`, where (left, top) is the int rect from vf326. So each
    tile is anchored at its own bottom centre, and the last row lands on the object's bottom.
  - Each tile is drawn with flipH +0xf0, flipV +0xf1, scale x/y = Scale, and rotation = Angle (+0xa0). Each tile
    turns about its own anchor [I].
  - Colour is `caller colour & ((alpha*255/100) << 24 | 0xffffff)`, where alpha is +0x158.
  - Layer is 0x20, or 0x4c when IsFront is set.

## 3. Behavior (tick vf40 @004f6720) [C]

Option strings (table PTR_u_Fade_if_near_00c9cfcc): 0 "Fade if near", 1 "Fade if near & able to troll",
2 "Disappear with smoke if near", 3 "Blinking forever", 4 "Do nothing", 5 "Appear if near".

Each tick first sets alpha = Opacity. **d** = vf313 @00569cc0 is the distance from the player to the object:
- 0 if their rectangles overlap.
- Otherwise `d = |centre_obj - centre_player| - (objW + objH)/4 - (plW + plH)/4` (pixels, float).

| # | rule |
|---|---|
| 0 Fade if near (default) | FUN_004f6da0: if d < 150: `alpha = clamp((d - 50) * 0.5 + 50, 0, 100) / 100 * Opacity`. That is 25% of Opacity at d = 0 and 100% at d >= 150. |
| 1 ... & able to troll | Same fade, but only when +0x178 is set; otherwise alpha stays at Opacity. +0x178 is set by @004f6bd0 (second base vf6, through vf358): it scans the tiles under the rect (`floor((l+2)/16) .. floor((r-2)/16)`, same for y). The flag is set if any tile there is empty, or is tile kind 0x42/0xb0/0xb2/0xb3/0xb6/0xb7 [kinds I], i.e. the wall hides a way through. |
| 2 Disappear with smoke if near | If d < 32, it spawns smoke and is killed (vf61(0xaa, 0)) and gone for good. The smoke is FUN_005a8610 (effect 0x13bf) when the rect is 16 px wide or less, otherwise FUN_005a8920 (effect 0x1391, a bigger puff) [effect names I]. |
| 3 Blinking forever | If the age counter +0xe8 != 0: hidden = (age % 32) < 16, so 16 ticks off and 16 ticks on, starting hidden. |
| 4 Do nothing | Always Opacity. |
| 5 Appear if near | d < 20: alpha = Opacity. 20 <= d < 70: `f = clamp(2*(d-20), 0, 100)`, `alpha = 100 - f/100*Opacity` (quirk: jumps to 100 at d = 20, not Opacity). d >= 70: alpha = 0. |

The editor draws range circles for Behavior 5 only (vf357 @004f6960): blue dots every 10 degrees, red every 30.

Constants [C]: DAT_00c32920 = 150, _DAT_00c328ac = 50, DAT_00c325e4 = 0.5, DAT_00c328ec = 100,
DAT_00c32888 = 32, DAT_00c3283c = 20, DAT_00c328c0 = 70.

## 4. Brightness and Angle [C]

- **Brightness** (+0x180, vf334 getter @004f6e30) is not used in drawing. It makes the object a light source:
  - The light pass @005840b0 takes every live object whose vf334 is > 0 (and vf234 is false).
  - For each rect from vf329 (0x524), it pushes a light at the rect centre, in screen space, with strength = Brightness.
  - This is the dark-level lighting. 0 = no light.
- **Angle** (+0xa0) is passed straight to the sprite draw as the rotation of each tile. It does not change the
  collision rect (and the wall is not solid anyway).

## What Revival should change (not done in this branch)

1. Make 6063 not solid.
2. Use the X-centre / Y-bottom position, and draw each tile anchored at its bottom centre.
3. Add Behavior 0..5 with the numbers above. The default is Fade if near.
4. Brightness = light source.
5. Clamp Scale to 1..4 and Opacity to 50..100 in the editor.

## Gap stats (Demo 2.1 export)

Made by `recovery/tools/ghidra_scripts/ExportMissingVtables.java` (run read-only by `run_missing_vtables.ps1`) and
`recovery/tools/vtable_classes.py`:

- 1208 RTTI vftables, 955 classes, 120,247 slots walked. The walk stops at the next label, or at a pointer that is
  really UTF-16 text.
- **446 game classes** had no per-class decomp file. Their methods were only anonymous `FUN_` in `_global.c`. Each one
  now has `decomp/_vtables/<Class>.c`: the slot table, plus the bodies of functions used by 6 classes or fewer.
- **27 slot targets were not functions at all** in the Ghidra project. All 27 were created and decompiled into
  `decomp/_missing_vtables.c`, with 0 failures:
  - 9 game: EffectPop vf319, Trampolin vf319, PixelArtNPC vf353, and ClownCar vf319/324/353/416/419/423.
  - 18 MFC.
- 2 slots point inside an existing function (CByteArray vf5 and one std lambda; library code, left as is).
- 1 function in the original `_global.c` says DECOMPILE FAILED.
- New files sit next to the old ones, which were not changed: `vtable_slots.tsv`, `vtable_methods.tsv`,
  `classes_vtables.tsv`, `functions_missing.tsv`, `functions_all.tsv`.
