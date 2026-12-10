# Custom Enemy definition (type 3068) as plain JSON

One custom enemy definition is one JSON object: an entry of the level's `CustomEnemyTemplate` array, or the keys on a placed
`Enemy` object with `"Type": 3068` (object keys win over its `TemplateID` template). This is the exact data the Demo 2.1 editor
saves; nothing is renamed or re-encoded. Code: `game/objects/CustomEnemy.h` (`customEnemyDefinitionToJson`,
`customEnemyDefinitionFromJson`, `readCustomEnemyDefinition`, `writeCustomEnemyDefinition`); tests: `tests/batch3_objects_test.cpp`
(`customEnemyDefinitionJson`). Level load / save never goes through these helpers, so 2.1 stages keep every byte.

Evidence (Demo 2.1 `Mario.exe`, Ghidra export `E:\mvr_decomp\export\MarioDemo21\decomp\_global.c`):

- **Key -> field**: the loader `FUN_0049d0f0` (l.110194-110450) pairs each key with a field offset (listed below).
- **Type, editor default, option list**: the property grid builder (l.5800-6640). Row type 3 = int, 4 = float, 0xb = bool,
  0x10001 = text. Every number row has the grid's spin range -1024..1024 (`0xfffffc00` / `0x400` beside each row) [I: that pair is
  the range].
- **Option lists**: wide-string pointer tables at `0xc9c808..0xc9c978` (read with `pefile`; listed in `CustomEnemy.h`).
- **Runtime clamp**: `HP` is clamped to 1..200 when the enemy spawns (`FUN_004ae480` l.124560) [C]; ours does not clamp yet.

"2.1 default" = the value the 2.1 editor gives a new custom enemy. "Ours if absent" = what `resolveCustomEnemy` uses when the key is
missing (where it differs, the reason is in `CustomEnemy.h`).

## Keys

