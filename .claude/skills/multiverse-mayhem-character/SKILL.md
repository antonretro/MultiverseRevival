---
name: multiverse-mayhem-character
description: Build an original or crossover character for Multiverse Mayhem as a real 3D model rendered to pixel art (the Roblox noob method — no rigging), with Mario-compatible animation names, power-up forms and a game costume. Use when Anthony wants a new character (Blubby, Tung Tung Sahur, a mascot), changes to the noob, or "make him 3D / turn around".
---

# 3D-modelled characters

Reference implementation: `tools/animation/art/noob3d.py` (writes `art/Noob<Form>.png/.sprite` + game costume 1003; Revival costumes are 1000+).
Characters in `tools/animation/art/` load before any game art and look the same in every style (`ep.char(name, 'Noob', x)`).

## Recipe
1. Get Anthony's reference into `tools/animation/art/source/` (he can't paste images as files — ask him to save them).
   Match its shapes, colours and face; don't invent the design. (Blubby: blue FELT puppet blueberry, leaf, big eyes,
   toothy grin, red belt, yellow shoes — `art/source/blubby_reference.png`.)
2. Model it from boxes/cylinders/prisms in code (like `box()`, the 12-sided head). Pose with angles per limb
   (`render(yaw, arm_l, arm_r, leg_l, leg_r, out_l, out_r, ...)`), yaw 0 = front, -90 = facing right.
3. Rendering rules that came from Anthony's feedback:
   - True face normals from the rotated corners (limb ends must show when they swing).
   - Per-part outline, rounded corners (shave the corner pixel), bevel per face (light top-left, dark bottom-right,
     NO extra-dark corner pixel), fill gaps between faces (no seam down the face), one bevel around round parts.
   - Roblox characters (R6): legs stay straight and flush under the body in every pose except walk/run swings -
     no leg kicked out in front when jumping, falling, crouching or skidding.
   - Raised arms go up and OUTWARD, never across the face. Frame cell big enough for T-pose / lying down.
   - Anchor = lowest visible row (feet on the ground). Gameplay frames: mostly side-on (yaw about -62) facing right - a front-ish 3/4 view makes the facing unreadable. For a strict 2D look
     (e.g. 64 Mario) render pure side view.
4. Animation names = MarioBig's (Idle, Walk, Run, RunMax, Jump, JumpDown, Skid, Crouch, LookUp, Kick, Climb, Swim,
   Carry*, SpinJump, GroundPound, ...) + extras (Front, Back, Turn, Wave, TPose, Dance, Oof, Shock).
5. Forms (power-ups work on him): Big, Small (smaller unit), Fire (white/red), Star1-3 (flash every 0.07 s).
6. Preview frames at 5-6x on cyan and LOOK at them; then test in a scene + glitch checker.
7. Commit the generator and our own generated art (`git add -f` for `.sprite`). Our art only — never commit Nintendo data.

## Our characters so far
- **Noob** (`art/noob3d.py`): Roblox R6, legs flush, side-on yaw -62; `roblox.Health` bar + `roblox.fall_apart` death;
  `sound_theme = 'Roblox'`.
- **Verity** (`art/verity.py`, from Anthony's references): bright yellow ball, tall oval eyes + long thin smile on the
  side he faces, Talk / Grin (the huge creepy smile) / Happy / Shock / Dance, hops instead of walking; his flat
  cardboard box (VerityBox / VerityBoxOpen). Lore: comes out of a box, asks questions, the face changes to a huge
  smile when you get close. A guy's voice (real clips).
- Props in the 2D world are flat (no 3D sides); only the 3D-modelled characters have depth.

