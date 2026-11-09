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

Intentional moments (stomp, carry, bumping an enemy, a crowd gag) are marked in the script:
  ep.allow_overlap(t0, t1)            -> overlap, bubble, caption
  ep.allow(t0, t1, 'scenery', ...)    -> any kinds

    python -I -c "import sys; sys.path[:0]=['episodes','.']; import ep03_noob as E, mvanim.check as C; C.report(E.build(False)[0])"
"""
import math
from . import text as X

BODIES = ('char', 'enemy')
MIN_DUR = {'rotated': 1.2, 'wrong_way': 0.4, 'unreachable_pickup': 0}      # how long a problem must last to count (default 0.6 s)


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
    lab = X.pill(f'{ep.hud_label}: {_step(ep.jumps, t)}', size)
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

        # bubbles
        for bub in vis:
            if bub.above is None:
                continue
            owner = _screen_box(ep, t, bub.above)
            if not _on_screen(ep, owner):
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
            r = a.rot(t) % 360
            if min(r, 360 - r) > 5:
                flag('rotated', f'{a.name} tilted {r:.0f} deg')
        t += step
    out += _pickups(ep)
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