| Key | Type | Range / values | 2.1 default | Ours if absent | Field | Meaning |
|---|---|---|---|---|---|---|
| `ID` | text | | | | | Template name (templates only) |
| `TemplateID` | text | an `ID` in `CustomEnemyTemplate` | | | +0x2fc | Placed enemy: the template it uses |
| `BehaviorPreset` | int | 0 Custom, 1 Undefined, 2 Goomba, 3 Goombrat, 4 Hammer Bro, 5 Bullet Bill, 6 Nipper Plant, 7 SkipSquek, 8 Spike SkipSquek | 1 | 0 | +0x14c | 2..8 overwrite the behaviour keys at spawn (table below) |
| `Behavior` | int | 0 Static, 1 Stand, 2 Walk, 3 Fly | 2 | 2 | +0x150 | Movement state it starts in |
| `HitBoxWidth` | int | 1..1024 (-1 = picture size) | -1 | 16 | +0x154 | Box width, px |
| `HitBoxHeight` | int | 1..1024 (-1 = picture size) | -1 | 16 | +0x158 | Box height, px |
| `AIUpdateFrequency` | int | 1..1024 | 1 | 5 | +0x15c | Ticks between chase decisions |
| `Brightness` | int | -1024..1024 | 0 | (not read) | +0x160 | Picture brightness |
| `CanPlayerStandOn` | bool | | false | false | +0x164 | Solid top Mario can ride |
| `CanHurtPlayer` | bool | | true | true | +0x165 | Side touch hurts |
| `ShowHPBar` | bool | | true | false | +0x178 | HP bar over it |
| `AbleToFlip` | bool | | true | true | +0x179 | Picture mirrors while heading left |
| `Winged` | bool | | false | false | +0x7d | Has wings; needed by JumpStyle 3 / 4 |
| `WingPosition` | int | 0 None, 1 Single, 2 Double | 1 | 0 | +0x17c | Wing drawing |
| `RollingStyle` | int | 0 Never, 1 When on ground (constant speed), 2 When on ground (dynamic speed), 3 On air + fixed on ground, 4 Always | 0 | 0 | +0x1bc | Picture rotation |
| `RollingSpeed` | float | 0..1024 | 5.0 | 0 | +0x1c0 | Rotation / roll speed |
| `WalkSpeed` | float | 0..1024 | 0.5 | 0.5 | +0x1c8 | px a tick |
| `WalkStyle` | int | 0 Stupid, 1 No fall, 2 Chase player, 3 Chase player (Smooth) | 0 | 0 | +0x1cc | Walk rule |
| `JumpStyle` | int | 0..9, see below | 0 | 0 | +0x1d0 | When it jumps |
| `JumpSpeed` | float | 0..1024 | 3.0 | 3.0 | +0x1d4 | Take-off speed, px a tick |
| `FlyStyle` | int | 0 None, 1 Straight, 2 Wave, 3 Chase player (Smooth) (Horz), 4 Chase player (Rough), 5 Chase player (Smooth), 6 Chase player (HomingBill), 7 Patrol, 8 Chase player (HomingBill-Rolling) | 0 | 0 | +0x1d8 | Fly rule |
| `FlyAngle` | float | degrees | 0 | 0 | +0x1dc | Straight / Patrol direction |
| `FlySpeed` | float | 0..1024 | 1.5 | 1.0 | +0x1e0 | px a tick |
| `FlyWaveFrequency` | float | | 10.0 | 0.75 | +0x1e4 | Wave rate |
| `FlyWaveAmount` | float | | 30.0 | 16 | +0x1e8 | Wave height, px |
| `FlyDistance` | int | 0..1024 | 104 | 0 | +0x1f4 | Out-and-back distance, px |
| `SwimStyle` | int | 0 None, 1 Walk, 2 CheepCheep, 3 Red CheepCheep, 4 Blooper | 1 | 0 | +0x208 | Water rule (read only in ours) |
| `Weapon` | int | 0 None, 1 Hammer, 2 FireBall, 3 IceBall, 4 Bobomb, 5 Shell, 6 FlyingFireBall | 0 | 0 | +0x20c | What it throws |
| `WeaponInterval` | int | 0..1024 | 3 | 0 | +0x210 | Seconds between tries |
| `WeaponChance` | int | 0..100 | 50 | 100 | +0x214 | % per try |
| `CanBeEaten` | bool | | true | true | +0x218 | Yoshi may eat it |
| `CanInteractWithEnemies` | bool | | true | false | +0x219 | Touches other enemies |
| `OnStomp` | int | 0 None, 1 Hurt attacker, 2 Paralyzed, 3 Squashed, 4 Damaged, 5 Die w/ smoke, 6 Flip over | 4 | 0 | +0x21c | Stomped |
| `OnHitSpinJump` | int | same list | 5 | 0 | +0x220 | Spin-jumped |
| `OnHitFireBall` | int | 0 Damaged, 1 Pushed, 2 Paralyzed, 3 Immune (4 = killed outright, presets only) | 0 | 0 | +0x22c | Fireball |
| `OnHitIceBall` | int | 0 Frozen, 1 Evaporate, 2 Immune | 0 | 0 | +0x230 | Ice ball |
| `OnHitBoomerang` | int | as OnHitFireBall | 0 | 0 | +0x234 | Boomerang |
| `OnHitShell` | int | as OnHitFireBall | 0 | 0 | +0x238 | Shell |
| `OnHitObject` | int | as OnHitFireBall | 0 | 0 | +0x23c | Thrown object |
| `OnDie` | int | 0 Normal, 1 Smoke, 2 Bobomb | 0 | 0 | +0x240 | Death effect |
| `PixelArtID` | text | comma list of picture IDs | "" | "" | +0x2c0 | Base pictures |
| `PixelArtID-Walk` | text | comma list | "" | "" | +0x180 | Walk pictures |
| `PixelArtID-Jump` | text | comma list | "" | "" | +0x194 | Jump pictures |
| `PixelArtID-Throw` | text | comma list | "" | "" | +0x1a8 | Throw pictures |
| `PixelArtDelay` | int | 1..1024 | 16 | 16 | +0x2b8 | Ticks per picture |
| `TransformCondition` | int | 0 None, 1 After certain HP, 2 After certain frame, 3 Nearer than pixel, 4 Farther than pixel, 5 Face each other, 6 Look away | 0 | 0 | +0x248 | When it transforms |
| `TransformConditionValue` | int | -1024..1024 | 0 | 0 | +0x24c | The condition's number |
| `TransformDelay` | int | 0..1024 | 36 | 0 | +0x250 | Ticks the condition must hold |
| `TransformID` | text | an `ID` | "" | "" | +0x254 | Template it turns into |
| `TransformKeepPowerUp` | bool | | false | false | +0x244 | Keeps `PowerUp` |
| `HP` | int | 1..200 (clamped at spawn) | 1 | 100 | +0x128 | Hit points |
| `PowerUp` | int | item type | 0 | 0 | +0x7c | Item it carries |
| `MVR_Gravity` | float | 0..2 | (ours) | 0.15 | | Ours: fall acceleration; 2.1 ignores it |
| `MVR_SoundStomp` / `MVR_SoundHit` / `MVR_SoundDie` / `MVR_SoundJump` / `MVR_SoundShoot` | text | sound name | (ours) | "" | | Ours: sound per event; 2.1 ignores them |

Unknown keys are kept as they are by `readCustomEnemyDefinition` (a later editor may add keys). The writer
`customEnemyDefinitionToJson` writes every 2.1 key and the `MVR_` keys only when they differ from the defaults, so a 2.1 template
written back has no extra keys.

## JumpStyle (all [C], Demo 2.1)

