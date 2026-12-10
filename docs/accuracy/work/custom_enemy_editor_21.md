# Custom enemy editor: Demo 2.1 against ours

Sources [C]: `MarioMapEditor.exe` (2.1) strings (UTF-16), the property-grid builder at 0x430600-0x432a80, the option
pointer tables at 0xc98c78-0xc98df0, the show/hide function at 0x550fa0-0x551b30, the load clamps at 0x550a40-0x550d90.
`Mario.exe` carries the same grid code and names the group `Base` (`_global.c` l.5870+). 7.8 was not needed.

Window [C]: dialog "Manage CustomEnemy Template v0.1": template list, property grid (MFC), Save, Cancel.
Save format [C]: `CustomEnemyTemplate` list (by `ID`), `Texture` (pictures); enum values are indices. Placed objects often
carry the keys themselves with no `TemplateID` (e.g. "Stardust fields" 1540911881357758557).

Grid groups, in order [C]: Base, Walk, Jump, Fly, Swim, Appearance, Attack, Interaction, Transformation.
Ours: Base, Appearance, Attack, Interaction, Transformation, Sounds (ours): Walk/Jump/Fly/Swim rows sit inside Base.

| Group | Key | Type | 2.1 default | Ours (missing key) | 2.1 range | Ours range | State |
|---|---|---|---|---|---|---|---|
| Base | TemplateID / ID | text | - | - | | | same |
| Base | BehaviorPreset | enum | 1 Undefined (on a placed object) | 0 Custom | | | default differs; template default [unproven] |
| Base | Behavior | enum | 2 Walk | 2 | | | same |
| Base | HitBoxWidth / Height | int | -1 (auto) | 16 | -1..64 | 1..128 | differs; meaning of -1 [unproven] |
| Base | AIUpdateFrequency | int | 1 | 5 | ..180 | 1..60 | differs |
| Base | Brightness | int | 0 | missing | | | missing |
| Base | CanPlayerStandOn / CanHurtPlayer | bool | no / yes | no / yes | | | same |
| Base | ShowHPBar | bool | yes | no | | | differs |
| (enemy) | HP | int | 1 | 100 | 1..200 | 1..99999 | differs; damage per hit [unproven] |
| (enemy) | PowerUp | bool/int | no | 0 | | 0..99 | differs (online levels write `true`) |
| Walk | WalkStyle | enum | 0 | 0 | | | same |
| Walk | WalkSpeed | float | 0.5 | 0.5 | 0.01..3 | 0..4 | range differs |
| Jump | JumpStyle | enum, 10 | 0 | 0 | | | 7 "When player jumps", 8 "When near", 9 "When hit wall": on claude/customenemy-21 |
| Jump | JumpSpeed | float | 3.0 | 3.0 | 1..5 | 0..12 | range differs |
| Fly | FlyStyle | enum, 9 | 0 | 0 | | | same |
| Fly | FlySpeed | float | 1.5 | 1.0 | | 0..16 | differs |
| Fly | FlyAngle | float | 0 | 0 | | -360..360 | same |
| Fly | FlyWaveFrequency | float | 10 | 0.75 | | 0..20 | differs; unit [unproven] |
| Fly | FlyWaveAmount | float | 30 | 16 | | 0..256 | differs |
| Fly | FlyDistance | float | 104 | 0 | 8..600 | 0..4096 | differs |
| Swim | SwimStyle | enum | 1 Walk | 0 None | | | differs (we do not run it) |
| Appearance | AbleToFlip | bool | yes | yes | | | same |
| Appearance | WingPosition | enum | 1 Single | 0 None | | | differs |
| Appearance | RollingStyle | enum | 0 | 0 | | | same |
| Appearance | RollingSpeed | float | 5.0 | 0 | | 0..16 | differs |
| Appearance | PixelArtDelay | int | 16 | 16 | | 1..120 | same |
| Appearance | PixelArtID, -Walk, -Jump, -Throw | picture list | empty | empty | | | same |
| Appearance | Winged | bool | not in this grid | no | | | ours keeps it |
| Attack | Weapon | enum | 0 | 0 | | | same |
| Attack | WeaponInterval / WeaponChance | int | 3 / 50 | 0 / 100 | | | differs |
| Interaction | CanBeEaten / CanInteractWithEnemies | bool | yes / yes | yes / no | | | differs |
| Interaction | OnStomp | enum | 4 Damaged | 0 None (new template: 3) | | | differs |
| Interaction | OnHitSpinJump | enum | 5 Die w/ smoke | 0 | | | differs |
| Interaction | OnHitFireBall, IceBall, Boomerang, Shell, Object, OnDie | enum | 0 | 0 | | | same |
| Transformation | TransformCondition, -Value, TransformID, -KeepPowerUp | | 0, 0, empty, no | same | | | same |
| Transformation | TransformDelay | int | 36 | 0 | | 0..3600 | differs |

Rows 2.1 hides [C] (ours shows every row):
- BehaviorPreset not Custom: Behavior, Walk, Jump, Fly, Attack, Interaction.
- Behavior Static: Walk, Jump, Fly, walk and jump pictures. Stand: Walk, Fly, walk picture. Walk: Fly. Fly: Walk, Jump, walk and jump pictures.
- FlyWaveAmount / Frequency unless FlyStyle is Wave; FlyDistance unless Patrol.
- JumpSpeed when JumpStyle None; RollingSpeed when Never; WingPosition unless Winged; Interval / Chance when Weapon None.
- TransformCondition None: Value, Delay, ID. Face each other / Look away: Value.

## Ours: "Edit custom enemy"
Right-click a placed custom enemy (menu row) or its Custom palette tile. Opens its settings and picture: its template (by
`TemplateID`, else one with the same values) with its own keys on top. Save updates every placed copy and keeps the
object's keys, so the original still reads the level.
