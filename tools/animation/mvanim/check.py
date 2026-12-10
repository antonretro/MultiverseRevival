"""Glitch checker: scans an episode frame by frame (cheap, no rendering) for the problems Anthony has spotted, so they
are caught before a render instead of by viewers. Every render runs it and prints the report; get it to 0.

  overlap         two characters standing inside each other
  bubble          a speech bubble covering someone else
  caption         a caption covering a character
  scenery         a character's body inside a block, pipe, ledge or the ground (walking through things)
  wrong_way       a character moving one way while facing the other (moonwalking)
  rotated         a character left tilted / upside down after a spin
  hud             a caption on top of the HUD counter
  caption_edge    a caption running off the screen edge
  bubble_offscreen a bubble for someone who is off screen
  bubble_scenery  a bubble drawn over blocks / bricks
  hud_covers      a character behind the HUD counter or the Shorts title banner
  unreachable_pickup a coin/power-up vanishing next to someone it isn't touching (e.g. too high for Small Mario)
  edge_lurk       a character standing still half cut off by the screen edge (they should be in the shot or out)
  flicker         a character popping out of view and back in at the screen edge (camera wobble)
  bubble_overlap  two speech bubbles on top of each other
  lying_turn      someone lying on the ground (Oof, Dead...) flips round
  Also: pose, floating, style_sprite, slow_walk, offscreen_event, bump_contact, stomp_contact, speaker_offscreen,
  looks_away, talks_away, throw_facing, voice_too_long, camera_jump, too_close, ride_contact (see each function).
  Framing rules (auto_frame, conversations, bubbles): tools/animation/README.md "Production rules".

Intentional moments (stomp, carry, bumping an enemy, a crowd gag) are marked in the script:
  ep.allow_overlap(t0, t1)            -> overlap, bubble, caption
  ep.allow(t0, t1, 'scenery', ...)    -> any kinds

    python -I -c "import sys; sys.path[:0]=['episodes','.']; import ep03_noob as E, mvanim.check as C; C.report(E.build(False)[0])"
"""
import math, os
from . import text as X

BODIES = ('char', 'enemy')
MIN_DUR = {'rotated': 1.2, 'wrong_way': 0.4, 'unreachable_pickup': 0, 'scenery': 0, 'pose': 0.3, 'floating': 0.4, 'style_sprite': 0, 'slow_walk': 0, 'offscreen_event': 0, 'bump_contact': 0, 'speaker_offscreen': 0.2, 'looks_away': 0, 'stomp_contact': 0, 'talks_away': 0, 'camera_jump': 0, 'voice_too_long': 0, 'throw_facing': 0, 'ride_contact': 0, 'edge_lurk': 0, 'flicker': 0, 'bubble_overlap': 0, 'bubble_shake': 0, 'speaks_away': 0, 'lying_turn': 0}      # how long a problem must last to count (default 0.6 s)


def _area(r):
    return max(0.0, r[2] - r[0]) * max(0.0, r[3] - r[1])


def _inter(a, b):
    return (max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3]))


def _screen_box(ep, t, a):
    x0, y0, x1, y1 = a.bounds(t, tight=True)
    sx0, sy0 = ep.to_screen(t, x0, y0)
    sx1, sy1 = ep.to_screen(t, x1, y1)
    return sx0, sy0, sx1, sy1


def _on_screen(ep, box):
    W, H = ep.out
    return box[2] > 0 and box[0] < W and box[3] > 0 and box[1] < H


def _allowed(ep, t, kind):
    if kind in ('overlap', 'bubble', 'caption') and any(t0 <= t < t1 for t0, t1 in getattr(ep, 'overlap_ok', [])):
        return True
    return any(t0 <= t < t1 and (not ks or kind in ks) for t0, t1, ks in getattr(ep, 'allowed', []))


def _riding(a, t):
    return any(t0 <= t < t1 for t0, t1, *_ in a.attached)


def _hud_boxes(ep, t):
    """Where Episode._hud draws its pills (same maths)."""
    from .core import _step, STYLE_NAMES
    if not _step(ep.hud_on, t):
        return []
    W, H = ep.out
    portrait = H > W
    size = int(H * (0.03 if portrait else 0.04))
    margin = int(H * 0.03)
    top = int(H * (0.17 if portrait else 0.03))
    lab = X.counter(f'{ep.hud_label}: {_step(ep.jumps, t)}', size)
    boxes = []
    if portrait:
        boxes.append((W / 2 - lab.size[0] / 2, top, W / 2 + lab.size[0] / 2, top + lab.size[1]))
        top += lab.size[1] + 6
    else:
        boxes.append((margin, top, margin + lab.size[0], top + lab.size[1]))
    if ep.hud_style:
        p = X.pill(STYLE_NAMES.get(ep.theme_at(t), str(ep.theme_at(t))), int(size * 0.8))
        if portrait:
            boxes.append((W / 2 - p.size[0] / 2, top, W / 2 + p.size[0] / 2, top + p.size[1]))
        else:
            boxes.append((W - p.size[0] - margin, top, W - margin, top + p.size[1]))
    return boxes


def _solids(ep, t):
    """World boxes of solid scenery near the action: level tiles + block actors."""
    lv = ep.level_at(t)
    cells = set()
    if lv is not None:
        for y in range(lv.h):
            row = lv.grid[y]
            for x in range(lv.w):
                if row[x]:
                    cells.add((x, y))
    blocks = [a for a in ep.actors if a.kind == 'tile' and a.visible(t)]
    return cells, blocks


