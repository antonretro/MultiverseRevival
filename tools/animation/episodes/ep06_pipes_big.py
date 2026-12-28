"""Multiverse Mayhem, episode 6, the BIG version: "Every Pipe Is a DIFFERENT GAME!"

Same rule and goal as ep06_mario_pipes.py (kept as it was): every pipe is another KIND of game, and Mario only wants the Star
on the sign. Here every game sets something up, makes it worse, then goes much too far, and things carry over: the snack, the
Boo's special move, and Luigi, who is launched out of one game and falls into the next ones.

  1 HOOK          The same pipe, five games, a Boo behind him.
  2 THE SIGN      "SHORTCUT!"
  3 GAME BOY      LOW BATTERY. He finds a battery: 999 % = TURBO, straight through fourteen Goombas. Then it dies. Only his
                  eyes are left in the dark... and fourteen other pairs.
  4 GHOST HOUSE   Red light, green light: each time he turns round there are more Boos, until they fill the room. The smallest
                  one: "...CAN I COME?"
  5 RPG           A wild Goomba (JUMP is sold separately, the SNACK works). Then BOWSER, LV 99. Goomba does 1 damage. The snack
                  makes Bowser BIGGER. The last move is "???": the Boo. It grows bigger than the planet and says "boo."
  6 KART RACE     No kart. The item box gives a giant Bullet Bill: 4th to 1st. One step before the line: the blue shell.
  7 FIGHTING      The Boo is BANNED, so it's Goomba vs Luigi. One hit point left... then a 999 hit combo, into the sky.
  8 UNTITLED      No legs, no collision, gravity = -1, no floor. An error window catches them; Luigi lands on its X.
  9 PAYOFF        The Star was right behind the first pipe. "WHY NOT WALK AROUND?" The Goomba: "AGAIN!" Then Luigi: "SHORTCUT!"
 10 Subscribe bonk, end screen.

Run from tools/animation:
    python -I episodes/ep06_pipes_big.py check | contact [t0 t1 n file] | main
"""
import math, os, random, sys
from functools import lru_cache
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..')]
from PIL import Image, ImageDraw
import ep06_mario_pipes as V1                       # the styles, the pipes and the unfinished game's look
from mvanim import assets as A, core, world, render, cards, check, text as X

OUT, TITLE, G, DEEP = V1.OUT, V1.TITLE, V1.G, V1.DEEP
GHOST, CASTLE, PROTO = V1.GHOST, V1.CASTLE, V1.PROTO
Pipe, label, map_object = V1.Pipe, V1.label, V1.map_object
WHITE, GOLD, RED = (255, 255, 255, 255), (255, 226, 110, 255), (255, 80, 60, 255)
SHELL = ([36, 37, 38, 39], 3)                       # the blue shell, spinning
NOVOICE = ('Boo', 'none')                           # the Boo is quiet: he has no voice clips


# ---- little drawings: menus and props only, characters are always the game's own ------------------------------------------
def big(img, k):
    return img.resize((max(1, round(img.width * k)), max(1, round(img.height * k))), Image.NEAREST)