A jump can only start in the stand / walk state (on the ground). The stand update `FUN_004b2180` (l.127084) and walk update
`FUN_004b2370` (l.127199) switch on JumpStyle; the take-off is `FUN_004b1790` case 7 (l.126716); the jump tick `FUN_004b2c30`
(l.127612) adds gravity 0.15 a tick (`DAT_00c325a8`) capped at 4.0 (`DAT_00c327b8`); landing is `FUN_004b44b0` (l.128782). No
sound is played on take-off. "State timer" = ticks since it landed / spawned (+0xe8) [I].

| # | Name | Starts a jump when | Take-off |
|---|---|---|---|
| 0 | None | never | |
| 1 | Goomba | state timer > 8 | two hops at JumpSpeed / 3.0 (`DAT_00c3275c`), then one at JumpSpeed, repeating |
| 2 | Koopa | state timer > 8 | JumpSpeed |
| 3 | Goomba (only works with Winged) | `Winged` is set (again the moment it lands) | as 1 |
| 4 | Koopa (only works with Winged) | `Winged` is set | JumpSpeed |
| 5 | Bowser Jr. | state timer > 160 | 4-step cycle: hop backward (vx +-1.0), hop forward, hop a random way, straight up at JumpSpeed / 3 * 5 (`DAT_00c327cc`); winged, a full-speed hop is 1.0 lower |
| 6 | HammerBro | state timer > 95, then 50/50: up, or down when the floor is one tile thick with ground 2..6 tiles under it (`FUN_004b2a40`) | up: JumpSpeed; down: JumpSpeed * 0.5 (`DAT_00c325e4`), passing through the floor until 32 px below the take-off (`DAT_00c32888`) |
| 7 | When player jumps | the player is rising (vy < 0) and not on the ground (`FUN_004b7c80`, l.131533) | JumpSpeed |
| 8 | When near | the player's position is within 32.0 px (`DAT_00c32888`, `FUN_004b7de0`, l.131648) | JumpSpeed |
| 9 | When hit wall | its walk meets a wall ahead while on the ground (`FUN_004b59e0`, l.129802): it jumps instead of turning. If the previous jump landed at the take-off height less than 4.0 px away, it turns this time instead | JumpSpeed, keeps its walk speed toward the wall |

Before this port ours had 8 entries, called 3 / 4 "Goomba (Winged)" / "Koopa (Winged)" (and drew wings for them), had a guessed
"Copy player" at 7 that copied Mario's vertical speed, and no 8 / 9.

## BehaviorPreset (all [C], `FUN_004b07a0`, l.126121-126218)

Applied when the enemy spawns (`FUN_004ae480` l.124560) and when the editor changes the preset (`FUN_0049db30` l.110731). Then the
editor hides the Walk / Jump / Fly / Interaction / Attack / Behavior rows (`FUN_0049e230` l.110980). Keys not listed keep their
stored value (JumpSpeed except Hammer Bro, WalkSpeed, HP, pictures, transform...). Ours keeps the saved keys in the spec and applies
the preset in the `CustomEnemy` constructor (`applyBehaviorPreset`).

| Key | 2 Goomba | 3 Goombrat | 4 Hammer Bro | 5 Bullet Bill | 6 Nipper Plant | 7 SkipSquek | 8 Spike SkipSquek |
|---|---|---|---|---|---|---|---|
| Behavior | 2 Walk | 2 Walk | 1 Stand | 3 Fly | 1 Stand | 1 Stand | 1 Stand |
| WalkStyle | 0 Stupid | 1 No fall | | | | | |
| JumpStyle | 0 | 3 | 6 HammerBro | | 8 When near | 7 When player jumps | 7 |
| JumpSpeed | | | 5.0 | | | | |
| FlyStyle | 0 | 0 | 0 | 1 Straight | 0 | 0 | 0 |
| FlyAngle / FlySpeed | | | | 0 / 1.5 | | | |
| WingPosition | 2 | 2 | 1 | 1 | 2 | 1 | 1 |
| Weapon | 0 | 0 | 1 Hammer | 0 | 0 | 0 | 0 |
| OnStomp | 3 Squashed | 3 | 3 | 4 Damaged | 1 Hurt attacker | 4 Damaged | 1 Hurt attacker |
| OnHitSpinJump | 5 Die w/ smoke | 5 | 5 | 4 Damaged | 0 None | 4 Damaged | 0 None |
| OnHitFireBall | 0 | 0 | 0 | 3 Immune | 3 Immune | 0 | 0 |
| OnHitIceBall / Boomerang / OnDie | 0 / 0 / 0 | same | same | same | same | same | same |
| OnHitShell | 0 | 0 | 0 | 0 | 3 Immune | 0 | 0 |
| OnHitObject | 4 (killed) | 4 | 4 | 4 | 0 Damaged | 4 | 4 |

The preset also sets two fields no key reads (+0x224, +0x228: 4, or 0 / 1 for Nipper Plant); ours does not keep them.
