"""Roblox-style things for our Roblox characters (the noob, future ones): the overhead health bar and the classic death
where the character falls apart into its body parts.

    hp = roblox.Health(ep, noob)          # a green overhead bar (red when low), shown while damaged
    hp.hit(t, 35)                          # drops smoothly; returns the new hp
    roblox.fall_apart(ep, noob, t)         # head, torso, arms, legs scatter and bounce, then fade
"""
import math, random
from PIL import Image, ImageDraw
from . import core


class Health:
    def __init__(self, ep, actor, hp=100, show_after=1.6):
        self.ep, self.actor, self.keys, self.show_after = ep, actor, [(-1e9, hp, hp)], show_after
        ep.overlay(0, 1e6, self._draw, z=58)              # under speech bubbles

    def _at(self, t):
        t0, a, b = [k for k in self.keys if k[0] <= t][-1]
        u = min(1.0, (t - t0) / 0.25)                     # the bar slides down / refills over 0.25 s
        return a + (b - a) * u, t0

    def hit(self, t, dmg):
        cur, _ = self._at(t)
        new = max(0.0, cur - dmg)
        self.keys.append((t, cur, new)); self.keys.sort(key=lambda k: k[0])
        return new

    def reset(self, t, hp=100):
        self.keys.append((t, hp, hp)); self.keys.sort(key=lambda k: k[0])

    def _draw(self, img, t, ep):
        a = self.actor
        if not a.visible(t) or a.alpha(t) < 0.5:
            return
        hp, since = self._at(t)
        if hp >= 99.5 and t - since > self.show_after:      # Roblox shows the bar while you're hurt
            return
        x0, y0, x1, y1 = a.bounds(t, tight=True)
        sx0, sy0 = ep.to_screen(t, x0, y0)
        sx1, _ = ep.to_screen(t, x1, y0)
        W, H = img.size
        def under_bubble(l, t_, r, b):                     # never draw the bar over someone's speech box
            for bub in ep.actors:
                if getattr(bub, 'above', None) is None or not bub.visible(t):
                    continue
                bi, ox, oy = bub.sprite(t)
                px, py, _, vw = ep.bubble_place(bub, t, ox, oy, bi.size)
                k = W / vw
                if px * k < r and (px + bi.size[0] * bub.scale(t)) * k > l and py * k < b and (py + bi.size[1] * bub.scale(t)) * k > t_:
                    return True
            return False
        w = max(int(W * 0.03), int((sx1 - sx0) * 1.15))
        h = max(6, int(w * 0.16))
        cx, top = (sx0 + sx1) / 2, sy0 - h - int(w * 0.18)
        bar = Image.new('RGBA', (w + 4, h + 4), (0, 0, 0, 0))
        d = ImageDraw.Draw(bar)
        d.rectangle((0, 0, w + 3, h + 3), fill=(20, 20, 20, 230))
        f = int(w * hp / 100)
        col = (40, 210, 60) if hp > 35 else (230, 50, 40)
        if f > 0:
            d.rectangle((2, 2, 1 + f, h + 1), fill=col + (255,))
            d.rectangle((2, 2, 1 + f, 2 + h // 3), fill=tuple(min(255, c + 60) for c in col) + (255,))
        left = int(cx - w / 2 - 2)
        if under_bubble(left, int(top), left + w + 4, int(top) + h + 4):
            return
        img.alpha_composite(bar, (left, int(top)))


def fall_apart(ep, actor, t, ground=None, seed=5):
    """The Roblox death: the body splits into head, torso, two arms and two legs that scatter, bounce and fade.
    The character itself disappears at t (show it again on respawn)."""
    rnd = random.Random(seed + int(t * 100))
    actor.set_anim(t, 'Front')
    img, ox, oy = actor.sprite(t + 1e-4)
    x, y = actor.xy(t)
    ground = y if ground is None else ground
    bb = img.getbbox()
    if not bb:
        return t
    L, T, R, B = bb
    w, h = R - L, B - T
    cut = lambda fx0, fy0, fx1, fy1: (L + int(w * fx0), T + int(h * fy0), L + int(w * fx1), T + int(h * fy1))
    parts = {                                             # fractions of the body box (front view)
        'head': cut(0.28, 0.00, 0.72, 0.30), 'torso': cut(0.28, 0.30, 0.72, 0.62),
        'armL': cut(0.00, 0.30, 0.28, 0.62), 'armR': cut(0.72, 0.30, 1.00, 0.62),
        'legL': cut(0.28, 0.62, 0.50, 1.00), 'legR': cut(0.50, 0.62, 0.72, 1.00),
    }
    actor.hide(t)
    for i, (name, box) in enumerate(parts.items()):
        piece = img.crop(box)
        if not piece.getbbox():
            continue
        px = x - ox + (box[0] + box[2]) / 2
        py = y - oy + box[3]                              # bottom of the piece (image actors sit on their bottom)
        p = core.Actor(ep, f'{actor.name}_{name}{t:.2f}', 'image', x=px, y=py, image=piece, z=actor.z, visible=False)
        p.show(t)
        dx = (px - x) * 1.6 + rnd.uniform(-10, 10)
        up = rnd.uniform(14, 26)
        # lands at a clean angle, lying ON the ground: a piece is turned about its centre, so one that ends up on its
        # side (90 / 270 degrees) is lowered by (height - width) / 2 - otherwise long parts float (a too-big hitbox)
        turns = rnd.choice((-1, 1)) * rnd.choice((0.5, 0.75, 1.0, 1.25))
        pw, ph = piece.size
        land = ground + ((ph - pw) / 2 if (turns * 4) % 2 else 0)
        p.move(t, 0.55, x=px + dx, y=land, arc=up)         # pops up and falls to the ground
        p.spin(t, 0.55, turns)
        p.move(t + 0.55, 0.18, x=px + dx * 1.15, y=land - 4, kind='out')   # a little bounce
        p.move(t + 0.73, 0.18, x=px + dx * 1.25, y=land, kind='in')
        p.fade(t + 1.4, 0.5, 1.0, 0.0)
        p.hide(t + 1.95)
    ep.sfx(t, 'Kicked'); ep.sfx(t + 0.55, 'HitGround', vol=0.5)
    return t + 1.95