def battery_item():
    img = Image.new('RGBA', (12, 18), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rectangle((3, 0, 8, 2), fill=(40, 40, 40))
    d.rectangle((0, 2, 11, 17), fill=(236, 236, 236), outline=(40, 40, 40))
    d.rectangle((2, 8, 9, 15), fill=(110, 110, 110))
    d.line((6, 4, 6, 6), fill=(40, 40, 40)); d.line((5, 5, 7, 5), fill=(40, 40, 40))
    return img


def error_window():
    img = Image.new('RGBA', (188, 58), (214, 214, 222, 255))
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, 187, 57), outline=(40, 40, 60))
    d.rectangle((1, 1, 186, 13), fill=(30, 60, 170))
    img.alpha_composite(X.pixel_text('untitled_game'.upper(), WHITE), (5, 4))
    d.rectangle((172, 2, 184, 12), fill=(214, 40, 40), outline=(255, 255, 255))
    d.line((175, 4, 181, 10), fill=WHITE); d.line((181, 4, 175, 10), fill=WHITE)
    img.alpha_composite(X.pixel_text('ERROR: FLOOR NOT FOUND', (30, 30, 40, 255)), (10, 20))
    d.rectangle((74, 36, 114, 50), fill=(240, 240, 246), outline=(60, 60, 80))
    t = X.pixel_text('OK', (30, 30, 40, 255))
    img.alpha_composite(t, (94 - t.width // 2, 40))
    return img


@lru_cache(maxsize=2)
def space():
    rnd = random.Random(7)
    img = Image.new('RGBA', (320, 180), (8, 8, 26, 255))
    for _ in range(150):
        v = rnd.choice((90, 150, 230))
        img.putpixel((rnd.randrange(320), rnd.randrange(180)), (v, v, min(255, v + 25), 255))
    return big(img, 6)


@lru_cache(maxsize=2)
def planet():
    """The world they are standing on, seen from far away."""
    rnd = random.Random(3)
    n = 56
    img = Image.new('RGBA', (n, n), (0, 0, 0, 0))
    blobs = [(rnd.uniform(4, 52), rnd.uniform(4, 52), rnd.uniform(5, 11)) for _ in range(8)]
    for y in range(n):
        for x in range(n):
            r = math.hypot(x - 27.5, y - 27.5)
            if r > 27:
                continue
            land = any(math.hypot(x - a, (y - b) * 1.4) < c for a, b, c in blobs)
            col = (92, 200, 84) if land else (64, 140, 240)
            if x + y > 72:
                col = tuple(int(v * 0.68) for v in col)
            img.putpixel((x, y), (28, 34, 70, 255) if r > 26 else col + (255,))
    return img


def speed_lines(img, tt, col=(255, 255, 255, 150), n=16, x_dir=-1, y0=130, y1=900):
    """Streaks for the really fast bits."""
    lay = Image.new('RGBA', img.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    for i in range(n):
        r = random.Random(i * 31)
        y, ln, sp = r.randrange(y0, y1), r.randrange(180, 460), r.uniform(3200, 5200)
        x = (r.randrange(0, 2600) + x_dir * sp * tt) % 2600 - 400
        d.rectangle((x, y, x + ln, y + 5), fill=col)
    img.alpha_composite(lay)


def pop(tt, t0, k=0.5, dur=0.18):
    return 1 + k - k * core.ease(min(1, max(0, (tt - t0) / dur)), 'out')


def eyes(img, ep, tt, a, col=(255, 255, 255, 255)):
    """Only the eyes of someone in the dark (they look the way he faces)."""
    x0, y0, x1, y1 = a.bounds(tt, tight=True)
    f, h = a.facing(tt), y1 - y0
    s = max(1.0, a.scale(tt))
    cx, cy = (x0 + x1) / 2 + 3 * f * s, y0 + h * 0.36
    d = ImageDraw.Draw(img)
    for ex in (-3.2 * s, 1.6 * s):
        d.rectangle(ep.to_screen(tt, cx + ex, cy - 3 * s) + ep.to_screen(tt, cx + ex + 2.4 * s, cy + 2.4 * s), fill=col)


def bubble_over(img, ep, tt, a, text, dy=4):
    """A speech bubble on top of the darkness."""
    b = X.pixel_bubble(text)
    q = ep.out[0] / (ep.view[0] / ep.camera(tt)[2])
    b = big(b, q)
    x0, y0, x1, _ = a.bounds(tt, tight=True)
    bx, by = ep.to_screen(tt, (x0 + x1) / 2, y0 - dy)
    img.alpha_composite(b, (int(min(max(bx - b.width / 2, 8), img.width - b.width - 8)), int(max(110, by - b.height))))


@lru_cache(None)
def bill_frames():
    d = os.path.join(HERE, '..', 'out', 'ep06_assets', 'bill')
    return [Image.open(os.path.join(d, f)).convert('RGBA') for f in sorted(os.listdir(d))]


@lru_cache(None)
def clown_car(name):
    return Image.open(os.path.join(HERE, '..', 'out', 'ep06_assets', 'clown', name + '.png')).convert('RGBA')


def build(portrait=False):
    ep = core.Episode(TITLE, view=(384, 216), out=(1920, 1080), fps=30)
    ep.hud_label = 'PIPES'
    ep.stage = []                                   # pipes, props and extras: gone when the next scene starts
    M = {}
    far = dict(visible=False)
    mario = ep.char('mario', 'Mario', -200, **far)
    luigi = ep.char('luigi', 'Luigi', -200, **far)
    toad = ep.char('toad', 'Toad', -200, **far)
    goomba = ep.enemy('goomba', 'goomba', -200, **far)
    boo = ep.enemy('boo', 'boo', -200, **far)
    bowser = ep.enemy('bowser', 'bowser', -200, **far)
    cast = [mario, luigi, toad, goomba, boo, bowser]
    for a in cast:
        a.solid_jumps = False                       # pipe hops start beside a wall on purpose; the checker still looks
    HOVER = G - 10

    def pose(a, t, name):
        if a.kind == 'char':
            a.set_anim(t, name)

    def prop(name, img, x, y, t0, t1=1e6, z=3):
        a = core.Actor(ep, name, 'image', x=x, y=y, image=img, z=z, visible=False)
        a.show(t0); a.hide(t1); ep.stage.append(a)
        return a

    def extra(name, species, x, y=G, z=9, anim=None, face=1):
        a = ep.enemy(name, species, x, y=y, visible=False, z=z)
        a.solid_jumps = False
        a.face(-1, face)
        if anim:
            a.set_anim(-1, anim)
        ep.stage.append(a)
        return a

    def scene(t, theme, lv, cx, z, music='Overworld', vol=0.5):
        for a in cast + ep.stage:
            a.hide(t)
        ep.stage.clear()
        ep.set_theme(t, theme); ep.set_level(t, lv)
        ep.cam_set(t, cx, None, z)
        if music:
            ep.music(t, music, theme=theme, vol=vol)

    def travel_ok(t0, t1):
        ep.allow(t0, t1, 'scenery', 'pose', 'floating', 'overlap', 'too_close', 'bubble_scenery', 'looks_away', 'wrong_way')

    def dive(t, a, p, h=20, sfx=True):
        """Hop onto the rim and sink in. Returns when he's gone."""
        t0 = t
        t = a.jump(t, x=p.x, y=p.y, h=h, dur=0.42, sfx='JumpSmall' if a is mario else None)
        pose(a, t + 0.04, 'Crouch')
        a.move(t + 0.06, 0.32, y=p.y + DEEP, kind='in')
        if sfx:
            ep.sfx(t + 0.06, 'PipeEnter', vol=0.7)
        a.hide(t + 0.4)
        travel_ok(t0, t + 0.42)
        return t + 0.4

    def float_in(t, p, dur=0.8):
        """The Boo glides over the pipe and down."""
        d = boo.move(t, dur, x=p.x, y=p.y - 14, kind='inout')
        boo.move(d, 0.35, y=p.y + DEEP, kind='in'); boo.hide(d + 0.36)
        travel_ok(t, d + 0.4)
        return d + 0.36

    def rise(t, a, p, to=None, face=1, dur=0.32, sfx=True, y=G):
        """Come up out of a pipe, then hop down to x = to."""
        a.at(t, p.x, p.y + DEEP, None, face); pose(a, t, 'Crouch'); a.show(t)
        if sfx:
            ep.sfx(t, 'PipeEnter', vol=0.7)
        t1 = a.move(t, dur, y=p.y, kind='out'); pose(a, t1, 'Idle')
        if to is not None:
            t1 = a.jump(t1 + 0.08, x=to, y=y, h=16, dur=0.36, sfx=None)
        travel_ok(t - 0.02, t1 + 0.02)
        return t1

    def cut(t):
        cards.fade_cut(ep, t, half=0.14)
        return t

    def bonk(t, a, blk, dur=0.56, to='used'):
        """Jump straight up until the head touches the block's underside. Returns (time of the hit, time of landing)."""
        pose(a, t, 'Jump')
        h = a.bounds(t + 0.01, tight=True)[1] - blk.bounds(t)[3]
        land = a.jump(t, h=h, dur=dur, sfx='JumpBig' if a is mario else None)
        ep.bump(blk, t + dur / 2, to=to)
        ep.allow(t + dur / 2 - 0.12, t + dur / 2 + 0.12, 'scenery')
        return t + dur / 2, land

    def number(t, x, y, text, size=90, dur=0.9, color=None, up=26):
        """A damage number that pops at a spot in the world and floats up."""
        def fn(img, tt, ep_, t0=t):
            u = (tt - t0) / dur
            sx, sy = ep_.to_screen(tt, x, y - up * core.ease(u, 'out'))
            X.paste_center(img, X.scaled(X.label(text, size, color=color or WHITE), pop(tt, t0, 0.8, 0.12)), sx, sy)
        ep.overlay(t, t + dur, fn, z=47)

    def banner(t0, t1, text, size=170, y=330, shake=False):
        def fn(img, tt, ep_):
            dx = 8 * math.sin(tt * 70) if shake and tt < t0 + 0.35 else 0
            X.paste_center(img, X.scaled(X.title(text, size), pop(tt, t0)), 960 + dx, y)
        ep.overlay(t0, t1, fn, z=48)

    # ================= 1 HOOK =================
    lv0 = world.Level(30).ground(0, 29)
    p0 = Pipe(lv0, 12)
    ep.hud(-1, False)
    hooks = ['SMB3', 'SML2', 'MarioInKA', 'WarioLand', GHOST]
    t, step = 0.0, 0.66
    for i, th in enumerate(hooks):
        t0 = t
        ep.set_theme(t0 if i else -1, th); ep.set_level(t0 if i else -1, lv0)
        ep.music(t0, 'GhostHouse' if th == GHOST else 'Overworld', theme=th, vol=0.5)
        last = i == len(hooks) - 1
        p0.front(ep, th, t0 if i else -1, t0 + (step if not last else 5))
        if i:
            ep.flash(t0, 0.18, strength=0.25); ep.glitch(t0 - 0.03, 0.2)
            mario.at(t0, p0.x, p0.y + DEEP, 'Crouch', 1); mario.set_anim(t0 + 0.1, 'Jump')
        else:                                       # frame one: already bursting out
            mario.show(-1); mario.at(-0.12, p0.x, p0.y + 30, 'Jump', 1)
        ep.sfx(t0, 'PipeEnter', vol=0.7)
        a0 = t0 if i else -0.12
        mario.move(a0, 0.18, y=p0.y - 20, kind='out')
        mario.set_anim(a0 + 0.18, 'JumpDown'); mario.move(a0 + 0.18, 0.12, y=p0.y, kind='in'); mario.set_anim(a0 + 0.3, 'Idle')
        if not last:
            mario.set_anim(t0 + 0.44, 'Crouch'); mario.move(t0 + 0.45, 0.2, y=p0.y + DEEP, kind='in')
            t = t0 + step
    boo.at(t, p0.x - 46, p0.y + 6, None, 1); boo.show(t)          # ...and somebody is right behind him
    boo.move(t + 0.4, 0.7, x=p0.x - 24, y=p0.y - 2, kind='inout')
    travel_ok(-1, t + 1.0)
    ep.cam_set(0, p0.x + 6, None, 1.7)
    ep.allow(0, 8, 'edge_lurk', 'flicker', 'offscreen_event', 'too_close', 'looks_away')
    mario.face(t + 1.15, -1); boo.set_anim(t + 1.2, 'boo_shy')
    mario.hop(t + 1.2, 10, 0.3)
    ep.emote(mario, t + 1.2, t + 1.8, '!!!')
    t = t + 1.9
    ep.music_stop(t)
    mario.hide(t); boo.hide(t)
    cards.logo_sting(ep, t, 2.6)
    t += 2.6

    # ================= 2 THE SIGN =================
    M['home'] = t
    lvH = world.Level(44).ground(0, 43)
    pH = Pipe(lvH, 14)
    scene(t, 'SMB3', lvH, 146, 1.6)
    pH.front(ep, 'SMB3', t)
    prop('sign', map_object(64), 184, G, t)
    signstar = ep.item('signstar', 'star', 182, 146, visible=False, z=6); signstar.show(t)
    ep.set_jumps(t, 0); ep.hud(t)
    mario.at(t, 8, G, 'Run', 1); mario.show(t)
    t = mario.walk(t, 140, speed=130)
    mario.set_anim(t + 0.05, 'LookUp')
    e = ep.emote(mario, t + 0.15, t + 1.15, 'A STAR?')
    mario.set_anim(e, 'Idle')
    e = ep.emote(mario, e + 0.05, e + 1.0, 'SHORTCUT!')
    t = mario.walk(e, 206, speed=130, end_anim=None)
    t = dive(t, mario, pH); ep.count(t - 0.3)
    t = cut(t + 0.18)
    signstar.hide(t)

    # ================= 3 GAME BOY =================
    M['gameboy'] = t
    gb0 = t
    lvP = world.Level(130).ground(0, 129)
    pa, pb = Pipe(lvP, 6), Pipe(lvP, 104)
    scene(t, 'SML2', lvP, 186, 1.6)
    pa.front(ep, 'SML2', t); pb.front(ep, 'SML2', t)
    blk = ep.block('batteryblock', 14, 7); blk.vis = [(-1e9, False)]; blk.show(t); ep.stage.append(blk)
    t = rise(t + 0.1, mario, pa, to=178)
    low = t + 0.2
    ep.sfx(low, 'MenuTak'); ep.sfx(low + 0.14, 'MenuTak')
    e = ep.emote(mario, low + 0.25, low + 1.35, 'LOW BATTERY?!')
    t = mario.walk(e, 232, speed=120)
    ep.cam_move(e, 0.7, cx=232)
    hit, j = bonk(t + 0.1, mario, blk)
    ep.sfx(hit + 0.05, 'ItemPop')
    bat = prop('battery', battery_item(), 232, 112, hit + 0.05, z=12)
    bat.move(hit + 0.05, 0.3, y=108, kind='out'); b1 = bat.move(hit + 0.4, 0.5, x=270, y=G, arc=26)
    t = max(j, b1) + 0.1
    t = mario.walk(t, 262, speed=110)
    bat.hide(t)
    ep.sfx(t, 'PowerUp'); ep.sparkles(t, mario)
    charge = t                                                     # the needle goes up... and does not stop
    for k in range(7):
        ep.sfx(t + 0.1 + k * 0.13, f'Combo{k + 1}', vol=0.6)
    mario.shiver(t + 0.45, 0.75, amp=1.2, rate=14)
    ep.music_stop(t)
    t += 1.25
    turbo = t
    ep.sfx(t, 'Rocket'); ep.shake(t, 0.5, 4); ep.flash(t, 0.2, strength=0.35)
    ep.music(t, 'Starman', theme='SML2', vol=0.6)
    ep.voice(mario, t + 0.05, 'herewego')
    ep.cam_move(charge + 0.1, 1.0, cx=292)
    dist, dur_ = 1140, 3.0
    mario.set_anim(t, 'RunMax')
    ep.follow(t, t + 40, mario, dx=30)
    mob, x0 = [], 262
    for i in range(14):
        gx = 470 + i * 58
        g = extra(f'mob{i}', 'goomba', gx, face=-1)
        th = turbo + dur_ * (gx - 14 - x0) / dist
        g.show(turbo - 1.2); g.knock(th, dx=150, sfx=None); g.hide(th + 1.5)
        ep.sfx(th, f'Combo{min(7, i + 1)}', vol=0.7)
        ep.score(th, gx, G - 30, (100, 200, 400, 800)[min(3, i // 2)] if i < 8 else 1000 if i < 11 else 2000)
        ep.shake(th, 0.12, 2)
        mob.append(g)
    ep.allow(turbo - 0.1, turbo + dur_ + 1.6, 'overlap', 'too_close', 'offscreen_event', 'scenery', 'pose', 'edge_lurk', 'flicker')
    t = mario.move(turbo, dur_, x=x0 + dist, kind=core.drive(dur_, accel=0.15, stop=0.35))
    mario.set_anim(t - 0.3, 'Skid'); mario.set_anim(t, 'Idle')
    ep.overlay(turbo + 0.1, t - 0.3, lambda img, tt, ep_: speed_lines(img, tt, (255, 255, 255, 170)), z=43)
    e = ep.emote(mario, t + 0.1, t + 1.0, 'WAHOO!')
    M['turbo'] = turbo + 1.6
    die = e + 0.1                                                  # and that was the whole battery
    steps = [die + k * 0.24 for k in range(5)]
    for s_ in steps:
        ep.sfx(s_, 'MenuTak', vol=0.8)
    ep.music_stop(die + 0.1)
    ep.sfx(steps[-1], 'PowerDown', vol=0.8)
    dark = steps[-1]
    t = dark + 1.0
    # one pair of eyes behind him, then all of them
    angry = []
    order = [3, 0, 7, 1, 10, 5, 2, 12, 9, 4, 6, 13, 8, 11]
    opens = {}
    for i in range(14):
        g = extra(f'angry{i}', 'goomba', x0 + dist - 34 - i * 21, z=8)
        g.show(dark + 0.1); angry.append(g)
        r = order.index(i)
        opens[i] = t + (0 if r == 0 else 0.95 + r * 0.085)
        ep.sfx(opens[i], 'MenuTok', vol=0.55)
    ep.allow(dark, dark + 12, 'overlap', 'too_close', 'edge_lurk', 'flicker', 'offscreen_event', 'scenery', 'looks_away')
    ep.cam_follow[-1] = (turbo, dark - 0.05, mario, 30)
    ep.cam_set(dark - 0.05, x0 + dist + 30, None, 1.6)
    ep.cam_move(dark + 0.2, 0.9, cx=x0 + dist - 56)
    t = opens[order[-1]] + 0.45
    dots = t
    mario.face(t + 0.65, -1)
    look = t + 0.75
    bolt = look + 0.35                                             # a flicker of power: they are all right there
    ep.sfx(bolt, 'OnOffSwitch')
    M['eyes'] = bolt + 0.1
    ep.voice(mario, bolt + 0.3, 'nooo')
    run = bolt + 0.55
    mario.face(run, 1)
    ep.follow(run, run + 9, mario, dx=-56)
    w = mario.walk(run, pb.x - 32, speed=175, end_anim=None)
    for i, g in enumerate(angry):
        g.move(run + 0.08 + i * 0.015, (pb.x - 32 - x0 - dist) / 175 + 0.15, x=pb.x - 62 - i * 17)
    for k in range(int((w - run) / 0.13)):
        ep.sfx(run + k * 0.13, 'MenuTok', vol=0.3)
    t = dive(w, mario, pb); ep.count(t - 0.3)
    end_gb = t + 0.55
    ep.cam_follow[-1] = (run, end_gb, mario, -56)
    ep.sfx(t + 0.1, 'HitGround', vol=0.8); ep.shake(t + 0.1, 0.3, 4)

    sparks = [(bolt, 0.16), (bolt + 0.22, 0.08), (run + 0.75, 0.1), (run + 0.92, 0.2), (w - 0.35, 0.12), (w - 0.15, 0.3)]
    for s_, _ in sparks[2:]:
        ep.sfx(s_, 'OnOffSwitch', vol=0.6)

    def gameboy(img, tt, ep_):
        lit = any(a_ <= tt < a_ + d_ for a_, d_ in sparks)
        lvl = sum(1 for s_ in steps if tt >= s_)
        k = 0 if lit else (0, 0.3, 0.52, 0.7, 0.86, 1.0)[lvl]
        if k:
            img.alpha_composite(Image.new('RGBA', img.size, (6, 6, 8, int(255 * k))))
        if tt >= dark and not lit:
            if mario.visible(tt) and not (tt < look and (tt % 1.7) > 1.6):
                eyes(img, ep_, tt, mario)
            for i, g in enumerate(angry):
                if tt >= opens[i] and not (tt < dots and (tt + i * 0.37) % 1.3 > 1.22):
                    eyes(img, ep_, tt, g)
            if dots <= tt < dots + 0.65:
                bubble_over(img, ep_, tt, mario, '...')
        if tt < dark:                                              # the battery, top right under the name
            x, y = 1590, 118
            d = ImageDraw.Draw(img)
            pct = 5 if tt < charge else int(5 + 994 * min(1, (tt - charge) / 1.1)) if tt < die else max(0, 999 - int(999 * (tt - die) / (dark - die)))
            if tt < charge and int((tt - low) * 5) % 2:
                return
            over = min(1.9, pct / 100) if pct > 100 else pct / 100
            jx = 5 * math.sin(tt * 90) if pct > 150 and tt < die else 0
            d.rectangle((x + jx, y, x + jx + 150, y + 70), fill=(24, 24, 28), outline=(236, 236, 236), width=7)
            d.rectangle((x + jx + 151, y + 20, x + jx + 164, y + 50), fill=(236, 236, 236))
            d.rectangle((x + jx + 13, y + 13, x + jx + 15 + int(122 * min(1, over)), y + 57), fill=(255, 70, 60) if pct < 25 else (120, 220, 90))
            n = X.label(f'{pct}%', 64 if pct > 100 else 48, color=WHITE if pct >= 25 else RED)
            X.paste_center(img, n, x + 82 + jx, y + 118)
    ep.overlay(low, end_gb, gameboy, z=45)
    t = cut(end_gb)

    # ================= 4 GHOST HOUSE =================
    M['ghost'] = t
    lvN = world.Level(60).ground(0, 59)
    pa, pb = Pipe(lvN, 4), Pipe(lvN, 28)
    scene(t, GHOST, lvN, 170, 1.6, music='GhostHouse', vol=0.7)
    pa.front(ep, GHOST, t); pb.front(ep, GHOST, t)
    t = rise(t + 0.1, mario, pa, to=140)
    mario.face(t + 0.25, -1); mario.face(t + 0.65, 1)
    t = mario.walk(t + 1.0, 214, speed=60)
    ep.cam_move(t - 1.0, 1.4, cx=204)
    ep.allow(t - 2, t + 40, 'floating', 'looks_away', 'overlap', 'too_close', 'offscreen_event', 'edge_lurk', 'flicker', 'hud_covers')

    def creep(a, t, x, y, dur, fade=True):
        """Sneaks up behind him; freezes, face hidden, the moment he looks."""
        if fade:
            a.at(t, y=y); a.show(t); a.fade(t, 0.35, 0.0, 1.0)
        return a.move(t, dur, x=x, y=y, kind='inout', face=1)

    # 1: just the one
    ep.sfx(t, 'DoorOpen', vol=0.7)
    boo.at(t, 128, HOVER, 'boo', 1)
    c1 = creep(boo, t + 0.2, 176, HOVER, 1.0)
    mario.face(c1, -1); boo.set_anim(c1, 'boo_shy'); ep.sfx(c1, 'MenuTok')
    e = ep.emote(mario, c1 + 0.2, c1 + 1.0, '?')
    # 2: five
    mario.face(e, 1); boo.set_anim(e + 0.05, 'boo')
    t = mario.walk(e + 0.1, 252, speed=80)
    rnd = random.Random(5)
    few = []
    for i, (x, y) in enumerate(((196, HOVER - 30), (170, HOVER - 6), (166, HOVER - 46), (140, HOVER - 24))):
        a = extra(f'few{i}', 'boo', max(126, x - 60), y=y, z=8); a.set_anim(t, 'boo'); few.append(a)
        creep(a, t - 0.4 + i * 0.1, x, y, 0.9)
    creep(boo, t - 0.4, 218, HOVER, 0.9, fade=False)
    t += 0.75
    mario.face(t, -1); ep.sfx(t, 'MenuTok'); ep.sfx(t + 0.02, 'HitGround', vol=0.5)
    for a in few + [boo]:
        a.set_anim(t, 'boo_shy')
    e = ep.emote(mario, t + 0.25, t + 1.15, '?!')
    # 3: he pretends nothing is there. The room fills up.
    mario.face(e, 1)
    for a in few + [boo]:
        a.set_anim(e + 0.05, 'boo')
    t = mario.walk(e + 0.1, 322, speed=90)
    ep.cam_move(e + 0.1, 1.6, cx=262, z=1.2)
    creep(boo, e + 0.3, 286, HOVER, 1.3, fade=False)
    crowd = []
    spots = [(x + (18 if r % 2 else 0), HOVER - r * 25) for r in range(5) for x in range(118, 282, 34)]
    for i, (x, y) in enumerate(spots):
        if y == HOVER and x > 250 or math.hypot(x - 178, y - 8 - 118) < 50:          # room for him, and for the giant one
            continue
        a = extra(f'crowd{i}', 'boo', max(116, x - 40), y=y, z=7); a.set_anim(e, 'boo'); crowd.append(a)
        creep(a, e + 0.5 + rnd.uniform(0, 1.2), x, y, 0.8)
    for i, a in enumerate(few):
        a.fade(e + 0.5, 0.5, 1.0, 0.0); a.hide(e + 1.0)
    huge = extra('hugeboo', 'boo', 150, y=G - 34, z=6); huge.set_anim(e, 'boo'); huge.grow(-9, 0.01, 5.2, 5.2, 'linear')
    creep(huge, e + 1.5, 176, G - 30, 0.9)
    for k in range(6):
        ep.sfx(e + 0.6 + k * 0.22, 'HitGround', vol=0.25 + 0.08 * k)
    t = max(t, e + 2.6)
    ep.music_stop(t)
    t += 0.6
    M['crowd'] = t - 0.2
    mario.set_anim(t, 'Idle'); mario.face(t + 0.35, -1)            # very slowly, he looks
    lookt = t + 0.4
    ep.sfx(lookt, 'MessageBlock'); ep.shake(lookt, 0.3, 3)
    for a in crowd + [boo, huge]:
        a.set_anim(lookt, 'boo_shy')
    mario.hop(lookt + 0.02, 12, 0.3)
    e = ep.emote(mario, lookt + 0.35, lookt + 1.5, 'MAMA MIA')
    # lights out: nothing but eyes, all round him
    out0 = e + 0.15
    ep.sfx(out0, 'OnOffSwitch')
    for a in crowd + [boo, huge]:
        a.set_anim(out0 + 0.05, 'boo')
    ask = out0 + 1.5
    boo.move(out0 + 0.4, 0.7, x=298, kind='inout')
    ep.cam_move(out0 + 0.3, 1.1, cx=290, z=1.6)
    lamp = ask + 1.6
    ep.sfx(lamp, 'OnOffSwitch')
    for a in crowd + [huge]:
        a.set_anim(lamp + 0.1, 'boo_shy')
    boo.set_anim(lamp + 0.1, 'boo_shy')

    def lights_out(img, tt, ep_):
        img.alpha_composite(Image.new('RGBA', img.size, (4, 3, 10, 255)))
        eyes(img, ep_, tt, mario)
        for i, a in enumerate(crowd + [huge]):
            if tt > out0 + 0.25 + (i % 7) * 0.05 and (tt + i * 0.41) % 1.4 < 1.3:
                eyes(img, ep_, tt, a, (255, 90, 80, 255) if a is huge else WHITE)
        if tt > out0 + 0.3:
            eyes(img, ep_, tt, boo)
        if ask <= tt:
            bubble_over(img, ep_, tt, boo, '...CAN I COME?')
    ep.overlay(out0, lamp, lights_out, z=44)
    M['boo'] = lamp + 0.5
    t = ep.emote(mario, lamp + 0.7, lamp + 1.5, 'SURE!')
    boo.set_anim(t, 'boo'); ep.sfx(t, '1UP'); ep.sparkles(t, boo)
    ep.cam_move(t, 0.7, cx=262, z=1.2)
    ep.sfx(t + 0.1, 'ClapLong', vol=0.8)                           # the whole room is so happy for him
    ep.music(t, 'Overworld', theme='SMW', vol=0.4)
    for i, a in enumerate(crowd + [huge, boo]):
        a.set_anim(t + 0.03 * (i % 6), 'boo')
        for k in range(3):
            y0_ = a.xy(t)[1]
            s0 = t + 0.05 * (i % 6) + k * 0.42
            a.move(s0, 0.2, y=y0_ - 11, kind='out'); a.move(s0 + 0.2, 0.2, y=y0_, kind='in')
    t += 1.5
    ep.cam_move(t, 0.8, cx=390)
    mario.face(t, 1)
    d2 = float_in(t, pb)
    w = mario.walk(t + 0.1, pb.x - 32, speed=170, end_anim=None)
    t = dive(max(w, d2 + 0.05), mario, pb, sfx=False); ep.count(t - 0.3)
    t = cut(t + 0.18)

    # ================= 5 RPG =================
    M['rpg'] = t
    TH = 'YoshiIsland'
    lvQ = world.Level(60).ground(0, 59)
    pa, pb = Pipe(lvQ, 5), Pipe(lvQ, 36)
    scene(t, TH, lvQ, 234, 1.5)
    pa.front(ep, TH, t); pb.front(ep, TH, t)
    goomba.at(t, 312, G, 'goomba', -1); goomba.show(t)
    e1 = rise(t + 0.1, mario, pa, to=172)
    boo.at(t + 0.5, pa.x, pa.y + DEEP, 'boo', 1); boo.show(t + 0.5)
    b1 = boo.move(boo.move(t + 0.5, 0.35, y=pa.y - 14, kind='out'), 0.5, x=146, y=HOVER, kind='inout'); travel_ok(t + 0.5, b1)
    ep.allow(t, t + 90, 'floating')
    t = max(e1, b1)
    mario.walk(t - 0.3, 224, speed=100); t = boo.move(t, 0.6, x=184, kind='inout') + 0.05
    ep.sfx(t, 'CircleOut', vol=0.8)
    ep.flash(t, 0.15, strength=0.3); ep.flash(t + 0.22, 0.15, strength=0.3)
    ep.music(t, 'Boss', theme=TH, vol=0.45)
    ep.emote(goomba, t + 0.1, t + 0.8, '!')
    t += 0.9
    menu_t0 = t
    log, sel, opts = [(t, 'A WILD GOOMBA APPEARS!')], [(t, 0)], [(t, ('JUMP', 'RUN', 'SNACK'))]

    def say(t, text, sfx=None):
        log.append((t, text))
        if sfx:
            ep.sfx(t, sfx)

    def pick(t, i):
        sel.append((t, i)); ep.sfx(t, 'MenuTok')
    ep.sfx(t, 'MessageBlock')
    t += 1.5
    say(t, 'JUMP IS SOLD SEPARATELY.', 'NotCorrect')               # Mario. Can't. Jump.
    mario.set_anim(t + 0.1, 'LookUp'); M['jump_dlc'] = t + 0.8
    t += 1.8
    mario.set_anim(t, 'Idle'); pick(t, 1)
    t += 0.4
    say(t, "YOU CAN'T OUTRUN A GOOMBA.", 'NotCorrect')
    t += 1.6
    pick(t, 2)
    t += 0.4
    say(t, 'THE GOOMBA LOVES SNACKS!', 'Item')
    snack = ep.item('snack', 'mushroom', 232, 176, visible=False, z=25)
    snack.show(t + 0.1); snack.move(t + 0.1, 0.5, x=310, y=G - 4, arc=26); snack.hide(t + 0.6)
    ep.allow(t, t + 1.4, 'overlap', 'too_close')
    ep.sfx(t + 0.6, 'PowerUp'); ep.sparkles(t + 0.6, goomba)
    t += 1.4
    say(t, 'GOOMBA JOINED THE PARTY!', '1UP')
    t = goomba.hop(t + 0.05, 10, 0.3)
    t = goomba.hop(t + 0.05, 10, 0.3) + 0.3
    goomba.move(t, 0.7, x=262); goomba.face(t + 0.72, 1)
    t += 0.8
    # --- and then the real one
    ep.music_stop(t)
    say(t, '...', None)
    t += 0.5
    for k in range(3):
        ep.sfx(t + k * 0.42, 'HitGround', vol=0.55 + k * 0.15); ep.shake(t + k * 0.42, 0.3, 2 + k)
    ep.cam_move(t + 0.6, 0.9, cx=286, z=1.25)
    e = ep.emote(goomba, t + 0.3, t + 1.0, '?!')
    t += 1.2
    bowser.at(t, 530, G, 'bowser', -1); bowser.show(t)
    ep.allow(t, t + 3, 'offscreen_event', 'edge_lurk')
    for k in range(3):
        t = bowser.move(t, 0.26, x=530 - 54 * (k + 1), face=-1)
        ep.sfx(t, 'HitGround', vol=0.9); ep.shake(t, 0.25, 4)
        t += 0.12
    boss0 = t
    ep.music(t, 'FinalBoss', theme=TH, vol=0.5)
    opts.append((t, ('JUMP', 'GOOMBA', 'SNACK', '???'))); sel.append((t, 0))
    say(t, 'BOWSER BLOCKS THE WAY! LV 99', 'MessageBlock')
    bowser.set_anim(t, 'bowser_fire')
    hp = [(t, 99999)]
    e = ep.emote(bowser, t + 0.5, t + 1.7, 'HA HA')
    bowser.set_anim(e, 'bowser')
    t = e + 0.1
    # turn 1: the Goomba
    pick(t, 1); t += 0.45
    say(t, 'GOOMBA USED HEADBUTT!')
    ep.allow(t, t + 2.2, 'overlap', 'too_close', 'looks_away')
    h1 = goomba.move(t + 0.5, 0.28, x=330, kind='in')
    ep.sfx(h1, 'Kicked', vol=0.8); ep.effect(h1, 'star_hit', 342, G - 12, dur=0.2)
    number(h1, 366, G - 52, '1', 110); hp.append((h1, 99998))
    goomba.move(h1, 0.4, x=262, arc=18, face=1); goomba.face(h1 + 0.41, 1)
    t = h1 + 0.95
    say(t, 'IT TICKLES.')
    e = ep.emote(bowser, t + 0.1, t + 0.9, 'HEH', voice=NOVOICE)
    t = max(e, t + 1.2)
    # his turn
    say(t, 'BOWSER USED FIRE!')
    bowser.set_anim(t + 0.3, 'bowser_fire'); ep.sfx(t + 0.45, 'BowserFire')
    fires = []
    for k in range(3):
        f = ep.effect(t + 0.45 + k * 0.1, 'boom', 340, G - 26 + k * 4, dur=0.62, log=False); f.move(t + 0.45 + k * 0.1, 0.55, x=234 - k * 6, y=G - 14); fires.append(f)
    hitm = t + 1.0
    ep.shake(hitm, 0.4, 5); ep.sfx(hitm, 'HPLose'); ep.flash(hitm, 0.2, (255, 120, 40), 0.4)
    number(hitm, 224, G - 44, '9998', 120, color=RED)
    mario.shiver(hitm, 0.5, 2, 12)
    ep.voice(mario, hitm + 0.02, 'ouch')
    bowser.set_anim(hitm + 0.2, 'bowser')
    party = [(boss0, 9999), (hitm, 1)]
    t = hitm + 0.9
    say(t, 'MARIO HAS 1 HP LEFT.')
    t += 1.3
    # turn 2: it worked last time
    pick(t, 2); t += 0.45
    say(t, 'BOWSER LOVES SNACKS TOO!', 'Item')
    snack2 = ep.item('snack2', 'mushroom', 232, 176, visible=False, z=25)
    snack2.show(t + 0.1); snack2.move(t + 0.1, 0.55, x=362, y=G - 34, arc=30); snack2.hide(t + 0.66)
    ep.allow(t, t + 1.6, 'overlap', 'too_close', 'offscreen_event')
    gr = t + 0.8
    ep.sfx(gr, 'PowerUpMega')
    bowser.grow(gr, 0.9, 1.0, 1.8, 'inout'); ep.shake(gr + 0.2, 0.9, 4)
    bowser.move(gr, 0.9, x=386, face=-1)
    ep.cam_move(gr, 0.9, cx=292, z=1.05)
    hp.append((gr + 0.5, 999999))
    t = gr + 1.2
    M['bigbowser'] = t
    say(t, 'OOPS.')
    e = ep.emote(goomba, t + 0.1, t + 0.9, 'OOPS')
    t = max(e, t + 1.2)
    # turn 3: the crazy one
    ep.music_stop(t)
    pick(t, 3); t += 0.7
    say(t, 'IT IS THE BOO. ARE YOU SURE?')
    opts.append((t, ('YES', 'YES', 'YES', 'YES'))); sel.append((t, 0))
    boo.set_anim(t, 'boo_shy')
    t += 1.6
    pick(t, 3); t += 0.35
    say(t, 'OK THEN.'); ep.sfx(t, 'CheckPoint')
    boo.set_anim(t + 0.2, 'boo')
    t += 0.7
    menu_t1 = t
    ult = t
    ep.hud(ult, False)

    def cutin(img, tt, ep_, t0=ult):
        """The anime cut-in: his tiny face, enormous."""
        u = min(1, (tt - t0) / 0.18)
        v = max(0, (tt - t0 - 1.45) / 0.2)
        img.alpha_composite(Image.new('RGBA', img.size, (10, 6, 34, 190)))
        lay = Image.new('RGBA', img.size, (0, 0, 0, 0)); d = ImageDraw.Draw(lay)
        h = 230 * core.ease(u, 'out') * (1 - min(1, v))
        d.polygon([(0, 540 - h + 60), (1920, 540 - h - 60), (1920, 540 + h - 60), (0, 540 + h + 60)], fill=(112, 60, 220, 255))
        mask = lay.getchannel('A')
        ln = Image.new('RGBA', img.size, (0, 0, 0, 0)); speed_lines(ln, tt, (190, 150, 255, 255), 26, 1, 260, 820)
        lay.paste(ln, (0, 0), Image.composite(ln.getchannel('A'), Image.new('L', img.size, 0), mask))
        if h > 60:
            f = big(A.sheet('Enemy', TH).frame(122)[0], 25)
            f = f.crop((0, 0, f.width, f.height))
            x = int(760 - 1500 * (1 - core.ease(min(1, (tt - t0) / 0.28), 'out')) + 26 * (tt - t0))
            tmp = Image.new('RGBA', img.size, (0, 0, 0, 0)); tmp.alpha_composite(f, (max(0, x), 540 - f.height // 2))
            lay.paste(tmp, (0, 0), Image.composite(tmp.getchannel('A'), Image.new('L', img.size, 0), mask))
        img.alpha_composite(lay)
        if tt > t0 + 0.4 and v <= 0:
            X.paste_center(img, X.scaled(X.title('SPECIAL MOVE', 120), pop(tt, t0 + 0.4)), 960, 950)
    ep.sfx(ult, 'CutScene', vol=0.7); ep.sfx(ult + 0.02, 'Rocket', vol=0.8)
    M['cutin'] = ult + 0.8
    t = ult + 1.65
    ep.overlay(ult, t, cutin, z=49)
    # he starts to grow
    ep.allow(t, t + 14, 'overlap', 'too_close', 'offscreen_event', 'edge_lurk', 'looks_away', 'scenery', 'rotated', 'flicker')
    grow0 = t
    boo.z = 14                                                     # in front of everybody: he is about to fill the screen
    boo.move(t, 2.3, x=250, y=G - 14, kind='inout')
    boo.grow(t, 0.7, 1.0, 3.0, 'inout'); boo.grow(t + 0.8, 0.6, 3.0, 6.0, 'inout'); boo.grow(t + 1.5, 0.9, 6.0, 16.0, 'in')
    for k in range(12):
        ep.sfx(t + k * 0.19, f'Combo{min(7, k // 2 + 1)}', vol=0.7)
    ep.shake(t + 0.5, 2.0, 5)
    ep.sfx(t, 'PowerUpMega', vol=0.8)
    e = ep.emote(bowser, t + 0.95, t + 1.7, 'UH OH', voice=NOVOICE)
    M['grow'] = t + 1.3
    t += 2.35
    spc = t
    word = spc + 3.0

    def cosmos(img, tt, ep_, t0=spc):
        """Seen from space: the Boo is bigger than the world."""
        img.paste(space(), (0, 0))
        u = core.ease(min(1, (tt - t0) / 2.2), 'inout')
        b = big(A.sheet('Enemy', TH).frame(122 if tt > word - 0.35 else 123)[0], 16 + 50 * u)
        X.paste_center(img, b, 1300, 1500 - 900 * u)
        p = big(planet(), 5)
        X.paste_center(img, p, 300, 820 + 6 * math.sin(tt * 2))
        if tt >= word:
            X.paste_center(img, big(X.pixel_bubble('boo.'), 5), 560, 230)
    boom = word + 1.35
    ep.overlay(spc, boom, cosmos, z=48)
    ep.sfx(spc + 0.1, 'PowerUpWeird', vol=0.5)
    M['space'] = word + 0.5
    # ...and that is all it takes
    ep.flash(boom, 0.9, strength=1.0)
    ep.sfx(boom, 'BobombExplode', vol=1.0); ep.sfx(boom + 0.1, 'BowserFall', vol=0.8); ep.shake(boom, 1.6, 11)
    boo.grow(boom - 0.1, 0.05, 16.0, 1.0, 'linear'); boo.at(boom - 0.05, 184, HOVER, 'boo_shy', 1)
    hp.append((boom + 0.5, 0))
    rnd = random.Random(11)
    for k in range(26):
        tk = boom + 0.12 + k * 0.05
        number(tk, rnd.uniform(300, 430), rnd.uniform(70, 170), rnd.choice(('9999', '99999', '9999999')), rnd.choice((80, 110, 150)), 0.7, rnd.choice((WHITE, GOLD, RED)))
        if k % 3 == 0:
            ep.effect(tk, 'boom', rnd.uniform(340, 430), rnd.uniform(100, 180), dur=0.3, log=False); ep.sfx(tk, 'HPLose', vol=0.45)
    bowser.set_anim(boom, 'bowser_fire'); bowser.shiver(boom, 1.3, 3, 15)
    fly = boom + 1.4
    ep.sfx(fly, 'Cannon'); ep.voice(goomba, fly + 0.1, 'wahoo')
    bowser.spin(fly, 0.9, 3); bowser.grow(fly, 0.9, 1.8, 0.25, 'linear'); bowser.move(fly, 0.9, x=440, y=34, kind='out', face=-1); bowser.hide(fly + 0.92)
    ep.effect(fly + 0.92, 'twinkle', 440, 30, dur=0.4); ep.sfx(fly + 0.95, 'Coin', vol=0.7)
    t = fly + 1.5
    menu2_t0 = t
    ep.hud(t, True)
    say(t, 'BOWSER HAS LEFT THE PLANET.', 'MessageBlock')
    opts.append((t, ('', '', '', ''))); sel.append((t, 9))
    ep.cam_move(t, 0.6, cx=262, z=1.5)
    t += 1.6
    say(t, 'MARIO GAINED 0 EXP.', 'NotCorrect')
    mario.face(t, -1)
    t = ep.emote(mario, t + 0.9, t + 2.4, "I'M GLAD\nYOU'RE NICE")
    mario.face(ep.last_bubble[0] + 0.02, -1)                       # said to the Boo, nobody else
    boo.hop(t, 6, 0.25)
    t += 0.45

    def menu(img, tt, ep_):
        p = Image.new('RGBA', (280, 59), (0, 0, 0, 0))
        d = ImageDraw.Draw(p)
        d.rounded_rectangle((0, 0, 279, 58), radius=3, fill=(20, 26, 90, 245), outline=(255, 255, 255))
        line, since = core._step(log, tt), max(k for k, v in log if k <= tt)
        p.alpha_composite(X.pixel_text(line[:1 + int((tt - since) * 45)], WHITE), (10, 9))
        o = core._step(opts, tt)
        gap = 84 if len(o) == 3 else 66
        for i, w_ in enumerate(o):
            if not w_:
                continue
            on = core._step(sel, tt) == i
            p.alpha_composite(X.pixel_text(w_, GOLD if on else (160, 170, 220, 255)), (24 + i * gap, 38))
            if on:
                d.polygon([(14 + i * gap, 38), (19 + i * gap, 42), (14 + i * gap, 46)], fill=(255, 226, 110))
        img.alpha_composite(big(p, 4), (90 if boss0 <= tt < menu2_t0 else 400, 120))

    def bar(img, x, y, w_, name, v, vmax, col):
        d = ImageDraw.Draw(img)
        d.rectangle((x - 6, y - 6, x + w_ + 6, y + 34), fill=(250, 250, 255), outline=(20, 16, 40), width=4)
        d.rectangle((x, y, x + w_, y + 28), fill=(90, 20, 40))
        if v > 0:
            d.rectangle((x, y, x + max(6, int(w_ * min(1, v / vmax))), y + 28), fill=col)
        img.alpha_composite(X.label(f'{name}  HP {v}', 34), (x - 6, y + 38))

    def hp_bars(img, tt, ep_):
        v = core._step(hp, tt)
        if v == 0:                                                 # it takes a moment to count down that far
            t0 = hp[-1][0]
            v = int(999999 * (1 - min(1, (tt - t0) / 0.8)))
        bar(img, 1390, 126, 440, 'BOWSER', v, 99999, (255, 170, 50) if v <= 99999 else (255, 70, 200))
        q = core._step(party, tt)
        bar(img, 100, 384, 360, 'MARIO', q, 9999, (90, 220, 90) if q > 100 else (255, 60, 50))
    ep.overlay(menu_t0, menu_t1, menu, z=45); ep.overlay(menu2_t0, t, menu, z=45)
    ep.overlay(boss0, menu_t1, hp_bars, z=44); ep.overlay(boom, fly + 1.2, hp_bars, z=44)
    ep.music(menu2_t0 + 0.2, 'Overworld', theme=TH, vol=0.4)
    mario.face(t, 1)
    ep.cam_move(t, 1.3, cx=510)
    d2 = float_in(t + 0.1, pb, 1.4)
    w = mario.walk(t + 0.1, pb.x - 60, speed=190, end_anim=None)
    goomba.walk(t, pb.x - 30, speed=190)
    ep.allow(t, w + 2, 'overlap', 'too_close')
    g1 = dive(max(w - 0.1, d2 - 0.1), goomba, pb, h=30, sfx=False)
    w = mario.walk(w, pb.x - 32, speed=190, end_anim=None)
    t = dive(max(w, g1 - 0.25), mario, pb); ep.count(t - 0.3)
    t = cut(t + 0.18)

    # ================= 6 KART RACE =================
    M['kart'] = t
    TK = 'NSMBU'
    lvT = world.Level(150).ground(0, 149)
    pa, pb = Pipe(lvT, 8), Pipe(lvT, 126)
    line = 1856                                                    # the finish line
    scene(t, TK, lvT, 296, 1.26, music=None)
    kart0 = t
    pa.front(ep, TK, t); pb.front(ep, TK, t)
    prop('gantry', V1.gantry(), line + 56, G, t, z=4)
    karts = []
    for i, (who, cup) in enumerate((('koopa', 'white'), ('bowserjr', 'fire'), ('hammerbro', 'white'))):
        x = 296 + i * 52
        frames, _ = core.ENEMY.get(who, ([115, 116], 8))
        r = extra(f'racer{i}', 'koopa', x, y=G - 20, z=8 + i * 2, anim=(frames, 10))
        pic = clown_car(cup)                                       # the real 3D car (art/wonder_clown.py), as wide as the game's sprite (37)
        c = core.Actor(ep, f'kart{i}', 'image', x=x, y=G - 3, image=pic, z=9 + i * 2, visible=False)
        c.grow(-9, 0.01, 37 / pic.size[0], 37 / pic.size[0], 'linear')
        ep.stage.append(c)
        r.show(t); c.show(t)
        karts.append((r, c))
    lak = extra('lakitu', 'lakitu', 250, y=128, z=12); lak.show(t)
    e1 = rise(t + 0.1, mario, pa, to=246)
    e2 = rise(t + 0.5, goomba, pa, to=212, sfx=False)
    boo.at(t + 0.8, pa.x, pa.y + DEEP, 'boo', 1); boo.show(t + 0.8)
    b1 = boo.move(boo.move(t + 0.8, 0.35, y=pa.y - 14, kind='out'), 0.35, x=pa.x + 30, y=HOVER - 24); travel_ok(t + 0.8, b1)
    t = max(e1, e2, b1) + 0.15
    count = [(t, 3), (t + 0.6, 2), (t + 1.2, 1), (t + 1.8, 0)]
    for c_, n in count[:3]:
        ep.sfx(c_, 'MenuTak')
    go = t + 1.8
    mario.set_anim(t, 'Crouch'); mario.shiver(t + 0.1, 1.6, 0.6, 10); mario.set_anim(go, 'Idle')    # ready, set...
    for i, (r, c) in enumerate(karts):
        for a in (r, c):
            a.shiver(t + 0.1, 1.65, amp=0.8, rate=13)
            a.move(go + 0.03 * (2 - i), 0.9, x=296 + i * 52 + 520, kind='in')
        for j in range(3):
            ep.effect(go + 0.08 + j * 0.12, 'smoke', 286 + i * 52 + j * 16, G - 6, dur=0.3, log=False)
    ep.sfx(go, 'CheckPoint'); ep.sfx(go + 0.02, 'Rocket')
    ep.music(go, 'Athletic', theme=TK, vol=0.5)
    ep.shake(go, 0.8, 3)
    ep.allow(kart0, go + 60, 'floating', 'overlap', 'too_close', 'edge_lurk', 'offscreen_event', 'looks_away', 'flicker', 'ride_contact',
             'rotated', 'pose', 'sliding', 'scenery')

    def lights(img, tt, ep_, count=tuple(count), go=go):           # hangs from Lakitu's cloud
        n = core._step(count, tt)
        x, y = ep_.to_screen(tt, lak.xy(tt)[0], lak.xy(tt)[1] + 3)
        d = ImageDraw.Draw(img)
        d.rounded_rectangle((x - 130, y, x + 130, y + 90), radius=20, fill=(24, 24, 34, 255), outline=(240, 240, 250, 255), width=6)
        for i in range(3):
            lit = (i < 4 - n) if n else True
            col = (80, 240, 120) if n == 0 else (255, 60, 50)
            d.ellipse((x - 114 + i * 78, y + 12, x - 48 + i * 78, y + 78), fill=col if lit else (70, 64, 80))
    ep.overlay(t, go + 1.0, lights, z=45)
    lak.move(go + 1.0, 0.5, y=20, kind='in')
    t = go + 1.1
    place = [(go + 0.3, 4)]
    ep.music_stop(t)
    t = ep.emote(mario, t + 0.2, t + 1.5, "WHERE'S\nMY KART?")
    # the item box
    box = ep.block('itembox', 21, 7); box.vis = [(-1e9, False)]; box.show(kart0); ep.stage.append(box)
    ep.cam_move(t, 0.6, cx=330)
    w = goomba.jump(t, x=290, h=52, dur=0.55, sfx=None)            # over Mario, not through him
    w = goomba.walk(w, 344, speed=190)
    goomba.z = 13
    mario.walk(t + 0.3, 300, speed=120); boo.move(t + 0.3, 0.7, x=262, y=HOVER, kind='inout')
    hit, j = bonk(w + 0.1, goomba, box, 0.6, to=None)
    box.hide(hit + 0.05); ep.sfx(hit + 0.04, 'BreakBlock')         # item boxes shatter
    for dx, up_y in ((-26, 20), (26, 20), (-15, 38), (15, 38)):
        ep.effect(hit + 0.05, 'debris', 344 + dx / 4, 124, dur=0.6, log=False).move(hit + 0.05, 0.6, x=344 + dx * 1.6, y=150, arc=up_y)
    ep.sfx(hit + 0.05, 'ItemPop')
    t = j + 0.1
    # the real 3D Bullet Bill (art/wonder_bill.py): the game's sprite is 32 px wide and went blurry this big
    fly = bill_frames(); S = 17 / fly[0].size[0]                    # S: as wide as the sprite was
    bill = extra('bill', 'bullet', 344, y=112, z=12); bill.show(hit + 0.05)
    bill.kind = 'image'; bill.image = fly[0]
    bill.sprite = lambda tt: (lambda im: (im, im.size[0] / 2, im.size[1]))(fly[int(tt * 20) % len(fly)])
    bill.grow(-9, 0.01, S, S, 'linear')
    bill.move(hit + 0.05, 0.3, y=100, kind='out'); bill.move(hit + 0.5, 0.45, x=392, y=G - 8, arc=10, face=1)
    ep.cam_move(hit + 0.4, 0.5, cx=360)
    t = max(t, hit + 1.0)
    ep.sfx(t, 'PowerUpMega'); bill.grow(t, 0.7, S, 3.4 * S, 'inout'); ep.shake(t + 0.2, 0.5, 3)
    t += 0.8
    e = ep.emote(mario, t, t + 0.8, 'WOW!')
    t = e
    # everybody on
    ride_y = bill.bounds(t, tight=True)[1] - bill.xy(t)[1]
    seats = [(mario, 10), (goomba, -8), (boo, -26)]
    for i, (a, dx) in enumerate(seats):
        s0 = t + i * 0.12
        a.jump(s0, x=392 + dx, y=G - 8 + ride_y + 1, h=34, dur=0.45, sfx='JumpSmall' if a is mario else None)
    t = t + 0.24 + 0.55
    ep.cam_move(t - 0.8, 0.8, cx=426)
    launch = t
    race = 5.6
    end_x = line - 70
    for a, dx in seats:
        a.face(launch - 0.2, 1)
    ep.sfx(t, 'Cannon'); ep.sfx(t + 0.02, 'Rocket'); ep.flash(t, 0.2, strength=0.4); ep.shake(t, 0.7, 6)
    ep.music(t, 'Starman', theme=TK, vol=0.55)
    ep.voice(mario, t + 0.1, 'letsgo')
    poof = bill.move(launch, race, x=end_x, kind=lambda u: 1 - (1 - (u if u < 0.12 else u)) ** 1.15, face=1)
    for a, dx in seats:
        a.ride(launch, poof, bill, dx, ride_y + 1)
    mario.set_anim(launch, 'CarryIdle')
    ep.follow(launch, poof, bill, dx=34)
    M['bullet'] = launch + 2.0
    # the others, one by one
    pass_t = [launch + 1.5, launch + 2.8, launch + 4.1]
    for i, (r, c) in enumerate(karts):
        tp = pass_t[i]
        xp = bill.xy(tp)[0] + 50
        for a in (r, c):
            y_ = a.xy(launch)[1]
            a.at(launch, x=xp - 150 * (tp - launch))
            a.move(launch, tp - launch, x=xp)
            a.move(tp, 0.8, x=xp + 380, y=y_ - 210, kind='out'); a.spin(tp, 0.8, 2); a.hide(tp + 0.8)       # up and away, ahead of the riders
        place.append((tp + 0.05, 3 - i))
        ep.sfx(tp, 'Kicked'); ep.sfx(tp + 0.05, 'BreakBlock', vol=0.8); ep.shake(tp, 0.35, 5); ep.effect(tp, 'boom', xp - 8, G - 18, dur=0.3)
    ep.voice('Koopa', pass_t[0] + 0.05, 'scream')
    ep.overlay(launch + 0.1, poof - 0.2, lambda img, tt, ep_: speed_lines(img, tt, (255, 255, 255, 150), 14), z=43)
    # poof, one step before the line
    ep.sfx(poof, 'PowerDown'); ep.effect(poof, 'puff', end_x, G - 24, dur=0.35); ep.effect(poof, 'puff', end_x + 16, G - 14, dur=0.35)
    bill.hide(poof); ep.music_stop(poof + 0.05)
    for a, dx, gx in ((mario, 10, line - 40), (goomba, -8, line - 74), (boo, -26, line - 100)):
        a.at(poof + 0.01, end_x + dx, G - 8 + ride_y + 1); a.jump(poof + 0.01, x=gx, y=HOVER if a is boo else G, h=4, dur=0.35, sfx=None)
        a.face(poof + 0.4, 1)
    ep.cam_set(poof, end_x + 34, None, 1.26); ep.cam_move(poof + 0.1, 0.6, cx=line + 14)
    t = poof + 0.6
    e = ep.emote(mario, t, t + 0.9, 'EZ', voice=('Mario', 'hmm'))
    t = mario.walk(e, line - 22, speed=36)                         # one more step...
    # ...and here it comes
    ep.sfx(t, 'HurryUp' if A.sound('HurryUp') else 'MenuTak'); ep.sfx(t + 0.12, 'MenuTak'); ep.sfx(t + 0.24, 'MenuTak')
    shell = extra('blueshell', 'koopa_shell', line - 230, y=70, z=30, anim=SHELL); shell.lock_theme(-1, TH)
    shell.grow(-9, 0.01, 1.6, 1.6, 'linear')
    shell.show(t + 0.1)
    warn = t
    s1 = shell.move(t + 0.1, 0.5, x=mario.xy(t)[0] + 26, y=118, kind='out')
    ep.sfx(t + 0.1, 'PropellerFly', vol=0.8)
    cx_, loops = mario.xy(t)[0], 2.6
    shell._seg(s1, s1 + 1.9, lambda u: (cx_ + 26 * math.cos(u * loops * 6.283), 118 + 7 * math.sin(u * loops * 6.283)))
    mario.set_anim(t + 0.5, 'LookUp')
    e = ep.emote(mario, t + 0.6, t + 1.3, '...')
    goomba.move(t + 1.0, 0.8, x=line - 100); goomba.face(t + 1.82, 1)          # his friends quietly step away
    boo.move(t + 1.0, 0.8, x=line - 126, kind='inout'); boo.face(t + 1.82, 1); boo.set_anim(t + 1.9, 'boo_shy')
    M['shell'] = s1 + 1.2
    slam = s1 + 2.1
    shell.move(s1 + 1.9, 0.08, x=cx_, y=104, kind='out'); shell.move(s1 + 1.98, 0.12, y=G - 30, kind='in'); shell.hide(slam)
    ep.flash(slam, 0.5, (150, 200, 255), 0.95); ep.sfx(slam, 'BobombExplode', vol=1.0); ep.shake(slam, 1.0, 10)
    for k in range(8):
        ep.effect(slam + 0.03 * k, 'boom', cx_ + 34 * math.cos(k * 0.8), G - 24 + 22 * math.sin(k * 0.8), dur=0.35, log=False).grow(slam + 0.03 * k, 0.3, 1.5, 3.4, 'out')
    ep.voice(mario, slam + 0.05, 'waaa')
    mario.set_anim(slam, 'AirSpin'); mario.spin(slam, 1.3, 4)
    fl = mario.move(slam, 1.3, x=pb.x, y=pb.y - 6, arc=104, face=1)          # straight over the line
    ep.cam_move(slam + 0.1, 1.1, cx=line + 70)
    win = slam + 0.45
    place.append((win, 1))
    mario.move(fl, 0.25, y=pb.y + DEEP, kind='in'); mario.hide(fl + 0.26); ep.sfx(fl, 'PipeEnter'); ep.count(fl)
    ep.sfx(win, 'ClapLong', vol=0.8); ep.sfx(win, '1UP', vol=0.7)
    M['win'] = win + 0.7

    def position(img, tt, ep_):
        n = core._step(place, tt)
        t0 = max(k for k, v in place if k <= tt)
        s = {1: '1ST', 2: '2ND', 3: '3RD', 4: '4TH'}[n]
        X.paste_center(img, X.scaled(X.title(s, 120), pop(tt, t0, 0.7, 0.2)), 190, 200)
    ep.overlay(go + 0.3, slam, position, z=46)

    def winner(img, tt, ep_, t0=win):
        X.paste_center(img, X.scaled(X.title('1ST PLACE', 150), pop(tt, t0)), 960, 300)
        if tt > t0 + 0.5:
            X.paste_center(img, X.pill('VEHICLE: EXPLOSION', 50, bg=(20, 16, 40, 235)), 960, 440)
    ep.overlay(win, win + 2.3, winner, z=46)
    t = win + 1.0
    boo.set_anim(t, 'boo')
    goomba.walk(t, pb.x - 34, speed=230); w = t + (pb.x - 34 - line + 100) / 230
    float_in(t, pb, 0.9)
    t = dive(max(w, fl + 0.4), goomba, pb, h=30, sfx=False)
    t = cut(max(t + 0.1, win + 2.3))

    # ================= 7 FIGHTING GAME =================
    M['fight'] = t
    lvR = world.Level(44).ground(0, 43)
    pa, pb = Pipe(lvR, 6), Pipe(lvR, 26)
    scene(t, CASTLE, lvR, 264, 1.15, music='Boss')
    ep.hud(t, False)
    pa.front(ep, CASTLE, t); pb.front(ep, CASTLE, t)
    sel0 = t
    # character select: the clock runs out on the wrong one
    fcur = [(t, 0), (t + 1.1, 2), (t + 2.2, 0), (t + 2.75, 1)]
    ban = t + 1.35
    for k, (c_, _) in enumerate(fcur[1:]):
        ep.sfx(c_, 'MenuTok')
    ep.sfx(ban, 'NotCorrect')
    lock = t + 3.05
    ep.sfx(lock, 'CheckPoint'); ep.sfx(lock + 0.3, 'NotCorrect', vol=0.7)
    sel1 = lock + 1.0

    def select(img, tt, ep_, t0=sel0):
        img.paste(Image.new('RGBA', img.size, (26, 14, 56, 255)))
        speed_lines(img, tt * 0.25, (54, 30, 104, 255), 20, -1, 0, 1080)
        X.paste_center(img, X.title('CHOOSE A FIGHTER', 104), 960, 130)
        d = ImageDraw.Draw(img)
        cur = core._step(fcur, tt)
        n = max(0, 3 - int(tt - t0))
        X.paste_center(img, X.scaled(X.label(str(n), 110, color=RED if n < 2 else WHITE), pop(tt, t0 + int(tt - t0), 0.4)), 960, 270)
        arts = (A.sheet('MarioBig', CASTLE).frame(A.sheet('MarioBig', CASTLE).anims['Idle'][0][0])[0], A.sheet('Enemy', CASTLE).frame(0)[0],
                A.sheet('Enemy', CASTLE).frame(123 if tt > ban else 122)[0])
        for i, (art, nm) in enumerate(zip(arts, ('MARIO', 'GOOMBA', 'BOO'))):
            x = 420 + i * 540
            d.rectangle((x - 200, 380, x + 200, 820), fill=(66, 50, 130) if i != cur else (240, 150, 40),
                        outline=(255, 255, 255) if i == cur else (120, 100, 190), width=12 if i == cur else 6)
            f = big(art.crop(art.getbbox()), 10)
            if i == 1:
                f = f.transpose(Image.FLIP_LEFT_RIGHT)
            X.paste_center(img, f, x, 600)
            X.paste_center(img, X.label(nm, 60), x, 880)
        if tt > ban:
            b = X.scaled(X.label('BANNED', 100, color=RED), pop(tt, ban, 0.9)).rotate(14, expand=True, resample=Image.BICUBIC)
            X.paste_center(img, b, 1500, 600)
        if tt > lock and int((tt - lock) * 12) % 2 == 0:
            d.rectangle((960 - 200, 380, 960 + 200, 820), outline=(255, 255, 120), width=26)
    ep.overlay(sel0, sel1, select, z=50)
    ring0 = t = sel1
    ep.flash(t, 0.3, strength=0.6)
    mario.at(t, 176, G, 'Idle', 1); mario.show(t); boo.at(t, 146, HOVER - 2, 'boo', 1); boo.show(t)
    goomba.at(t, 236, G, 'goomba', 1); goomba.show(t)
    luigi.at(t, 330, G, 'Idle', -1); luigi.show(t)
    ep.allow(t, t + 40, 'floating', 'overlap', 'too_close', 'looks_away', 'edge_lurk', 'offscreen_event', 'pose', 'rotated', 'wrong_way',
             'scenery', 'flicker', 'moonwalk')
    ep.sfx(t, 'MessageBlock', vol=0.8); banner(t + 0.1, t + 1.0, 'ROUND 1')
    t += 1.05
    ep.sfx(t, 'CheckPoint'); banner(t, t + 0.6, 'FIGHT!', 200)
    t += 0.65
    e = ep.emote(luigi, t, t + 1.4, 'HA HA')
    t = max(e, t + 1.2)
    hpg, hpl = [(ring0, 1.0)], [(ring0, 1.0)]
    # Luigi, showing off
    w = luigi.walk(t, 262, speed=260, end_anim=None)
    luigi.set_anim(w, 'Kick')
    ep.sfx(w, 'Kicked'); ep.effect(w, 'star_hit', 248, G - 10, dur=0.2); ep.shake(w, 0.3, 5)
    ep.voice(goomba, w + 0.03, 'ouch')
    hpg.append((w, 0.5))
    h1 = goomba.move(w, 0.3, x=136 + 20, y=G - 76, kind='out', face=1); goomba.spin(w, 0.9, 2)
    ep.sfx(h1, 'HitGround'); ep.shake(h1, 0.3, 5); hpg.append((h1, 0.02))
    h2 = goomba.move(h1, 0.45, x=226, y=G, kind='in', face=1)
    ep.sfx(h2, 'HitGround'); goomba.at(h2, face=1)
    luigi.set_anim(w + 0.3, 'Idle'); lw = luigi.walk(h2 - 0.1, 318, speed=90, face=1); luigi.face(lw + 0.05, -1)
    mario.hop(w + 0.05, 10, 0.3); mario.set_anim(h2 + 0.1, 'Crouch')
    boo.set_anim(h2 + 0.1, 'boo_shy')
    t = max(lw, h2) + 0.2
    ep.music_stop(t)
    e = ep.emote(luigi, t, t + 1.0, 'EZ')
    luigi.face(t, 1); luigi.set_anim(t, 'LookUp')
    # one hit point. Something in him snaps.
    t = e + 0.1
    ep.cam_move(t, 0.5, cx=221, z=2.2)
    goomba.shiver(t + 0.4, 1.1, 0.8, 14)
    for k in range(6):
        ep.sfx(t + 0.4 + k * 0.17, f'Combo{k + 1}', vol=0.55)
    e = ep.emote(goomba, t + 0.45, t + 1.4, 'GRRR', voice=NOVOICE)
    M['snap'] = t + 1.0
    t = max(e, t + 1.6)
    ep.cam_move(t, 0.25, cx=274, z=1.15)
    mario.set_anim(t, 'Idle'); boo.set_anim(t, 'boo')
    luigi.set_anim(t, 'Idle'); luigi.face(t + 0.05, -1)
    rage = t
    ep.music(t, 'FinalBoss', theme='SMW', vol=0.6)
    t = goomba.move(t + 0.1, 0.18, x=304, kind='in', face=1)
    hits = []
    # up he goes: slow hits first, then a blur
    gaps = [0.42, 0.36, 0.3, 0.26, 0.22, 0.19, 0.16] + [0.13] * 6 + [0.1] * 24
    shown = [1, 2, 3, 4, 5, 6, 7, 9, 12, 16, 21, 28, 37] + [int(37 * 1.147 ** k) for k in range(1, 25)]
    shown[-1] = 999
    side = -1
    lx, ly = 322, G
    luigi.set_anim(t, 'AirSpin')
    ep.voice(luigi, t + 0.02, 'ouch')
    for k, gp in enumerate(gaps):
        hits.append((t, shown[k]))
        ep.sfx(t, 'Kicked' if k % 2 == 0 else 'HitGround', vol=0.7 if k < 13 else 0.45)
        ep.sfx(t, f'Combo{min(7, 1 + k // 2)}', vol=0.4)
        ep.shake(t, 0.1, 3 if k < 13 else 5)
        ny = G - min(74, 26 + k * 7) + (6 if k % 2 else -6)
        nx = lx - side * (10 if k < 13 else 6)
        ep.effect(t, 'star_hit', lx + side * 10, luigi.xy(t)[1] - 14, dur=min(gp, 0.12), log=False)
        luigi.move(t, gp, x=nx, y=ny, kind='out', face=side)
        side = -side
        goomba.move(t + 0.02, gp - 0.02, x=nx + side * 17, y=ny - 6, kind='inout', face=-side)
        lx, ly = nx, ny
        hpl.append((t, max(0.03, 1 - (k + 1) / len(gaps))))
        t += gp
    luigi.spin(hits[7][0], t - hits[7][0], 9)
    M['combo'] = hits[20][0]
    ep.allow(rage, t + 4, 'stomp_contact')
    # the pause, then the last one
    ep.music_stop(t)
    luigi.move(t, 0.7, y=ly - 4); goomba.move(t, 0.35, x=lx - 6, y=G, kind='in', face=1)
    ep.cam_move(t, 0.5, cx=270, z=1.3)
    t += 0.8
    last_hit = t
    goomba.move(t - 0.12, 0.12, x=lx, y=ly + 14, kind='out', face=1)
    ep.flash(t, 0.35, strength=0.9); ep.sfx(t, 'BobombExplode', vol=0.9); ep.sfx(t + 0.02, 'Cannon'); ep.shake(t, 0.8, 9)
    hpl.append((t, 0.0))
    ep.voice(luigi, t + 0.05, 'scream')
    luigi.spin(t, 1.0, 5); luigi.move(t, 0.8, x=lx + 40, y=-60, kind='out'); luigi.grow(t, 0.8, 1.0, 0.3, 'linear'); luigi.hide(t + 0.82)
    g_ = goomba.move(t, 0.5, x=lx, y=G, kind='in', face=1)
    ep.sfx(g_, 'HitGround', vol=0.6)
    banner(t + 0.6, t + 2.1, 'K.O.', 260, shake=True); ep.sfx(t + 0.6, 'ClapLong', vol=0.8)
    M['ko'] = t + 1.2
    luigi.grow(t + 0.9, 0.01, 0.3, 1.0, 'linear')
    fb0, fb1 = t + 2.2, t + 5.0                                    # Bowser never did come down again

    def flyby(img, tt, ep_):
        img.paste(space(), (0, 0))
        u = (tt - fb0) / (fb1 - fb0)
        X.paste_center(img, big(planet(), 4), 240, 900)
        b = big(A.sheet('Enemy', 'YoshiIsland').frame(104)[0], 8)
        if u < 0.62:                                               # he turns to watch him go by
            b = b.transpose(Image.FLIP_LEFT_RIGHT)
        X.paste_center(img, b.rotate(8 * math.sin(tt * 1.6), resample=Image.NEAREST, expand=True), 1200, 440 + 14 * math.sin(tt * 2))
        sh = A.sheet('LuigiBig', 'YoshiIsland')
        f = big(sh.frame(sh.anims['Jump'][0][0])[0], 7)
        X.paste_center(img, f.rotate(-900 * u, resample=Image.NEAREST, expand=True), 240 + 1900 * u, 900 - 20 * u)
        if tt > fb0 + 1.1:
            X.paste_center(img, big(X.pixel_bubble('HI, GREEN MARIO.'), 6), 1200, 150)
    ep.overlay(fb0, fb1, flyby, z=50)
    ep.sfx(fb0, 'Wind', vol=0.6); ep.voice(luigi, fb0 + 0.15, 'mamamia')
    M['flyby'] = fb0 + 1.7
    ep.flash(fb1, 0.2, strength=0.3)
    t = ep.emote(goomba, fb1 + 0.2, fb1 + 1.0, 'HI :)')

    def fight_ui(img, tt, ep_):
        d = ImageDraw.Draw(img)
        for x0_, keys, name, right in ((90, hpg, 'GOOMBA', False), (1090, hpl, 'LUIGI', True)):
            v = core._step(keys, tt)
            d.rectangle((x0_ - 8, 62, x0_ + 748, 122), fill=(250, 250, 255), outline=(20, 16, 40), width=5)
            d.rectangle((x0_, 70, x0_ + 740, 114), fill=(110, 20, 40))
            if v > 0:
                a_, b_ = (x0_, x0_ + 740 * v) if right else (x0_ + 740 * (1 - v), x0_ + 740)
                d.rectangle((a_, 70, b_, 114), fill=(255, 214, 60) if v > 0.3 else (255, 90, 60))
            n = X.label(name, 40)
            img.alpha_composite(n, (x0_ if right else x0_ + 740 - n.width, 124))
        if hits[0][0] <= tt < last_hit + 0.5:
            n = core._step(hits, tt); t0 = max(k for k, v in hits if k <= tt)
            sz = 90 + min(50, n // 10)
            X.paste_center(img, X.scaled(X.title(str(n), int(sz * 1.5)), pop(tt, t0, 0.3, 0.08)), 400, 380)
            X.paste_center(img, X.label('HITS' if n > 1 else 'HIT', 70), 400, 390 + sz)
    ep.overlay(ring0, t, fight_ui, z=46)
    ep.cam_move(t, 0.9, cx=372)
    d2 = float_in(t, pb, 0.9)
    goomba.walk(t, pb.x - 34, speed=150)
    w = mario.walk(t, pb.x - 60, speed=210, end_anim=None)
    g1 = dive(t + (pb.x - 34 - lx) / 150 + 0.05 if d2 < t + (pb.x - 34 - lx) / 150 else d2, goomba, pb, h=30, sfx=False)
    w = mario.walk(max(w, g1 - 0.6), pb.x - 32, speed=170, end_anim=None)
    t = dive(max(w, g1 - 0.2), mario, pb); ep.count(t - 0.3)
    t = cut(t + 0.18)

    # ================= 8 UNTITLED GAME =================
    M['proto'] = t
    lvU = world.Level(60).ground(0, 59)
    pa = Pipe(lvU, 6)
    scene(t, PROTO, lvU, 226, 1.5, music=None)
    ep.hud(t, True)
    front = pa.front(ep, PROTO, t)
    miss = Image.new('RGBA', (34, 58), (0, 0, 0, 0)); d = ImageDraw.Draw(miss)      # the classic "missing texture"
    d.rectangle((13, 30, 20, 57), fill=(150, 150, 160), outline=(90, 90, 100)); d.rectangle((0, 0, 33, 33), fill=(255, 0, 220))
    d.rectangle((17, 0, 33, 16), fill=(20, 20, 24)); d.rectangle((0, 17, 16, 33), fill=(20, 20, 24))
    prop('tree', miss, 214, G, t, z=2); prop('tree_l', label('TREE TODO'), 214, G - 62, t, z=2)
    fx = 322                                                       # a pipe nobody gave a collision box
    pipe2 = world.render(world.Level(4).ground(0, 3).pipe(1, 9), PROTO).crop((16, 144, 48, 192))
    fake = prop('fake', pipe2, fx, G, t, z=2); fake_l = prop('fake_l', label('PIPE FINAL V3'), fx, G - 54, t, z=2)
    crew = [(mario, 268, G), (goomba, 232, G), (boo, 200, HOVER)]
    s = t + 0.1
    for i, (a, x, y) in enumerate(crew):
        s0 = s + i * 0.4
        a.at(s0, pa.x, pa.y + DEEP, None, 1); a.show(s0)
        a.set_anim(s0, 'Idle' if a is mario else ([core.ENEMY[a.species][0][0]], 99))      # one frame each: nothing is animated yet
        a.move(s0, 0.25, y=pa.y, kind='out')
        ep.sfx(s0, 'PipeEnter', vol=0.6)
        a.move(s0 + 0.28, 0.2, x=pa.x + 28); a.move(s0 + 0.48, 0.12, y=y, kind='in')
        z_ = a.move(s0 + 0.62, (x - pa.x - 28) / 130, x=x)
    t = z_ + 0.15
    ep.allow(s - 0.1, t + 40, 'pose', 'scenery', 'floating', 'overlap', 'too_close', 'wrong_way', 'edge_lurk', 'looks_away',
             'offscreen_event', 'moonwalk', 'sliding', 'bump_contact', 'flicker', 'rotated', 'lying_turn')
    t = ep.emote(mario, t, t + 1.0, 'MY LEGS?')
    ep.cam_move(t, 1.2, cx=376)
    for a, dx in ((mario, 420), (goomba, 384), (boo, 352)):
        zz = a.move(t, 1.2, x=dx)                                 # gliding straight through the pipe
    ep.sfx(t + 0.3, 'NotCorrect', vol=0.7)
    M['through'] = t + 0.6
    t = ep.emote(mario, zz + 0.1, zz + 0.9, 'HUH?')
    # the block with the label
    btn = ep.block('gblock', 28, 7); btn.vis = [(-1e9, False)]; btn.show(M['proto']); ep.stage.append(btn)
    bl = prop('gblock_l', label('GRAVITY = 1'), 456, 108, M['proto'], z=6)
    w = mario.move(t, 0.35, x=456)
    hit, _ = bonk(w + 0.1, mario, btn, 0.5, to=None)
    bl.set_anim(hit, label('GRAVITY = -1'))
    ep.sfx(hit + 0.1, 'PowerUpWeird')
    roof = 70                                                      # where the sky picture's top edge would be
    up_ = w + 0.75
    e = ep.emote(goomba, up_ - 0.1, up_ + 0.5, '?')
    up_ = max(up_, e - 0.3)
    ep.cam_move(up_ + 0.3, 0.7, cx=390, z=1.2)
    for i, (a, x_) in enumerate(((mario, 456), (goomba, 384), (boo, 352))):   # everybody falls up
        s0 = up_ + 0.4 + i * 0.08
        a.flip_upside(s0 + 0.2, 'stand')
        f_ = a.move(s0, 0.6, x=x_ - (78 if a is mario else 46), y=roof + (a.bounds(s0, tight=True)[3] - a.bounds(s0, tight=True)[1]) + (6 if a is boo else 0), kind='in', face=1)
        if a is not boo:
            ep.sfx(f_, 'HitGround', vol=0.7); ep.shake(f_, 0.2, 3)
    ep.voice(mario, up_ + 0.5, 'waaa')
    M['gravity'] = f_ + 0.5
    t = f_ + 0.15
    ask_ = X.pixel_bubble('WHO MADE\nTHIS?').transpose(Image.ROTATE_180)         # upside down, so his bubble is too
    b_ = prop('updown', ask_, 378, mario.bounds(t, tight=True)[3] + 3 + ask_.height, t + 0.2, t + 1.9, z=40)
    ep.voice(mario, t + 0.25, 'hmm')
    t += 2.0
    ep.cam_move(t, 0.7, cx=376, z=1.5)
    bl.set_anim(t, label('GRAVITY = 1')); ep.sfx(t, 'OnOffSwitch')
    for i, (a, y) in enumerate(((mario, G), (goomba, G), (boo, HOVER))):
        s0 = t + 0.15 + i * 0.05
        a.flip_upside(s0 + 0.2, False)
        f_ = a.move(s0, 0.5, y=y, kind='in')
    ep.sfx(f_, 'HitGround', vol=0.8); ep.shake(f_, 0.3, 4)
    t = f_ + 0.5
    ep.set_level(t, world.Level(60))                              # the floor was never finished
    front.hide(t); fake.hide(t); fake_l.hide(t); btn.hide(t); bl.hide(t)
    ep.sfx(t, 'NotCorrect', vol=0.9)
    fl_ = prop('floor_l', label('FLOOR TODO'), 392, 214, t, z=30)
    M['floor'] = t + 0.5
    t += 0.9                                                       # the cartoon pause before gravity notices
    fl_.hide(t + 0.2)
    ep.sfx(t, 'BowserFall', vol=0.6)
    for a, y in ((mario, G), (goomba, G), (boo, HOVER)):
        a.move(t, 0.34, y=y + 40, kind='in')
    # caught by the error message
    top_ = G - 40
    win_ = prop('error', error_window(), 404, top_ + 58 + 110, t + 0.2, z=8)
    ep.sfx(t + 0.34, 'MessageBlock')
    l_ = win_.move(t + 0.3, 0.3, y=top_ + 58, kind='out')
    for a, y in ((mario, top_), (goomba, top_), (boo, top_ - 10)):
        a.move(t + 0.36, 0.24, y=y, kind='out')
    ep.shake(l_, 0.2, 3)
    M['error'] = l_ + 0.8
    t = ep.emote(mario, l_ + 0.5, l_ + 1.5, 'PHEW')
    # and here comes Luigi
    ep.sfx(t, 'BowserFall', vol=0.7)
    ep.voice(luigi, t + 0.05, 'scream2')
    mario.set_anim(t + 0.3, 'LookUp')
    luigi.at(t + 0.55, 487, -40, 'AirSpin', -1); luigi.show(t + 0.55); luigi.spin(t + 0.55, 0.5, 2)
    lh = luigi.move(t + 0.55, 0.5, y=top_, kind='in')              # right on the X
    ep.cam_move(t, 0.45, cx=398)
    luigi.set_anim(lh, 'Crouch'); luigi.set_anim(lh + 0.4, 'Idle')
    ep.sfx(lh, 'HitGround'); ep.sfx(lh + 0.05, 'MenuTok'); ep.shake(lh, 0.4, 6)
    M['luigi'] = lh + 0.5
    mario.set_anim(lh + 0.3, 'Idle'); mario.face(lh + 0.1, 1)
    e = ep.emote(luigi, lh + 0.4, lh + 1.2, 'BINGO!', voice=('Luigi', 'bingo'))
    t = max(e, lh + 1.2)
    ep.sfx(t, 'DoorClose'); win_.hide(t)                           # window closed
    t += 0.55
    e = ep.emote(mario, t - 0.45, t + 0.15, '...')
    t = max(t, e)
    ep.voice(goomba, t, 'scream')
    ep.sfx(t, 'BowserFall', vol=0.8)
    for i, a in enumerate((luigi, mario, goomba, boo)):
        a.move(t + i * 0.09, 0.75, y=G + 230, kind='in')
    t = cut(t + 1.1)

    # ================= 9 PAYOFF =================
    M['payoff'] = t
    hx = 412
    scene(t, 'SMB3', lvH, 362, 1.75, music=None)
    pH.front(ep, 'SMB3', t)
    prop('sign2', map_object(64), 184, G, t)
    prop('castle', map_object(81), hx, G, t, z=2)
    star = ep.item('star', 'star', 352, G - 4, visible=False, z=12); star.show(t)
    toad.at(t, hx, G, 'Idle', -1); toad.show(t)
    for a, k in ((goomba, 'goomba'), (boo, 'boo')):
        a.set_anim(t, k)
    ep.allow(t, t + 2.4, 'floating', 'pose', 'offscreen_event')
    for i, (a, x, y) in enumerate(((boo, 268, HOVER), (goomba, 294, G), (mario, 324, G))):
        s0 = t + 0.25 + i * 0.3
        a.at(s0 - 0.01, x, 30, None, 1); pose(a, s0 - 0.01, 'JumpDown'); a.show(s0 - 0.01)
        l_ = a.move(s0, 0.42, y=y, kind='in')
        pose(a, l_, 'Crouch'); pose(a, l_ + 0.22, 'Idle')
        if a is not boo:
            ep.sfx(l_, 'HitGround', vol=0.7); ep.shake(l_, 0.2, 3); ep.effect(l_, 'puff', x, G - 3, dur=0.25, log=False)
    t = l_ + 0.5
    ep.music(t, 'Overworld', theme='SMB3', vol=0.4)
    ep.allow(t, t + 40, 'too_close', 'floating')
    t = ep.emote(mario, t, t + 1.0, 'THE STAR!')
    mario.hop(t - 0.9, 10); M['star'] = t - 0.5
    t = ep.emote(toad, t + 0.1, t + 1.1, 'HI, MARIO!')
    t = ep.emote(mario, t + 0.05, t + 1.2, 'SIX GAMES!!', voice=NOVOICE)
    ep.cam_move(t + 0.05, 1.5, cx=304, z=1.3)                     # the reveal: the first pipe, right there
    t += 1.8
    ep.music_stop(t)                                              # the music dies as Toad says it
    M['reveal'] = t + 0.4
    t = ep.emote(toad, t, t + 1.9, 'WHY NOT\nWALK AROUND?')
    mario.face(t, -1); goomba.face(t, -1); boo.face(t, -1)
    t = max(ep.emote(mario, t + 0.6, t + 1.3, '...'), t + 1.4)
    ep.allow(t - 2, t + 6, 'looks_away', 'overlap', 'rotated', 'pose', 'scenery')
    mario.spin(t, 0.3, turns=0.25); mario.move(t, 0.3, y=G + 7, kind='in'); mario.set_anim(t, 'Idle')       # falls over like a plank
    ep.sfx(t + 0.28, 'HitGround'); ep.shake(t + 0.28, 0.2, 3)
    M['faint'] = t + 0.7
    t += 1.0
    goomba.face(t, 1)
    # over Mario to the Star, back with it, into the pipe
    j = goomba.jump(t, x=350, y=G, h=34, dur=0.55, sfx=None)
    # the Star floats up in a small arc and settles on the Goomba's head, so it goes down the pipe with it (never at the side)
    ep.sfx(j, 'PowerUp')
    up = star.move(j + 0.05, 0.5, x=350, y=G - 15, kind='inout', arc=9)
    star.ride(up, up + 30, goomba, 0, -15)
    ep.music(j, 'Starman', theme='SMB3', vol=0.5)
    ep.sparkles(j, goomba)
    e = ep.emote(goomba, up + 0.05, up + 0.85, 'AGAIN!')
    next(b for b in reversed(ep.actors) if b.name == 'bubble:AGAIN!').above = star       # above the Star, not over it
    j = goomba.jump(e, x=292, y=G, h=36, dur=0.6, sfx=None)
    g1 = dive(j + 0.02, goomba, pH, h=26); ep.count(g1 - 0.3); star.hide(g1)
    b1 = boo.move(boo.move(e + 0.1, 0.35, y=pH.y - 14, kind='out'), 0.35, x=pH.x); boo.move(b1, 0.35, y=pH.y + DEEP, kind='in'); boo.hide(b1 + 0.36); travel_ok(e, b1 + 0.4)
    up = g1 - 0.3
    mario.rots.append((up, up + 0.12, 0.25 * 360 if mario.rot(up) > 1 else mario.rot(up), 0))
    mario.at(up, y=G); mario.hop(up + 0.05, 12, 0.3); mario.face(up + 0.02, -1)
    e = ep.emote(mario, up + 0.3, up + 1.2, 'NO NO NO!', voice=('Mario', 'nooo'))
    t = mario.walk(up + 1.0, 286, speed=170, end_anim=None)        # still shouting on the way down the pipe
    t = dive(t, mario, pH); ep.count(t - 0.3)
    next(b for b in reversed(ep.actors) if b.name == 'bubble:NO NO NO!').hide(t - 0.3)
    toad.face(t - 0.6, -1)
    ep.music_stop(t + 0.1)
    # Luigi, last one down, reads the same sign
    s0 = t + 0.5
    ep.allow(s0 - 0.1, s0 + 9, 'pose', 'offscreen_event', 'looks_away')
    luigi.at(s0, 346, 20, 'JumpDown', -1); luigi.show(s0)
    l_ = luigi.move(s0, 0.42, y=G, kind='in'); luigi.set_anim(l_, 'Crouch'); luigi.set_anim(l_ + 0.5, 'Idle')
    ep.sfx(l_, 'HitGround'); ep.shake(l_, 0.3, 4); ep.effect(l_, 'puff', 346, G - 3, dur=0.25, log=False)
    e = ep.emote(luigi, l_ + 0.8, l_ + 1.8, 'SHORTCUT!', voice=('Luigi', 'ohyeah'))
    M['shortcut'] = l_ + 1.3
    w = luigi.walk(e, 288, speed=150, end_anim=None)
    t = dive(w, luigi, pH); ep.count(t - 0.3)
    e = ep.emote(toad, t + 0.2, t + 1.2, '...')
    t = cut(max(t + 1.3, e + 0.1))
    star.hide(t)

    # ================= 10 GROUP SHOT, SUBSCRIBE, END SCREEN =================
    M['group'] = t
    lvZ = world.Level(40).ground(0, 39)
    scene(t, 'SMB3', lvZ, 200, 1.6, vol=0.4)
    ep.hud(t, False)
    for a, x, f in ((bowser, 112, 1), (goomba, 154, 1), (mario, 182, 1), (luigi, 212, -1), (toad, 240, -1), (boo, 268, -1)):
        a.at(t, x, G - (8 if a is boo else 0), None, f); a.set_anim(t, 'Idle' if a.kind == 'char' else a.species); a.show(t)
    bowser.grow(t - 0.02, 0.01, 1.0, 1.0, 'linear')
    ep.allow(t, t + 12, 'floating')
    t = cards.subscribe_bonk(ep, t + 0.5, [bowser, goomba, mario, luigi, toad, boo])
    cards.end_card(ep, t, 8.0)
    M['end_card'] = t
    ep.length = t + 8.0
    return ep, M


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'check'
    ep, M = build()
    if mode == 'check':
        print(f'length {ep.length:.1f} s'); print({k: round(v, 1) for k, v in M.items()})
        check.report(ep)
    elif mode == 'contact':
        a, b = (float(argv[2]), float(argv[3])) if len(argv) > 3 else (0, ep.length)
        n = int(argv[4]) if len(argv) > 4 else 24
        name = argv[5] if len(argv) > 5 else 'ep06big_contact.png'
        render.contact(ep, [a + (b - a) * (i + 0.5) / n for i in range(n)], os.path.join(OUT, name), cols=4, w=480)
    elif mode == 'main':
        render.render(ep, os.path.join(OUT, 'ep06big_main.mp4'), fps=30)


if __name__ == '__main__':
    main(sys.argv)