def scan(ep, step=0.2, body_overlap=0.35, cover=0.25):
    """Returns a list of (t, kind, what) problems."""
    out = []
    W, H = ep.out
    t = 0.0
    while t < ep.length:
        branding = any(o[0] <= t < o[1] and o[3] >= 85 for o in ep.overlays)   # logo, TBC, end screen
        if branding or any(t0 <= t < t1 for t0, t1 in ep.freeze):
            t += step
            continue

        def flag(kind, what):
            if not _allowed(ep, t, kind):
                out.append((t, kind, what))

        vis = [a for a in ep.actors if a.visible(t) and a.alpha(t) > 0.5]
        bodies = [a for a in vis if a.kind in BODIES and not _riding(a, t)]
        boxes = {a: _screen_box(ep, t, a) for a in bodies}
        boxes = {a: b for a, b in boxes.items() if _on_screen(ep, b)}

        # characters inside each other
        items = list(boxes.items())
        for i in range(len(items)):
            for j in range(i + 1, len(items)):
                (a, ba), (b, bb) = items[i], items[j]
                if _area(_inter(ba, bb)) / (min(_area(ba), _area(bb)) or 1) > body_overlap:
                    flag('overlap', f'{a.name} / {b.name}')
                elif a.kind == 'char' and b.kind == 'char' and not _allowed(ep, t, 'overlap'):
                    # too_close: two characters standing still squashed side by side (give everyone a little room)
                    still = all(abs(c.xy(t + 0.1)[0] - c.xy(t - 0.1)[0]) < 0.5 for c in (a, b))
                    wa, wb = a.bounds(t, tight=True), b.bounds(t, tight=True)
                    gap = max(wb[0] - wa[2], wa[0] - wb[2])
                    if still and gap < 3 and min(wa[3], wb[3]) - max(wa[1], wb[1]) > 4:
                        flag('too_close', f'{a.name} / {b.name} squashed together')

        # bubbles
        for bub in vis:
            if bub.above is None:
                continue
            owner = _screen_box(ep, t, bub.above)
            if not _on_screen(ep, owner):
                if not getattr(bub, 'offscreen', False):     # a line nobody sees or hears: frame the speaker
                    flag('speaker_offscreen', f'{bub.above.name} says "{bub.name[7:]}" off camera')
                continue            # the renderer hides bubbles of off-camera speakers (framework rule)
            bbx = _screen_box(ep, t, bub)
            wx0, wy0, wx1, wy1 = bub.bounds(t, tight=True)          # bubble over blocks / bricks
            lv = ep.level_at(t)
            if lv is not None:
                covered = 0
                for tx in range(int(wx0 // 16), int(wx1 // 16) + 1):
                    for ty in range(int(wy0 // 16), int(wy1 // 16) + 1):
                        if 0 <= tx < lv.w and 0 <= ty < lv.h and lv.grid[ty][tx]:
                            covered += _area(_inter((wx0, wy0, wx1, wy1), (tx * 16, ty * 16, tx * 16 + 16, ty * 16 + 16)))
                if covered / (_area((wx0, wy0, wx1, wy1)) or 1) > 0.2:
                    flag('bubble_scenery', f'"{bub.name[7:]}" over the blocks')
            for a, ba in boxes.items():
                if a is not bub.above and _area(_inter(bbx, ba)) / (_area(ba) or 1) > cover:
                    flag('bubble', f'"{bub.name[7:]}" covers {a.name}')

        # captions
        huds = _hud_boxes(ep, t)
        ui = list(huds)
        if H > W:                                          # Shorts: the title banner across the top
            ui.append((0, 0, W, H * 0.155))
        for a, ba in boxes.items():                        # nobody hides behind the counter / banner
            if any(_area(_inter(u, ba)) / (_area(ba) or 1) > cover for u in ui):
                flag('hud_covers', f'{a.name} behind the HUD / title banner')
        items = {a: _screen_box(ep, t, a) for a in vis if a.kind == 'item'}   # power-ups matter too
        items = {a: b for a, b in items.items() if _on_screen(ep, b)}
        for c in getattr(ep, 'caption_boxes', []):
            if c[0] <= t < c[1]:
                cb = c[2](ep)
                for a, ba in list(boxes.items()) + list(items.items()):
                    if _area(_inter(cb, ba)) / (_area(ba) or 1) > cover:
                        flag('caption', f'"{c[3]}" covers {a.name}')
                if any(_area(_inter(cb, hb)) > 0 for hb in huds):
                    flag('hud', f'"{c[3]}" on the HUD')
                if cb[0] < 0 or cb[2] > W:
                    flag('caption_edge', f'"{c[3]}" runs off screen')

        # scenery, facing, rotation (world space)
        cells, blocks = _solids(ep, t)
        for a in bodies:
            from .core import _step
            if _step(a.flipv, t) is True:       # knocked away: falls through on purpose
                continue
            x0, y0, x1, y1 = a.bounds(t, tight=True)
            x0, y0, x1, y1 = x0 + 2, y0 + 2, x1 - 2, y1 - 2
            if x1 > x0 and y1 > y0:
                hit = None
                for tx in range(int(math.floor(x0 / 16)), int(math.floor(x1 / 16)) + 1):
                    for ty in range(int(math.floor(y0 / 16)), int(math.floor(y1 / 16)) + 1):
                        if (tx, ty) in cells:
                            hit = (tx, ty)
                            break
                    if hit:
                        break
                if hit:
                    flag('scenery', f'{a.name} inside the tile at {hit}')
                for b in blocks:
                    bb = b.bounds(t)
                    if _area(_inter((x0, y0, x1, y1), bb)) > 4:
                        flag('scenery', f'{a.name} inside block {b.name}')
            if a.kind == 'char' and not _riding(a, t):
                xa, _ = a.xy(max(0.0, t - 0.05))
                xb, _ = a.xy(t + 0.05)
                face = _step(a.faces, t)
                if abs(xb - xa) > 0.8 and (xb - xa) * face < 0:
                    flag('wrong_way', f'{a.name} moves {"right" if xb > xa else "left"} facing the other way')
            if a.kind == 'char' and not _riding(a, t):
                p = _pose_problem(a, t, cells, blocks)
                if p:
                    flag(*p) if isinstance(p, tuple) else flag('pose', p)
                miss = _missing_style_sprite(a, t)
                if miss and _on_screen(ep, _screen_box(ep, t, a)):
                    flag('style_sprite', miss)
            r = a.rot(t) % 360
            if min(r, 360 - r) > 5:
                flag('rotated', f'{a.name} tilted {r:.0f} deg')
        t += step
    out += _pickups(ep)
    out += _slow_walks(ep)
    out += _offscreen_events(ep)
    out += _block_hits(ep)
    out += _sound_contacts(ep)
    out += _looks_away(ep)
    out += _talks_away(ep)
    out += _bubble_shake(ep)
    out += _speaks_away(ep)
    out += _camera_jumps(ep)
    out += _voice_lengths(ep)
    out += _throw_facing(ep)
    out += _ride_contact(ep)
    out += _edges(ep)
    out += _bubble_pairs(ep)
    out += _lying_turns(ep)
    return out


def _bubble_pairs(ep, fps=10):
    """bubble_overlap: two speech bubbles up at the same time (Anthony: only ONE bubble at a time - two pile up,
    jump around and talk over each other). Episode.emote queues bubbles automatically; this catches leftovers."""
    out, told = [], set()
    bubbles = [b for b in ep.actors if getattr(b, 'above', None) is not None and b.vis]
    for i in range(int(ep.length * fps)):
        t = i / fps
        up = [b for b in bubbles if b.visible(t)]
        for j, a in enumerate(up):
            for b in up[j + 1:]:
                if (a, b) not in told and not _allowed(ep, t, 'bubble_overlap'):
                    told.add((a, b))
                    out.append((t, 'bubble_overlap', f'"{a.name[7:]}" and "{b.name[7:]}" bubbles up at the same time'))
    return out


def _lying_turns(ep):
    """lying_turn: someone lying on the ground (Oof, Dead...) flips round - their body mirrors on the floor."""
    from .core import _step
    out = []
    for c in ep.actors:
        if c.kind != 'char':
            continue
        for k, (ft, d) in enumerate(c.faces[1:], 1):
            if 0 < ft < ep.length and d != c.faces[k - 1][1] and _step(c.anims, ft) in LYING_POSES \
                    and _step(c.anims, ft - 0.05) in LYING_POSES and not _allowed(ep, ft, 'lying_turn'):
                out.append((ft, 'lying_turn', f'{c.name} flips round while lying on the ground'))
    return out


def _edges(ep, fps=20, lurk=0.6, gap=0.5):
    """edge_lurk: a still character only partly in the shot (10-70 % of the body visible) for over `lurk` s - e.g.
    someone waiting for their entrance just inside the frame. Walking in or out through the edge is fine.
    flicker: a character leaves the view and comes back within `gap` s while nobody moves them (camera wobble)."""
    from .core import _step
    out = []
    W, H = ep.out
    n = int(ep.length * fps)
    for a in ep.actors:
        if a.kind not in BODIES or not a.vis:
            continue
        run0, last_on, gone, told = None, None, None, False
        for i in range(n):
            t = i / fps
            if not a.visible(t) or any(o[0] <= t < o[1] and o[3] >= 85 for o in ep.overlays) or _riding(a, t):
                run0, last_on, gone, told = None, None, None, False
                continue
            try:
                x0, y0, x1, y1 = _screen_box(ep, t, a)
            except Exception:
                continue
            area = max(1e-6, (x1 - x0) * (y1 - y0))
            vis = max(0, min(x1, W) - max(x0, 0)) * max(0, min(y1, H) - max(y0, 0)) / area
            still = abs(a.xy(t + 0.05)[0] - a.xy(t - 0.05)[0]) < 0.3 and abs(a.xy(t + 0.05)[1] - a.xy(t - 0.05)[1]) < 0.3
            if 0.1 < vis < 0.7 and still:
                run0 = t if run0 is None else run0
                if t - run0 >= lurk and not told and not _allowed(ep, t, 'edge_lurk'):
                    out.append((run0, 'edge_lurk', f'{a.name} stands half off the screen edge ({vis:.0%} visible)'))
                    told = True                        # once per stretch
            else:
                run0, told = None, False
            on = vis > 0.02
            if on:
                if gone is not None and t - gone <= gap and still and not _allowed(ep, t, 'flicker'):
                    out.append((gone, 'flicker', f'{a.name} pops out of view and back in at the screen edge'))
                gone, last_on = None, t
            elif last_on is not None and gone is None:
                gone = t
    return out


AIR_POSES = ('Jump', 'JumpDown', 'Fall', 'SpinJump')
GROUND_POSES = ('Walk', 'Run', 'RunMax', 'Skid')


def _pose_problem(a, t, cells, blocks):
    """pose: the animation must match what the body is doing - no jump pose while standing on the ground, no walking
    in mid-air."""
    from .core import _step
    an = _step(a.anims, t)
    if not isinstance(an, str):
        return None
    x, y = a.xy(t)
    ya, yb = a.xy(max(0.0, t - 0.05))[1], a.xy(t + 0.05)[1]
    still = abs(yb - ya) < 0.5
    ty = int(round(y / 16))
    lv = a.ep.level_at(t)
    edge = (lambda c: min(max(c, 0), lv.w - 1)) if lv is not None else (lambda c: c)   # ground continues past the ends
    on = abs(y - ty * 16) <= 2 and any((edge(int(math.floor(xx / 16))), ty) in cells for xx in (x - 4, x, x + 4))
    if not on:
        for b in blocks:
            bx0, by0, bx1, by1 = b.bounds(t)
            if abs(by0 - y) <= 2 and bx0 - 4 <= x <= bx1 + 4:
                on = True
                break
    if an in AIR_POSES and on and still:
        return f'{a.name} in the {an} pose while standing on the ground'
    if _step(a.looks, t):
        return None                                   # disguised as a coin/item etc.: items may float
    if not on and still and lv is not None and an not in AIR_POSES and an not in ('Climb', 'Swim', 'Fly'):
        return ('floating', f'{a.name} floating in mid-air')
    if an in GROUND_POSES and not on and still and not a.ep.level_at(t) is None:
        return f'{a.name} {an} in mid-air'
    return None


def _missing_style_sprite(a, t):
    """style_sprite: a character shown in a game style that has no sprite of them (they'd fall back to another
    game's look). Only use styles that support everyone on screen."""
    import os
    from . import assets as A
    from .core import _step
    look = _step(a.looks, t)
    if look or not a.who:
        return None
    theme = a.theme(t)
    if not theme:
        return None
    name = f'{a.who}{_step(a.forms, t)}.png'
    for p in (os.path.join(A.ART, 'themes', theme, name), os.path.join(A.ART, name),
              os.path.join(A.THEMES, theme, 'Sprite', name)):
        if os.path.exists(p):
            return None
    return f'{a.name}: {theme} has no {name[:-4]}'


def _slow_walks(ep, max_dur=2.5):
    """slow_walk: a character walking a long way slowly - make them run (or cut) instead."""
    out = []
    for t0, t1, dist, anim, a in getattr(ep, 'walk_log', []):
        if a.kind == 'char' and anim == 'Walk' and t1 - t0 > max_dur and not _allowed(ep, t0, 'slow_walk'):
            out.append((t0, 'slow_walk', f'{a.name} walks {dist:.0f} px in {t1 - t0:.1f} s'))
    return out


def _offscreen_events(ep):
    """offscreen_event: jumps, block hits, effects and pickups happen on camera (unless allowed for a joke)."""
    out = []
    evs = list(getattr(ep, 'event_log', []))
    for it in [a for a in ep.actors if a.kind == 'item']:            # pickups: the moment an item vanishes
        for (k0, v0), (k1, v1) in zip(it.vis, it.vis[1:]):
            if v0 and not v1 and k1 > 0:
                evs.append((k1 - 0.02, 'pickup', it))
    for t, what, a in evs:
        if not (0 <= t < ep.length) or _allowed(ep, t, 'offscreen_event'):
            continue
        if any(o[0] <= t < o[1] and o[3] >= 85 for o in ep.overlays) or any(f0 <= t < f1 for f0, f1 in ep.freeze):
            continue
        try:
            box = _screen_box(ep, t, a)
        except Exception:
            continue
        if not _on_screen(ep, box):
            out.append((t, 'offscreen_event', f'{a.name}: {what} off camera'))
    return out


def _block_hits(ep):
    """bump_contact: a block only gets hit when a character's real sprite top touches its underside at that moment
    (the hitbox IS the visible sprite - nothing above the head)."""
    out = []
    chars = [a for a in ep.actors if a.kind in ('char', 'enemy')]   # enemies can bonk blocks too (Gary, Ep 1)
    for t, what, blk in getattr(ep, 'event_log', []):
        if what != 'block hit' or _allowed(ep, t, 'bump_contact'):
            continue
        bx0, by0, bx1, by1 = blk.bounds(t - 0.01)
        ok = False
        for c in chars:
            if not c.visible(t):
                continue
            for dt in (-0.04, -0.02, 0.0, 0.02, 0.04):
                x0, y0, x1, y1 = c.bounds(t + dt, tight=True)
                if min(x1, bx1) - max(x0, bx0) > 2 and abs(y0 - by1) <= 3:
                    ok = True
                    break
            if ok:
                break
        if not ok:
            out.append((t, 'bump_contact', f'{blk.name} hit with no head touching it'))
    return out


def _attention_events(ep):
    """(t, source, x) for every moment that should draw the eye: jumps, block hits, effects, pickups, someone
    starting to speak."""
    evs = [(t, a) for t, what, a in getattr(ep, 'event_log', [])]
    for it in [a for a in ep.actors if a.kind == 'item']:
        evs += [(k1 - 0.02, it) for (k0, v0), (k1, v1) in zip(it.vis, it.vis[1:]) if v0 and not v1 and k1 > 0]
    for b in ep.actors:
        if getattr(b, 'above', None) is not None and b.vis:
            evs += [(k + 0.15, b.above) for k, v in b.vis if v and k > 0]
    out = []
    for t, src in sorted(evs, key=lambda e: e[0]):
        if not (0 <= t < ep.length) or _allowed(ep, t, 'looks_away'):
            continue
        if any(o[0] <= t < o[1] and o[3] >= 85 for o in ep.overlays) or any(f0 <= t < f1 for f0, f1 in ep.freeze):
            continue
        try:
            b = src.bounds(t)
            if not _on_screen(ep, _screen_box(ep, t, src)):
                continue
        except Exception:
            continue
        out.append((t, src, (b[0] + b[2]) / 2))
    return out


def _is_speech(b):
    """A bubble with words is speech (said TO someone); '!', '?!', '...' are reactions to what just happened."""
    return any(ch.isalpha() or ch.isdigit() for ch in b.name[7:])


def _speaking(ep, c, t):
    """Is c in the middle of saying a line (a word bubble is up)? Talking to someone beats looking at other things."""
    for b in ep.actors:
        if getattr(b, 'above', None) is c and (b.visible(t) or b.visible(t + 0.1)) and _is_speech(b):
            return True
    return False


LYING_POSES = ('Oof', 'Dead', 'Lie', 'Lying', 'Sleep', 'Flat', 'Squish')   # down on the ground: they never turn round


def _watchers(ep, t, src, sx):
    """Still, on-screen characters at t and the way they should face to look at src (evaluated live)."""
    from .core import _step
    res = []
    for c in ep.actors:
        if c.kind != 'char' or c is src or not c.visible(t) or _riding(c, t) or _step(c.looks, t) \
                or _step(c.anims, t) in LYING_POSES                 or getattr(c, 'no_auto_look', False) or _speaking(ep, c, t):
            continue
        if any(r[2] is c for r in getattr(src, 'attached', []) if r[0] <= t < r[1]):
            continue
        cx, cy = c.xy(t)
        if abs(c.xy(t + 0.1)[0] - c.xy(t - 0.1)[0]) > 0.5 or abs(c.xy(t + 0.1)[1] - cy) > 0.5:
            continue                                          # moving: they face where they're going
        if abs(sx - cx) < 10 or not _on_screen(ep, _screen_box(ep, t, c)):
            continue
        res.append((c, 1 if sx > cx else -1))
    if res and src.kind == 'char' and any(abs(k + 0.15 - t) < 0.02 for c0, k in _speech_starts(ep) if c0 is src):
        sides = _sides(ep, t, src)                        # someone starts a line in a group conversation:
        if sides is not None:                             # everyone faces the other side, not their own speaker
            edge, members = sides
            res = [(c, (1 if edge > c.xy(t)[0] else -1) if c in members else w) for c, w in res]
    return res


def _still(c, t):
    return abs(c.xy(t + 0.1)[0] - c.xy(t - 0.1)[0]) <= 0.5 and abs(c.xy(t + 0.1)[1] - c.xy(t)[1]) <= 0.5


def _sides(ep, t, sp, reach=170):
    """Conversation groups when sp says a line: (boundary x, set of everyone in the conversation) or None.
    Everyone in it faces the boundary - so they face the OTHER group, never their own side's speaker.
    ep.conversation() sets the groups by hand; otherwise the still, on-screen characters near the speaker are split
    at the clearly widest gap between them (Mario, Luigi, Toad | the noob)."""
    for t0, t1, A, B in getattr(ep, 'conversations', []):
        if t0 <= t < t1 and (sp in A or sp in B):
            ax = [c.xy(t)[0] for c in A if c.visible(t)]
            bx = [c.xy(t)[0] for c in B if c.visible(t)]
            if ax and bx:
                if sum(ax) / len(ax) <= sum(bx) / len(bx):
                    edge = (max(ax) + min(bx)) / 2
                else:
                    edge = (max(bx) + min(ax)) / 2
                return edge, set(A) | set(B)
    sx = sp.xy(t)[0]
    group = []
    for c in ep.actors:
        if c.kind != 'char' or not c.visible(t) or getattr(c, 'no_auto_look', False):
            continue
        if c is not sp and (abs(c.xy(t)[0] - sx) > reach or _riding(c, t) or not _still(c, t)):
            continue
        try:
            if not _on_screen(ep, _screen_box(ep, t, c)):
                continue
        except Exception:
            continue
        group.append((c.xy(t)[0], c))
    if len(group) < 3:
        return None                                   # two people: they simply face each other
    group.sort(key=lambda e: e[0])
    gaps = sorted(((group[i + 1][0] - group[i][0], i) for i in range(len(group) - 1)), reverse=True)
    g, i = gaps[0]
    if g < 20 or (len(gaps) > 1 and g < 1.5 * gaps[1][0]):
        return None                                   # no clear two sides: everyone looks at the speaker
    return (group[i][0] + group[i + 1][0]) / 2, {c for _, c in group}


def _speech_starts(ep):
    """{(speaker, start time)} of every word line (not '!' / '?' reactions)."""
    out = set()
    for b in ep.actors:
        sp = getattr(b, 'above', None)
        if sp is not None and b.vis and _is_speech(b):
            out |= {(sp, round(k, 3)) for k, v in b.vis if v and k > 0}
    return out


def _talks(ep, reach=170):
    """(t, speaker, addressee) for every line a still character starts saying: the addressee is the nearest other
    visible character (or enemy) on screen within reach."""
    from .core import _step
    out = []
    events = _attention_events(ep)
    for b in ep.actors:
        sp = getattr(b, 'above', None)
        if sp is None or sp.kind != 'char' or not b.vis or not _is_speech(b):
            continue
        for k, v in b.vis:
            if not v or k <= 0 or k >= ep.length or _allowed(ep, k, 'talks_away'):
                continue
            t = k + 0.02
            if not sp.visible(t) or _riding(sp, t) or _step(sp.looks, t) or getattr(sp, 'no_auto_look', False):
                continue
            if abs(sp.xy(t + 0.1)[0] - sp.xy(t - 0.1)[0]) > 0.5:
                continue                                  # talking while walking: faces where he goes
            auto = getattr(ep, '_auto_faces', set())
            if any(abs(ft - k) <= 0.15 and (sp, ft) not in auto for ft, fd in sp.faces):
                continue                                  # the script chose who he talks to: it wins
            sx = sp.xy(t)[0]
            sides = _sides(ep, t, sp, reach)
            if sides is not None:                         # a group conversation: talk to the other side
                edge, members = sides
                want = 1 if edge > sx else -1
                other = [o for o in members if o is not sp and (o.xy(t)[0] - edge) * want > 0]
                if other:
                    to = min(other, key=lambda o: abs(o.xy(t)[0] - sx))
                    out.append((t, sp, to, want))
                    continue
            recent = [(te, src, x) for te, src, x in events if t - 1.5 <= te <= t + 0.05 and src is not sp
                      and getattr(src, 'above', None) is not sp and abs(x - sx) > 6]
            if recent:                                    # a line about what just happened faces it
                te, src, x = recent[-1]
                out.append((t, sp, src, 1 if x > sx else -1))
                continue
            best = None
            for o in ep.actors:
                if o is sp or o.kind not in ('char', 'enemy') or not o.visible(t):
                    continue
                try:
                    if not _on_screen(ep, _screen_box(ep, t, o)):
                        continue
                except Exception:
                    continue
                dx = o.xy(t)[0] - sx
                if 6 < abs(dx) <= reach and (best is None or (o.kind, abs(dx)) < (best[0].kind, abs(best[1]))):
                    best = (o, dx)
            if best:
                out.append((t, sp, best[0], 1 if best[1] > 0 else -1))
    return sorted(out, key=lambda e: e[0])


THROW_SOUNDS = ('ThrowFireball', 'Throw', 'ThrowHammer', 'BowserFire')


def _throws(ep):
    """(t, thrower, direction): a throw sound + a projectile that appears then and flies one way; the thrower is the
    nearest character to where it appears."""
    out = []
    for t, name in getattr(ep, 'sfx_log', []):
        if name not in THROW_SOUNDS:
            continue
        for p in ep.actors:
            if p.kind in ('char',) or not p.vis or not any(v and abs(k - t) < 0.06 for k, v in p.vis):
                continue
            x0, x1 = p.xy(t + 0.02)[0], p.xy(t + 0.3)[0]
            if abs(x1 - x0) < 4:
                continue
            cands = [c for c in ep.actors if c.kind in ('char', 'enemy') and c is not p and c.visible(t)]
            if not cands:
                continue
            thrower = min(cands, key=lambda c: abs(c.xy(t)[0] - x0) + abs(c.xy(t)[1] - p.xy(t + 0.02)[1]) * 0.5)
            out.append((t, thrower, 1 if x1 > x0 else -1))
            break
    return out


def auto_frame(ep, max_shift=24, margin=4):
    """Framework rule (Anthony): nobody stands half in the shot. After the script is built, every camera move that
    ends with a still character cut by the frame edge is nudged (at most max_shift game px) to bring them fully in,
    or push them fully out. Later moves that started from the old spot start from the new one (no snaps)."""
    if getattr(ep, "_framed", False):
        return
    ep._framed = True
    cams = sorted(ep.cam, key=lambda k: k[0])
    # every smooth move starts where the camera really is (moves added out of order captured an old spot: a
    # one-frame jump across the level). Cuts (zero-length moves) still cut.
    from .core import ease
    for i, (t0, t1, c0, c1, kind) in enumerate(cams):
        if t1 <= t0 or i == 0:
            continue
        p0, p1, q0, q1, pk = cams[i - 1]
        u = 1.0 if p1 <= p0 else ease(min(1.0, max(0.0, (t0 - p0) / (p1 - p0))), pk)
        here = tuple(a + (b - a) * u for a, b in zip(q0, q1))
        if any(abs(a - b) > 0.5 for a, b in zip(here, c0)):
            cams[i] = (t0, t1, here, c1, kind)
    for i, (t0, t1, c0, c1, kind) in enumerate(cams):
        if t1 - t0 > 3:
            continue                                   # long pans: the framing is moving anyway
        end = cams[i + 1][0] if i + 1 < len(cams) else ep.length
        times = [t1 + 0.05 + k * 0.25 for k in range(int((end - t1) / 0.25))] or [t1 + 0.05]
        times = [s_ for s_ in times if not any(f0 <= s_ < f1 for f0, f1, *_ in ep.cam_follow)]
        if not times:
            continue
        vw = ep.view[0] / c1[2]
        boxes = {}
        for s_ in times:                               # still, visible bodies over the hold
            for a in ep.actors:
                if a.kind in BODIES and a.visible(s_) and _still(a, s_):
                    try:
                        bb = a.bounds(s_, tight=True)
                    except Exception:
                        continue
                    boxes.setdefault(s_, []).append((bb[0], bb[2]))

        talk = []                                      # whoever speaks during the hold must stay in the shot
        for bub in ep.actors:
            sp = getattr(bub, "above", None)
            if sp is not None:
                for s_ in times:
                    if bub.visible(s_) and sp.visible(s_):
                        bb = sp.bounds(s_, tight=True)
                        talk.append((bb[0], bb[2]))

        def cuts(cx):
            L, R = cx - vw / 2, cx + vw / 2
            return [(b0, b1, e) for bs in boxes.values() for b0, b1 in bs for e in (L, R) if b0 < e < b1]

        def keeps_talkers(cx):
            L, R = cx - vw / 2, cx + vw / 2
            return all(L <= b0 and b1 <= R for b0, b1 in talk if L - 40 < b1 and b0 < R + 40 and
                       (c1[0] - vw / 2 <= b0 and b1 <= c1[0] + vw / 2))

        cx = c1[0]
        for _ in range(6):
            now = cuts(cx)
            if not now:
                break
            b0, b1, e = now[0]
            L = cx - vw / 2
            opts = ([cx - (e - b0) - margin, cx + (b1 - e) + margin] if e == L
                    else [cx + (b1 - e) + margin, cx - (e - b0) - margin])     # bring them in first, else out
            best = min((c for c in opts if abs(c - c1[0]) <= max_shift and keeps_talkers(c)), key=lambda c: len(cuts(c)),
                       default=None)
            if best is None or len(cuts(best)) >= len(now):
                break
            cx = best
        if abs(cx - c1[0]) > 0.01:
            old, new_ = c1, (cx, c1[1], c1[2])
            cams[i] = (t0, t1, c0, new_, kind)
            for j2 in range(i + 1, len(cams)):          # moves that began from the old framing begin from the new
                s0, s1, d0, d1, k2 = cams[j2]
                if all(abs(p_ - q_) < 0.01 for p_, q_ in zip(d0, old)):
                    cams[j2] = (s0, s1, new_, d1 if s1 > s0 else new_, k2)
                    if s1 > s0:
                        break
                else:
                    break
    ep.cam[:] = cams


def auto_look(ep, min_gap=0.4):
    """Framework rule: characters standing around turn to look at whatever happens (once per episode build).
    Opt out for a moment with ep.allow(t0, t1, 'looks_away') or for an actor with actor.no_auto_look = True."""
    from .core import _step
    auto_frame(ep)
    if getattr(ep, '_looked', False):
        return
    ep._looked = True
    last = {}
    # one pass in time order: talking (face who you talk to) and looking (face what happens) interleave correctly
    todo = [(t, 0, ('talk', sp, want)) for t, sp, to, want in _talks(ep)]
    todo += [(t - 0.03, 0, ('talk', c, d)) for t, c, d in _throws(ep)]       # throwers face where it flies
    todo += [(t, 1, ('look', src, sx)) for t, src, sx in _attention_events(ep)]
    for t, _, item in sorted(todo, key=lambda e: (e[0], e[1])):
        if item[0] == 'talk':
            _, sp, want = item
            if _step(sp.faces, t) != want:
                sp.face(t - 0.04, want)
                ep._auto_faces = getattr(ep, '_auto_faces', set()) | {(sp, t - 0.04)}
            continue
        _, src, sx = item
        for c, want in _watchers(ep, t, src, sx):
            if _step(c.faces, t) != want and t - last.get(c, -9) >= min_gap:
                c.face(t - 0.05, want)
                last[c] = t


def _talks_away(ep):
    """talks_away: someone says a line while facing away from the character they're talking to."""
    from .core import _step
    return [(t, 'talks_away', f'{sp.name} talks to {to.name} facing away') for t, sp, to, want in _talks(ep)
            if _step(sp.faces, t + 0.05) != want]


def _bubble_shake(ep, fps=60):
    """bubble_shake: a speech box that jitters on screen (moves one way and straight back). Anthony: the box never shakes.
    Measured on the final screen position, frame by frame, after the 0.2 s pop-in."""
    out = []
    for b in ep.actors:
        if getattr(b, 'above', None) is None or not b.vis:
            continue
        on = min((t for t, v in b.vis if v), default=None)
        if on is None:
            continue
        last, turns, prev = None, [], [0, 0]
        t = on + 0.2
        while t < ep.length and b.visible(t) and not _allowed(ep, t, 'bubble_shake'):
            img, ox, oy = b.sprite(t)
            px, py, _, vw = ep.bubble_place(b, t, ox, oy, img.size)
            k = ep.out[0] / vw
            now = (px * k, py * k)
            if last:
                for i in (0, 1):
                    d = now[i] - last[i]
                    if abs(d) >= 1.5:
                        if prev[i] * d < 0:
                            turns.append(t)
                        prev[i] = d
            turns = [u for u in turns if t - u <= 0.35]
            if len(turns) >= 3:
                out.append((on, 'bubble_shake', f'"{b.name[7:]}" shakes on screen'))
                break
            last = now
            t += 1 / fps
    return out


def _speaks_away(ep):
    """speaks_away: a still character has a bubble up while turned away from who it's for - the other side of a declared
    ep.conversation, or else everyone on screen. Checked over the whole line, script-chosen facings included."""
    from .core import _step
    out = []
    cast = [a for a in ep.actors if a.kind in ('char', 'enemy') and getattr(a, 'above', None) is None]
    for b in ep.actors:
        sp = getattr(b, 'above', None)
        if sp is None or sp not in cast or not b.vis:
            continue
        on = min((t for t, v in b.vis if v), default=None)
        if on is None:
            continue
        t = on + 0.05
        while t < ep.length and b.visible(t):
            still = abs(sp.xy(t + 0.1)[0] - sp.xy(t - 0.1)[0]) <= 0.5
            if still and str(_step(sp.anims, t)) not in ('Front', 'Back', 'TPose', 'Wave', 'Dance') and not _allowed(ep, t, 'speaks_away'):
                sx = sp.xy(t)[0]
                others = None
                for t0, t1, sa, sb in getattr(ep, 'conversations', []):
                    if t0 <= t < t1 and (sp in sa or sp in sb):
                        others = sb if sp in sa else sa
                if others is None:
                    others = [o for o in cast if o is not sp]
                sides = {1 if o.xy(t)[0] > sx else -1 for o in others if o.visible(t) and ep.on_camera(o, t)}
                if len(sides) == 1 and sp.facing(t) not in sides:
                    out.append((t, 'speaks_away', f'{sp.name} says "{b.name[7:]}" with their back to the listeners'))
                    break
            t += 0.1
    return out


def _throw_facing(ep):
    """throw_facing: someone throws a fireball (etc.) while facing the other way."""
    from .core import _step
    return [(t, 'throw_facing', f'{c.name} throws facing away from the shot') for t, c, d in _throws(ep)
            if _step(c.faces, t + 0.01) != d and not _allowed(ep, t, 'throw_facing')]


def _looks_away(ep, window=0.5):
    """looks_away: when something happens, characters standing still on screen face it. Facing ANY of the things
    happening around that moment counts (someone between two events can only look at one)."""
    from .core import _step
    evs = _attention_events(ep)
    out = []
    for t, src, sx in evs:
        for c, want in _watchers(ep, t, src, sx):
            f = _step(c.faces, t)
            if f == want or _speaking(ep, c, t):            # mid-line: they face who they're talking to
                continue
            cx = c.xy(t)[0]
            if any(abs(t2 - t) <= window and s2 is not c and (x2 - cx) * f > 0 for t2, s2, x2 in evs):
                continue
            out.append((t, 'looks_away', f'{c.name} faces away from {src.name}'))
    return out


def _sound_contacts(ep, tol=4):
    """Sounds that promise contact must have it:
    - HitBlock -> a block hit the checker can verify (ep.bump / a logged 'block hit') at that moment (bump_contact).
    - Pressed (the stomp sound) -> someone's feet really on someone's head at that moment (stomp_contact)."""
    out = []
    hits = [t for t, w, a in getattr(ep, 'event_log', []) if w == 'block hit']
    bodies = [a for a in ep.actors if a.kind in ('char', 'enemy')]
    for t, name in getattr(ep, 'sfx_log', []):
        if not (0 <= t < ep.length):
            continue
        if any(o[0] <= t < o[1] and o[3] >= 85 for o in ep.overlays):
            continue                                   # the logo / cards animate their own blocks
        if name == 'HitBlock' and not any(abs(h - t) < 0.06 for h in hits) and not _allowed(ep, t, 'bump_contact'):
            out.append((t, 'bump_contact', 'HitBlock sound with no checked block hit (use ep.bump or log it)'))
        if name == 'Pressed' and not _allowed(ep, t, 'stomp_contact'):
            ok = False
            for dt in (-0.04, -0.02, 0.0, 0.02, 0.04):
                tt = t + dt
                vis = [b for b in bodies if b.visible(tt)]
                for a in vis:
                    if a.kind != 'char':
                        continue
                    ax0, ay0, ax1, ay1 = a.bounds(tt, tight=True)
                    for b in vis:
                        if b is a:
                            continue
                        bx0, by0, bx1, by1 = b.bounds(tt, tight=True)
                        if min(ax1, bx1) - max(ax0, bx0) > 2 and abs(ay1 - by0) <= tol:
                            ok = True
                            break
                    if ok:
                        break
                if ok:
                    break
            if not ok:
                out.append((t, 'stomp_contact', "stomp sound but nobody's feet are on anybody's head"))
    return out


def _camera_jumps(ep, fps=30, frac=0.12):
    """camera_jump: the camera snaps somewhere between two frames with no cut to hide it (a fade, the logo, a card,
    a freeze). Characters look like they teleport. Pan with cam_move, or cut through cards.fade_cut."""
    out = []
    n = int(ep.length * fps)
    prev = ep.camera(0)
    for i in range(1, n):
        t = i / fps
        cur = ep.camera(t)
        vw = ep.view[0] / cur[2]
        same_zoom = abs(cur[2] - prev[2]) < 0.05           # punch-in zooms are deliberate comedy cuts
        jump = same_zoom and (abs(cur[0] - prev[0]) > frac * vw or abs(cur[1] - prev[1]) > frac * ep.view[1] / cur[2])
        if jump and not _allowed(ep, t, 'camera_jump'):
            hidden = any(o[0] - 0.02 <= t <= o[1] + 0.02 and o[3] >= 85 for o in ep.overlays) or                 any(f0 - 0.02 <= t <= f1 + 0.02 for f0, f1 in ep.freeze)
            if not hidden:
                out.append((t, 'camera_jump', f'camera snaps {abs(cur[0] - prev[0]):.0f} px with no cut'))
        prev = cur
    return out


def _voice_lengths(ep, slack=0.6):
    """voice_too_long: a bubble shorter than the voice clip it plays - the picture shows less than what's said
    (e.g. a 4 s line behind a '?'). Use a short clip, or a bubble that shows the whole line for as long as it lasts."""
    from . import render as R
    out = []
    for t0, t1, path, who, text in getattr(ep, 'bubble_voices', []):
        if _allowed(ep, t0, 'voice_too_long'):
            continue
        n = R.duration(path)
        if n > (t1 - t0) + slack:
            out.append((t0, 'voice_too_long', f'{who.name} "{text}" lasts {t1 - t0:.1f} s but the clip is {n:.1f} s ({os.path.basename(path)})'))
    return out


def _ride_contact(ep):
    """ride_contact: someone riding ON TOP of an enemy (or other non-carrying actor) stands exactly on its head -
    feet neither sunk into it nor floating above it."""
    out = []
    for a in ep.actors:
        for seg in getattr(a, 'attached', []):
            t0, t1, carrier = seg[0], seg[1], seg[2]
            if carrier.kind != 'enemy' or t1 - t0 < 0.2 or _allowed(ep, t0, 'ride_contact'):
                continue
            for k in range(1, 4):
                t = t0 + (t1 - t0) * k / 4
                if not (a.visible(t) and carrier.visible(t)):
                    continue
                gap = carrier.bounds(t, tight=True)[1] - a.bounds(t, tight=True)[3]
                if abs(gap) > 1.5:
                    out.append((t, 'ride_contact', f'{a.name} rides {carrier.name} {abs(gap):.0f} px '
                                                   f'{"inside its head" if gap < 0 else "above its head"}'))
                    break
    return out


def _pickups(ep):
    """unreachable_pickup: an item (coin, power-up) that disappears next to a character must actually be touching that
    character's body at that moment — e.g. coins floating above Small Mario's head can't be collected."""
    out = []
    chars = [a for a in ep.actors if a.kind == 'char']
    for it in [a for a in ep.actors if a.kind == 'item']:
        for (k0, v0), (k1, v1) in zip(it.vis, it.vis[1:]):
            if not (v0 and not v1) or k1 <= 0:
                continue
            t = k1 - 0.02                                        # just before it vanishes
            ib = it.bounds(t, tight=True)
            near = [c for c in chars if c.visible(t) and abs(c.xy(t)[0] - it.xy(t)[0]) < 28]
            if not near:
                continue                                         # eaten by an enemy / thrown: not a pickup
            if not any(_area(_inter(ib, c.bounds(t, tight=True))) > 0 for c in near) and \
                    not _allowed(ep, t, 'unreachable_pickup'):
                out.append((t, 'unreachable_pickup', f'{it.name} vanishes out of {near[0].name}\'s reach'))
    return out


def report(ep, step=0.2, min_dur=0.6, quiet=False):
    auto_look(ep)
    probs = scan(ep, step)
    runs = {}                       # (kind, what) -> list of [t0, t1]
    for t, k, w in probs:
        r = runs.setdefault((k, w), [])
        if r and t - r[-1][1] <= step * 1.5:
            r[-1][1] = t
        else:
            r.append([t, t])
    merged = sorted((t0, t1, k, w) for (k, w), rs in runs.items() for t0, t1 in rs
                    if t1 - t0 + step >= MIN_DUR.get(k, min_dur))
    if not quiet:
        for t0, t1, k, w in merged:
            print(f'  {t0:6.1f}-{t1:5.1f}s  {k:16s} {w}')
        print(f'glitch check: {len(merged)} problem(s)')
    return merged
