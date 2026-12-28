"""Multiverse Mayhem, episode 6: "Every Pipe Is a DIFFERENT GAME!" (the Mario version)

One rule: every pipe drops Mario into another KIND of game. One goal: the Star the sign points at.
Everyone he meets tags along, so the party grows from game to game. Same cast, art, sound and music as every other
episode (the game's own); only the menus, health bars and the unfinished game's placeholders are drawn here.

  1 HOOK          Mario pops out of the same pipe five times: SMB3, Game Boy, Kirby, Wario Land... and a ghost house, with
                  a Boo right behind him.
  2 THE SIGN      SMB3. An arrow and a Star. "SHORTCUT!" (The camera never shows what is behind the pipe.)
  3 GAME BOY      The battery is dying. Darker with every beep, until only his eyes run for the pipe.
  4 RPG           A wild Goomba. JUMP is DLC, RUN fails, SNACK works. The Goomba joins the party.
  5 KART RACE     3, 2, 1, GO: everyone roars off... and the finish line is right behind the start. First place, two steps.
  6 GHOST HOUSE   Two eyes in the dark come closer, and closer... "CAN I COME?" The Boo joins.
  7 FIGHTING      Bowser laughs at tiny Mario. Behind Mario's back the little Boo grows ENORMOUS. Bowser quits. Mario thinks
                  it was him.
  8 UNTITLED      An unfinished game: no colours, no walk animation, a pipe without collision, no floor.
  9 PAYOFF        They land at the castle with the Star... right behind the first pipe. "WHY NOT WALK AROUND?" Mario faints.
                  The Goomba grabs the Star, "AGAIN!", and the chase starts over.
 10 Subscribe bonk, end screen.

Run from tools/animation:
    python -I episodes/ep06_mario_pipes.py check | contact [t0 t1 n file] | main | thumb
"""
import math, os, sys
from functools import lru_cache
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [HERE, os.path.join(HERE, '..')]
from PIL import Image, ImageDraw, ImageOps
from mvanim import assets as A, core, world, render, cards, check, text as X

OUT = os.path.join(HERE, '..', 'out')
TITLE = 'Every Pipe Is a DIFFERENT GAME!'
G = 192
DEEP = 44                                  # how far below the rim a traveller sinks
GHOST, CASTLE, PROTO = 'SMW:GhostHouse', 'YoshiIsland:Castle', 'Proto'
KINDS = {'SMB3': 'PLATFORMER', 'SML2': 'GAME BOY', 'YoshiIsland': 'RPG', 'NSMBU': 'KART RACE', GHOST: 'HORROR GAME',
         CASTLE: 'FIGHTING GAME', PROTO: 'untitled_game_v0.2'}


# ---- areas of a style ("SMW:GhostHouse") and the unfinished game -----------------------------------------------------------
_find0, _sheet0, _tile0, _sky0, _settings0, _sound0, _bgm0, _hd0 = (A._find, A.sheet, A.tile, A.sky, A.settings, A.sound, A.bgm, A.hd_sheet)


def _base(theme):
    return 'SMB3' if theme == PROTO else theme.split(':')[0] if theme else theme


def _grey(img):
    """The unfinished game's look: the real sprite without its colours."""
    a = img.getchannel('A')
    g = ImageOps.grayscale(img.convert('RGB')).point(lambda v: 90 + int(v * 0.62) if v > 40 else 60)
    return Image.merge('RGBA', (g, g, g, a))


@lru_cache(maxsize=None)
def _sheet(name, theme=None):
    if theme == PROTO:
        s = _sheet0(name, 'SMB3')
        return A.Sheet(proto_far() if name == 'Far' else _grey(s.image), [(_grey(i), x, y) for i, x, y in s.frames], s.anims)
    if theme and ':' in theme:
        base, area = theme.split(':')
        if name in ('Tile', 'Far'):
            f = {'Tile': 'Tile', 'Far': 'FarBackground'}[name] + area + '.png'
            return A.Sheet(Image.open(os.path.join(A.THEMES, base, 'Sprite', f)).convert('RGBA'), [], {})
        return _sheet0(name, base)
    return _sheet0(name, theme)


@lru_cache(maxsize=None)
def _tile(theme, tid):
    img = _sheet('Tile', theme).image
    c = img.size[0] // 16
    x, y = (tid % c) * 16, (tid // c) * 16
    return img.crop((x, y, x + 16, y + 16))


@lru_cache(maxsize=1)
def proto_far():
    img = Image.new('RGBA', (480, 240), (226, 226, 234, 255))
    d = ImageDraw.Draw(img)
    for x in range(0, 480, 32):
        d.line([(x, 0), (x, 240)], fill=(204, 204, 216))
    for y in range(0, 240, 32):
        d.line([(0, y), (480, y)], fill=(204, 204, 216))
    for x in (60, 300):
        t = X.pixel_text('SKY GOES HERE', (150, 150, 170, 255))
        img.alpha_composite(t.resize((t.width * 2, t.height * 2), Image.NEAREST), (x, 116))
    return img


def install():
    A.sheet, A.tile = _sheet, _tile
    A._find = lambda theme, f: _find0(_base(theme), f)
    A.settings = lambda theme: _settings0(_base(theme))
    A.sky = lambda theme: (226, 226, 234) if theme == PROTO else (0, 0, 0) if theme and ':' in theme else _sky0(theme)
    A.sound = lambda n, theme=None: _sound0(n, _base(theme))
    A.bgm = lambda n, theme=None: _bgm0(n, _base(theme))
    A.hd_sheet = lambda n, theme: None if theme and (theme == PROTO or ':' in theme) else _hd0(n, theme)
    core.STYLE_NAMES.update(KINDS)
    m0 = check._missing_style_sprite

    def missing(a, t):
        th = a.theme(t)
        if th == PROTO or (th and ':' in th):
            return None if A._find(th, f'{a.who}{core._step(a.forms, t)}.png') else f'{a.name}: not drawn'
        return m0(a, t)
    check._missing_style_sprite = missing


install()


def label(text):
    t = X.pixel_text(text, (40, 40, 60, 255))
    img = Image.new('RGBA', (t.width + 6, t.height + 4), (255, 255, 255, 235))
    ImageDraw.Draw(img).rectangle((0, 0, img.width - 1, img.height - 1), outline=(90, 90, 120, 255))
    img.alpha_composite(t, (3, 2))
    return img


def gantry():
    """Two poles and a FINISH banner in the game's font."""
    img = Image.new('RGBA', (112, 104), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    for x in (4, 104):
        d.rectangle((x, 8, x + 3, 103), fill=(232, 236, 244), outline=(60, 66, 90))
    for x in range(0, 112, 6):
        for y in range(0, 24, 6):
            d.rectangle((x, y, x + 5, y + 5), fill=(250, 250, 250) if (x + y) // 6 % 2 else (24, 26, 36))
    d.rectangle((14, 0, 97, 23), fill=(222, 40, 44), outline=(90, 10, 20))
    t = X.pixel_text('FINISH', (255, 255, 255, 255))
    img.alpha_composite(t, (56 - t.width // 2, 12 - t.height // 2))
    return img


def map_object(i, theme='SMB3'):
    return A.sheet('MapObject', theme).frame(i)[0]


class Pipe:
    """A pipe in a level. Its front is also an actor above the cast, so travellers sink INTO it."""
    def __init__(self, lv, tx, top=9):
        lv.pipe(tx, top)
        self.lv, self.tx, self.top, self.x, self.y = lv, tx, top, tx * 16 + 16, top * 16

    def front(self, ep, theme, t0, t1=1e6):
        hd = world.render_hd(self.lv, theme) if theme in core.HD_STYLES else None
        k = 2 if hd else 1
        src = (hd or world.render(self.lv, theme)).crop((self.tx * 16 * k, self.top * 16 * k, (self.tx * 16 + 32) * k, G * k))
        a = core.Actor(ep, f'pipe{self.tx}', 'image', x=self.x, y=G, image=src, z=20, visible=False)
        if hd:
            a.scales.append((-1e9, -1e9, 0.5, 0.5))
        a.show(t0); a.hide(t1)
        ep.stage.append(a)
        return a


def build(portrait=False):
    ep = core.Episode(TITLE, view=(384, 216), out=(1920, 1080), fps=30)
    ep.hud_label = 'PIPES'
    ep.stage = []                                   # pipes and props: gone when the next scene starts
    M = {}
    far = dict(visible=False)
    mario = ep.char('mario', 'Mario', -200, **far)
    toad = ep.char('toad', 'Toad', -200, **far)
    goomba = ep.enemy('goomba', 'goomba', -200, **far)
    boo = ep.enemy('boo', 'boo', -200, **far)
    bowser = ep.enemy('bowser', 'bowser', -200, **far)
    cast = [mario, toad, goomba, boo, bowser]
    for a in cast:
        a.solid_jumps = False                       # pipe hops start beside a wall on purpose; the checker still looks

    def pose(a, t, name):
        if a.kind == 'char':
            a.set_anim(t, name)

    def prop(name, img, x, y, t0, t1=1e6, z=3):
        a = core.Actor(ep, name, 'image', x=x, y=y, image=img, z=z, visible=False)
        a.show(t0); a.hide(t1); ep.stage.append(a)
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
    e = ep.emote(mario, t + 1.2, t + 1.8, '!!!')
    t = t + 1.9
    M['hook_end'] = t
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
    lvP = world.Level(56).ground(0, 55)
    lvP.put(22, 11, 'hard').put(33, 11, 'hard').put(34, 11, 'hard')
    pa, pb = Pipe(lvP, 6), Pipe(lvP, 42)
    scene(t, 'SML2', lvP, 186, 1.6)
    pa.front(ep, 'SML2', t); pb.front(ep, 'SML2', t)
    t = rise(t + 0.1, mario, pa, to=178)
    low = t + 0.25
    ep.sfx(low, 'MenuTak'); ep.sfx(low + 0.14, 'MenuTak')
    e = ep.emote(mario, low + 0.25, low + 1.35, 'LOW BATTERY?!')
    run = e + 0.05
    ep.follow(run, run + 5, mario, dx=30)
    t = mario.walk(run, 324, speed=150, end_anim=None)
    t = mario.jump(t, x=394, h=36, dur=0.5, y=G, land='Run')
    t = mario.walk(t, 496, speed=150, end_anim=None)
    t = mario.jump(t, x=590, h=42, dur=0.58, y=G, land='Run')
    t = mario.walk(t, 644, speed=150, end_anim=None)
    t = dive(t, mario, pb); ep.count(t - 0.3)
    end_gb = t + 0.45
    ep.cam_follow[-1] = (run, end_gb, mario, 30)
    span = t - run
    steps = [run + span * k for k in (0.12, 0.32, 0.5, 0.66, 0.78)]
    for s_ in steps:
        ep.sfx(s_, 'MenuTak', vol=0.8)
    ep.music_stop(steps[-1])
    ep.sfx(t + 0.02, 'PowerDown', vol=0.8)

    def battery(img, tt, ep_, on=low, steps=tuple(steps), t_end=t):
        lvl = sum(1 for s_ in steps if tt >= s_)
        dark = (0, 0.3, 0.52, 0.7, 0.86, 1.0)[lvl] if tt < t_end else 1.0
        if dark:
            img.alpha_composite(Image.new('RGBA', img.size, (6, 6, 8, int(255 * dark))))
        d = ImageDraw.Draw(img)
        if lvl == 5 and tt < t_end and mario.visible(tt):        # only the eyes are left
            x0, y0, x1, _ = mario.bounds(tt, tight=True)
            for ex in ((x0 + x1) / 2 + 1, (x0 + x1) / 2 + 6):
                a0 = ep_.to_screen(tt, ex - 1.5, y0 + 6); a1 = ep_.to_screen(tt, ex + 1.5, y0 + 12)
                d.rectangle(a0 + a1, fill=(236, 236, 236, 255))
        if tt < t_end and int((tt - on) * 5) % 2 == 0:           # blinking battery icon
            x, y = 900, 50
            d.rectangle((x, y, x + 110, y + 56), fill=(24, 24, 28), outline=(236, 236, 236), width=7)
            d.rectangle((x + 111, y + 16, x + 122, y + 40), fill=(236, 236, 236))
            d.rectangle((x + 12, y + 12, x + 14 + int(88 * (5 - lvl) / 6), y + 44), fill=(255, 70, 60))
    ep.overlay(low, end_gb, battery, z=45)
    t = cut(end_gb)

    # ================= 4 RPG =================
    M['rpg'] = t
    lvQ = world.Level(40).ground(0, 39)
    pa, pb = Pipe(lvQ, 6), Pipe(lvQ, 20)
    scene(t, 'YoshiIsland', lvQ, 234, 1.5)
    pa.front(ep, 'YoshiIsland', t); pb.front(ep, 'YoshiIsland', t)
    goomba.at(t, 288, G, None, -1); goomba.show(t)
    t = rise(t + 0.1, mario, pa, to=160)
    t = mario.walk(t + 0.05, 216, speed=110)
    ep.sfx(t, 'CircleOut', vol=0.8)
    ep.flash(t, 0.15, strength=0.3); ep.flash(t + 0.22, 0.15, strength=0.3)
    ep.music(t, 'Boss', theme='YoshiIsland', vol=0.45)
    ep.emote(goomba, t + 0.1, t + 0.8, '!')
    t += 0.9
    menu_t0 = t
    log, sel = [(t, 'A WILD GOOMBA APPEARS!')], [(t, 0)]
    ep.sfx(t, 'MessageBlock')
    t += 1.6
    ep.sfx(t, 'NotCorrect'); log.append((t, 'JUMP IS SOLD SEPARATELY.'))        # Mario. Can't. Jump.
    mario.set_anim(t + 0.1, 'LookUp')
    M['jump_dlc'] = t + 0.8
    t += 1.9
    mario.set_anim(t, 'Idle')
    sel.append((t, 1)); ep.sfx(t, 'MenuTok')                    # RUN
    t += 0.4
    ep.sfx(t, 'NotCorrect'); log.append((t, "YOU CAN'T OUTRUN A GOOMBA."))
    t += 1.6
    sel.append((t, 2)); ep.sfx(t, 'MenuTok')                    # SNACK
    t += 0.4
    ep.sfx(t, 'Item'); log.append((t, 'THE GOOMBA LOVES SNACKS!'))
    snack = ep.item('snack', 'mushroom', 224, 176, visible=False, z=25)
    snack.show(t + 0.1); snack.move(t + 0.1, 0.5, x=286, y=G - 4, arc=26); snack.hide(t + 0.6)
    M['snack'] = t + 0.35
    ep.allow(t, t + 1.4, 'overlap', 'too_close')
    ep.sfx(t + 0.6, 'PowerUp'); ep.sparkles(t + 0.6, goomba)
    t += 1.5
    log.append((t, 'GOOMBA JOINED THE PARTY!')); ep.sfx(t, '1UP')
    t = goomba.hop(t + 0.05, 10, 0.3)
    t = goomba.hop(t + 0.05, 10, 0.3) + 0.6
    menu_t1 = t

    def menu(img, tt, ep_, log=tuple(log), sel=tuple(sel)):
        p = Image.new('RGBA', (280, 59), (0, 0, 0, 0))
        d = ImageDraw.Draw(p)
        d.rounded_rectangle((0, 0, 279, 58), radius=3, fill=(20, 26, 90, 245), outline=(255, 255, 255))
        line, since = core._step(log, tt), max(k for k, v in log if k <= tt)
        p.alpha_composite(X.pixel_text(line[:1 + int((tt - since) * 45)], (255, 255, 255, 255)), (10, 9))
        for i, w in enumerate(('JUMP', 'RUN', 'SNACK')):
            on = core._step(sel, tt) == i
            p.alpha_composite(X.pixel_text(w, (255, 226, 110, 255) if on else (160, 170, 220, 255)), (26 + i * 84, 38))
            if on:
                d.polygon([(16 + i * 84, 38), (21 + i * 84, 42), (16 + i * 84, 46)], fill=(255, 226, 110))
        img.alpha_composite(p.resize((1120, 236), Image.NEAREST), (400, 120))
    ep.overlay(menu_t0, menu_t1, menu, z=45)
    dive(t + 0.05, goomba, pb)                                   # the Goomba leads, Mario follows
    t = mario.walk(t + 0.1, 292, speed=130, end_anim=None)
    t = dive(max(t, menu_t1 + 0.6), mario, pb, sfx=False); ep.count(t - 0.3)
    t = cut(t + 0.18)

    # ================= 5 KART RACE =================
    M['kart'] = t
    lvT = world.Level(80).ground(0, 79)
    pb, pa = Pipe(lvT, 6), Pipe(lvT, 12)
    scene(t, 'NSMBU', lvT, 312, 1.35, music=None)
    pa.front(ep, 'NSMBU', t); pb.front(ep, 'NSMBU', t)
    prop('gantry', gantry(), pb.x, G, t, z=4)
    karts = []
    for i, (who, cup) in enumerate((('koopa', 25), ('bowserjr', 35), ('hammerbro', 26))):
        x = 306 + i * 56
        frames, _ = core.ENEMY.get(who, ([115, 116], 8))
        r = ep.enemy(f'racer{i}', 'koopa', x, y=G - 20, visible=False, z=8 + i * 2)
        r.set_anim(-1, (frames, 10))
        c = core.Actor(ep, f'kart{i}', 'image', x=x, y=G - 3, image=A.sheet('Vehicle', 'NSMBU').frame(cup)[0], z=9 + i * 2, visible=False)
        for a in (r, c):
            a.show(t); ep.stage.append(a)
        karts.append((r, c))
    kart0 = t
    lak = ep.enemy('lakitu', 'lakitu', 250, y=128, visible=False, z=12); lak.show(t); ep.stage.append(lak)
    e1 = rise(t + 0.1, mario, pa, to=256)
    e2 = rise(t + 0.5, goomba, pa, to=178, face=-1, sfx=False)
    goomba.face(e2 + 0.02, 1)
    t = max(e1, e2) + 0.15
    count = [(t, 3), (t + 0.6, 2), (t + 1.2, 1), (t + 1.8, 0)]
    for c_, n in count[:3]:
        ep.sfx(c_, 'MenuTak')
    go = t + 1.8
    for i, (r, c) in enumerate(karts):
        for a in (r, c):
            a.shiver(t + 0.1, 1.65, amp=0.8, rate=13)
            a.move(go + 0.03 * (2 - i), 1.0, x=306 + i * 56 + 600, kind='in')
        for j in range(3):
            ep.effect(go + 0.08 + j * 0.12, 'smoke', 296 + i * 56 + j * 16, G - 6, dur=0.3, log=False)
    ep.sfx(go, 'CheckPoint'); ep.sfx(go + 0.02, 'Rocket')
    ep.music(go, 'Athletic', theme='NSMBU', vol=0.5)
    ep.shake(go, 0.8, 3)
    ep.allow(kart0, go + 2, 'floating', 'overlap', 'too_close', 'edge_lurk', 'offscreen_event', 'looks_away')

    def lights(img, tt, ep_, count=tuple(count), go=go):         # hangs from Lakitu's cloud
        n = core._step(count, tt)
        x, y = ep_.to_screen(tt, 250, 131)
        d = ImageDraw.Draw(img)
        d.rounded_rectangle((x - 130, y, x + 130, y + 90), radius=20, fill=(24, 24, 34, 255), outline=(240, 240, 250, 255), width=6)
        for i in range(3):
            lit = (i < 4 - n) if n else True
            col = (80, 240, 120) if n == 0 else (255, 60, 50)
            d.ellipse((x - 114 + i * 78, y + 12, x - 48 + i * 78, y + 78), fill=col if lit else (70, 64, 80))
    ep.overlay(t, go + 1.0, lights, z=45)
    mario.set_anim(go + 0.05, 'LookUp'); mario.set_anim(go + 0.9, 'Idle')
    lak.move(go + 1.0, 0.5, y=20, kind='in')
    t = go + 1.2
    ep.music_stop(t - 0.1)
    mario.face(t, -1); goomba.face(t, -1)                        # ...they look the other way. FINISH.
    ep.cam_move(t + 0.15, 0.7, cx=192)
    t = ep.emote(mario, t + 0.9, t + 1.6, '...')
    dive(t + 0.05, goomba, pb)
    d0 = mario.jump(t + 0.1, x=172, y=G, h=64, dur=0.62)          # hops over the start pipe
    travel_ok(t + 0.08, d0 + 0.02)
    t = dive(d0 + 0.05, mario, pb); ep.count(t - 0.3)
    win = t - 0.05
    ep.sfx(win, 'ClapLong', vol=0.8); ep.sfx(win, '1UP', vol=0.7)
    M['win'] = win + 0.6

    def winner(img, tt, ep_, t0=win):
        s = 1.4 - 0.4 * core.ease(min(1, (tt - t0) / 0.2), 'out')
        X.paste_center(img, X.scaled(X.title('1ST PLACE', 130), s), 1330, 300)
        X.paste_center(img, X.pill('TIME 0:03   DISTANCE: 2 STEPS', 44, bg=(20, 16, 40, 235)), 1330, 430)
    ep.overlay(win, win + 1.9, winner, z=46)
    t = cut(win + 1.9)

    # ================= 6 GHOST HOUSE =================
    M['ghost'] = t
    lvN = world.Level(60).ground(0, 59)
    pa, pb = Pipe(lvN, 6), Pipe(lvN, 30)
    scene(t, GHOST, lvN, 170, 1.6, music='GhostHouse', vol=0.7)
    pa.front(ep, GHOST, t); pb.front(ep, GHOST, t)
    hall0 = t
    e1 = rise(t + 0.1, mario, pa, to=190)
    e2 = rise(t + 0.55, goomba, pa, to=160, sfx=False)
    t = max(e1, e2) + 0.1
    ep.cam_move(t, 1.7, cx=262)
    mario.walk(t, 256, speed=46); t2 = goomba.walk(t + 0.05, 226, speed=46)
    t = t2 + 0.2
    ep.sfx(t, 'DoorOpen', vol=0.8)
    eyes_on = t + 0.35
    gx = [372, 348, 324, 300]
    HOVER = G - 10
    boo.at(t, gx[0], HOVER, None, -1); boo.show(t)
    t += 1.25
    blinks = [(eyes_on, True)]
    for k in (1, 2, 3):                                           # gone... closer. Gone... closer.
        blinks += [(t, False), (t + 0.32, True)]
        boo.at(t + 0.15, gx[k])
        ep.sfx(t + 0.32, 'HitGround', vol=0.5 + 0.15 * k)
        ep.shake(t + 0.32, 0.3, k)
        t += 0.9
    ep.music_stop(t - 0.1)
    t += 0.5                                                      # silence
    ask, lamp = t, t + 1.5
    ep.sfx(lamp, 'OnOffSwitch')
    ep.allow(eyes_on - 0.5, lamp + 0.5, 'looks_away', 'floating', 'offscreen_event')

    def darkness(img, tt, ep_, t0=hall0, blinks=tuple(blinks)):
        k = 1 - min(1, max(0, (tt - lamp) / 0.12))
        if k <= 0:
            return
        x, y = mario.xy(tt)
        sx, sy = ep_.to_screen(tt, x - 6, y - 14)
        img.alpha_composite(dark_mask(int(sx) // 16 * 16, int(sy) // 16 * 16, k))
        d = ImageDraw.Draw(img)
        if core._step(blinks, tt, False) and boo.visible(tt):
            bx, by = boo.xy(tt)
            for ex in (-6, -1):
                a0 = ep_.to_screen(tt, bx + ex, by - 13); a1 = ep_.to_screen(tt, bx + ex + 3, by - 7)
                d.rectangle(a0 + a1, fill=(255, 255, 255, 255))
        if ask <= tt < lamp:
            b = X.pixel_bubble('...CAN I COME?')
            q = ep_.out[0] / (ep_.view[0] / ep_.camera(tt)[2])
            bx, by = ep_.to_screen(tt, boo.xy(tt)[0], boo.xy(tt)[1] - 20)
            b = b.resize((round(b.width * q), round(b.height * q)), Image.NEAREST)
            img.alpha_composite(b, (int(bx - b.width / 2), int(by - b.height)))
    ep.overlay(hall0, lamp + 0.15, darkness, z=44)
    M['boo'] = lamp + 0.5
    boo.set_anim(lamp + 0.15, 'boo_shy')                          # caught in the light: a Boo is shy
    t = lamp + 0.9
    e = ep.emote(mario, t, t + 0.8, 'SURE!')
    boo.set_anim(e, 'boo')
    ep.sfx(e, '1UP'); ep.sparkles(e, boo)
    ep.music(e, 'Overworld', theme='SMW', vol=0.35)
    boo.move(e, 0.2, y=HOVER - 10, kind='out'); boo.move(e + 0.2, 0.2, y=HOVER, kind='in')
    ep.allow(lamp, e + 6, 'floating')
    t = e + 0.5
    ep.cam_move(t, 0.8, cx=400)
    d2 = boo.move(t, 0.9, x=pb.x, y=pb.y - 14, kind='inout'); boo.move(d2, 0.35, y=pb.y + DEEP, kind='in'); boo.hide(d2 + 0.36)
    ep.sfx(d2 + 0.05, 'PipeEnter', vol=0.7)
    mario.walk(t + 0.1, 456, speed=170, end_anim=None); w = t + 0.1 + (456 - 256) / 170
    goomba.walk(t + 0.1, 418, speed=150)
    travel_ok(d2 - 0.3, w + 2)
    d1 = dive(max(w, d2 + 0.35), mario, pb); ep.count(d1 - 0.3)
    t = dive(d1 - 0.15, goomba, pb, h=30, sfx=False)
    t = cut(t + 0.18)

    # ================= 7 FIGHTING GAME =================
    M['fight'] = t
    lvR = world.Level(44).ground(0, 43)
    pa, pb = Pipe(lvR, 8), Pipe(lvR, 25)
    scene(t, CASTLE, lvR, 274, 1.12, music='Boss')
    ep.hud(t, False)
    pa.front(ep, CASTLE, t); pb.front(ep, CASTLE, t)
    ring0 = t
    bowser.at(t, 356, G, None, -1); bowser.show(t)
    e1 = rise(t + 0.1, mario, pa, to=236)
    e2 = rise(t + 0.5, goomba, pa, to=196, sfx=False)
    t = max(e1, e2) + 0.1
    ep.sfx(t, 'MessageBlock', vol=0.8)
    big = [(t, t + 0.9, 'ROUND 1')]
    t += 1.0
    e = ep.emote(bowser, t, t + 1.3, 'HA HA')
    t = max(e, t + 1.4)
    for k in range(3):                                            # stomping closer
        bowser.set_anim(t, 'bowser_fire')
        t = bowser.move(t, 0.26, x=356 - 14 * (k + 1), face=-1)
        ep.sfx(t, 'HitGround', vol=0.7); ep.shake(t, 0.22, 3)
        t += 0.14
    t += 0.1
    ep.music_stop(t)
    # behind Mario's back the little Boo comes out of the pipe... and grows
    M['grow'] = t + 2.2
    gl = t
    ep.allow(gl, gl + 8, 'floating', 'overlap', 'too_close', 'scenery', 'looks_away', 'pose')
    boo.at(t, pa.x, pa.y + DEEP, 'boo', 1); boo.show(t)
    t = boo.move(t, 0.6, y=pa.y - 10, kind='out')
    e = ep.emote(bowser, t + 0.1, t + 0.8, 'HEH')
    t = e + 0.1
    boo.grow(t, 1.2, 1.0, 5.0, 'inout'); boo.move(t, 1.2, y=pa.y + 6, kind='inout')
    for k in range(6):
        ep.sfx(t + k * 0.2, f'Combo{k + 1}', vol=0.7)
    ep.shake(t + 0.6, 0.6, 2)
    t += 1.35
    e = ep.emote(bowser, t, t + 0.9, 'UH OH')
    drain = e
    for k in range(5):
        ep.sfx(drain + k * 0.16, 'HPLose', vol=0.6)
    t = drain + 0.95
    big.append((t + 0.75, t + 2.5, 'PLAYER 2 LEFT THE GAME'))
    bowser.face(t, 1)
    r1 = bowser.jump(t + 0.05, x=pb.x, y=pb.y, h=30, dur=0.5, sfx=None)     # over his own pipe...
    ep.sfx(r1, 'HitGround'); ep.shake(r1, 0.2, 3)
    r2 = bowser.jump(r1, x=492, y=G, h=22, dur=0.42, sfx=None)
    bowser.walk(r2, 720, speed=230)                               # ...and away
    travel_ok(t, r2 + 0.1)
    ep.allow(t, r2 + 3, 'edge_lurk', 'flicker', 'offscreen_event', 'moonwalk')
    boo.grow(t + 0.6, 0.35, 5.0, 1.0, 'inout'); boo.move(t + 0.6, 0.35, y=pa.y - 10)

    def fight_ui(img, tt, ep_, big=tuple(big)):
        d = ImageDraw.Draw(img)
        hp2 = 1 - min(1, max(0, (tt - drain) / 0.8))
        for x0, hp, name, right in ((90, 1.0, 'MARIO', False), (1090, hp2, 'BOWSER', True)):
            d.rectangle((x0 - 8, 62, x0 + 748, 122), fill=(250, 250, 255), outline=(20, 16, 40), width=5)
            d.rectangle((x0, 70, x0 + 740, 114), fill=(110, 20, 40))
            if hp > 0:
                a_, b_ = (x0, x0 + 740 * hp) if right else (x0 + 740 * (1 - hp), x0 + 740)
                d.rectangle((a_, 70, b_, 114), fill=(255, 214, 60) if hp > 0.3 else (255, 90, 60))
            n = X.label(name, 40)
            img.alpha_composite(n, (x0 if right else x0 + 740 - n.width, 124))
        for a_, b_, s in big:
            if a_ <= tt < b_:
                sc = 1.5 - 0.5 * core.ease(min(1, (tt - a_) / 0.18), 'out')
                X.paste_center(img, X.scaled(X.title(s, 84 if len(s) > 10 else 170), sc), 960, 330)
    t = r2 + 1.5
    e = ep.emote(mario, t, t + 1.0, 'EZ')                         # he never saw what happened
    M['ez'] = t + 0.4
    mario.face(e + 0.1, -1); boo.set_anim(e + 0.1, 'boo_shy')      # he turns: just his shy little friend
    t = e + 0.7
    mario.face(t, 1); boo.set_anim(t, 'boo')
    ep.overlay(ring0, t, fight_ui, z=46)
    d2 = boo.move(t, 0.9, x=pb.x, y=pb.y - 14, kind='inout'); boo.move(d2, 0.35, y=pb.y + DEEP, kind='in'); boo.hide(d2 + 0.36)
    goomba.walk(t + 0.1, 330, speed=130)
    w = mario.walk(t + 0.05, 372, speed=160, end_anim=None)
    ep.allow(t, w + 2, 'floating', 'overlap', 'too_close', 'looks_away', 'scenery')
    d1 = dive(max(w, d2 + 0.35), mario, pb); ep.count(d1 - 0.3)
    t = dive(max(d1 - 0.1, t + 1.15), goomba, pb, h=30, sfx=False)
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
    prop('fake', pipe2, fx, G, t, z=2); prop('fake_l', label('PIPE FINAL V3'), fx, G - 54, t, z=2)
    party = [(mario, 268, G), (goomba, 232, G), (boo, 200, HOVER)]
    s = t + 0.1
    for i, (a, x, y) in enumerate(party):
        s0 = s + i * 0.4
        a.at(s0, pa.x, pa.y + DEEP, None, 1); a.show(s0)
        a.set_anim(s0, 'Idle' if a is mario else ([core.ENEMY[a.species][0][0]], 99))      # one frame each: nothing is animated yet
        a.move(s0, 0.25, y=pa.y, kind='out')
        ep.sfx(s0, 'PipeEnter', vol=0.6)
        a.move(s0 + 0.28, 0.2, x=pa.x + 28); a.move(s0 + 0.48, 0.12, y=y, kind='in')
        z_ = a.move(s0 + 0.62, (x - pa.x - 28) / 130, x=x)
    t = z_ + 0.15
    ep.allow(s - 0.1, t + 12, 'pose', 'scenery', 'floating', 'overlap', 'too_close', 'wrong_way', 'edge_lurk', 'looks_away',
             'offscreen_event', 'moonwalk', 'sliding')
    t = ep.emote(mario, t, t + 1.0, 'MY LEGS?')
    ep.cam_move(t, 1.2, cx=356)
    for a, dx in ((mario, 420), (goomba, 384), (boo, 352)):
        zz = a.move(t, 1.2, x=dx)                                 # gliding straight through the pipe
    ep.sfx(t + 0.3, 'NotCorrect', vol=0.7)
    M['through'] = t + 0.6
    t = ep.emote(mario, zz + 0.1, zz + 0.9, 'HUH?')
    ep.set_level(t, world.Level(60))                              # the floor was never finished
    front.hide(t)
    ep.sfx(t, 'NotCorrect', vol=0.9)
    prop('floor_l', label('FLOOR TODO'), 392, 214, t, z=30)
    M['floor'] = t + 0.5
    t += 0.9                                                       # the cartoon pause before gravity notices
    ep.sfx(t, 'BowserFall', vol=0.8)
    for i, (a, _, _) in enumerate(party):
        a.move(t + i * 0.1, 0.75, y=G + 230, kind='in')
    t = cut(t + 1.0)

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
    HB = G - 10
    for i, (a, x, y) in enumerate(((boo, 268, HB), (goomba, 294, G), (mario, 324, G))):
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
    t = ep.emote(mario, t + 0.05, t + 1.2, 'SIX GAMES!!')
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
    e = ep.emote(toad, t + 0.1, t + 1.0, '...')
    t = cut(max(t + 1.1, e + 0.1))
    star.hide(t)

    # ================= 10 GROUP SHOT, SUBSCRIBE, END SCREEN =================
    M['group'] = t
    lvZ = world.Level(40).ground(0, 39)
    scene(t, 'SMB3', lvZ, 200, 1.6, vol=0.4)
    ep.hud(t, False)
    for a, x, f in ((bowser, 118, 1), (goomba, 164, 1), (mario, 194, 1), (toad, 226, -1), (boo, 256, -1)):
        a.at(t, x, G - (8 if a is boo else 0), None, f); a.set_anim(t, 'Idle' if a.kind == 'char' else a.species); a.show(t)
    ep.allow(t, t + 12, 'floating')
    t = cards.subscribe_bonk(ep, t + 0.5, [bowser, goomba, mario, toad, boo])
    cards.end_card(ep, t, 8.0)
    M['end_card'] = t
    ep.length = t + 8.0
    return ep, M


@lru_cache(maxsize=48)
def dark_mask(sx, sy, k):
    """Everything black except a soft lamp circle around Mario (drawn small, then enlarged)."""
    import numpy as np
    yy, xx = np.mgrid[0:68, 0:120] * 16.0
    a = np.clip((np.hypot(xx - sx, yy - sy) - 190) / 170, 0, 1) * 250 * k
    small = np.zeros((68, 120, 4), np.uint8); small[..., :3] = (4, 3, 10); small[..., 3] = (a // 25 * 25).astype(np.uint8)
    return Image.fromarray(small, 'RGBA').resize((1920, 1088), Image.NEAREST).crop((0, 0, 1920, 1080))


def thumbnails():
    """Two options, one text each, built from the game's own art at 1280 x 720."""
    W_, H_ = 1280, 720

    def panel(th, w, k, x0=70, h=H_):
        """A slice of a game's world, k output pixels per game pixel, ground at the bottom."""
        vw, vh = -(-w // k), -(-h // k)
        gy = vh - 20
        s = Image.new('RGBA', (vw, vh), A.sky(th) + (255,))
        far = A.sheet('Far', th).image
        for x in range(-(x0 % far.width), vw, far.width):
            X.composite(s, far, x, gy + 32 - far.height)
        s.alpha_composite(world.render(world.Level(60).ground(0, 59), th).crop((0, 192, vw, 212)), (0, gy))
        return s.resize((vw * k, vh * k), Image.NEAREST).crop((0, 0, w, h))

    def sprite(sheet, th, fr):
        sh = A.sheet(sheet, th)
        g = sh.frame(sh.anims[fr][0][0] if isinstance(fr, str) else fr)[0]
        return g.crop(g.getbbox())

    def put(img, g, x, y, k, flip=False):
        """Bottom centre at x, y, with the white sticker outline."""
        g = g.transpose(Image.FLIP_LEFT_RIGHT) if flip else g
        s = Image.new('RGBA', (g.width + 2, g.height + 2), (0, 0, 0, 0))
        m = g.getchannel('A').point(lambda v: 255 if v > 100 else 0)
        for dx in (0, 1, 2):
            for dy in (0, 1, 2):
                s.paste((255, 255, 255, 255), (dx, dy), m)
        s.alpha_composite(g, (1, 1))
        s = s.resize((s.width * k, s.height * k), Image.NEAREST)
        img.alpha_composite(s, (max(0, int(x - s.width / 2)), max(0, int(y - s.height))))

    def pipe(th, rows=3):
        return world.render(world.Level(4).ground(0, 3).pipe(1, 12 - rows), th).crop((16, 192 - rows * 16, 48, 192))
    # A: Mario bursts out of one pipe, three games behind him
    a = Image.new('RGBA', (W_, H_))
    for i, th in enumerate((GHOST, 'SMB3', CASTLE)):
        a.paste(panel(th, 427, 6, 70 if i else 40), (i * 427, 0))
    d = ImageDraw.Draw(a)
    for x in (427, 854):
        d.rectangle((x - 5, 0, x + 4, H_), fill=(255, 255, 255))
    put(a, sprite('Enemy', 'SMW', 122), 200, 560, 15)
    put(a, sprite('Enemy', 'YoshiIsland', 104), 1070, 612, 6, flip=True)
    put(a, sprite('MarioBig', 'SMB3', 'Jump'), 640, 520, 11)
    p = pipe('SMB3')
    a.alpha_composite(p.resize((p.width * 9, p.height * 9), Image.NEAREST), (640 - 16 * 9, 440))
    X.paste_center(a, X.title('WHICH PIPE?', 130), W_ / 2, 88)
    a.convert('RGB').save(os.path.join(OUT, 'ep06m_thumb_A.png'))
    # B: four pipes, four games, four Marios
    b = Image.new('RGBA', (W_, H_))
    for i, (th, pose) in enumerate((('SMB3', 'Jump'), ('SML2', 'LookUp'), ('MarioInKA', 'Jump'), ('WarioLand', 'Idle'))):
        b.paste(panel(th, 320, 5), (i * 320, 0))
        put(b, sprite('MarioBig', th, pose), i * 320 + 160, 470, 7)
        p = pipe(th)
        b.alpha_composite(p.resize((p.width * 6, p.height * 6), Image.NEAREST).crop((0, 0, 192, 280)), (i * 320 + 64, 440))
        ImageDraw.Draw(b).rectangle((i * 320 - 4, 0, i * 320 + 3, H_), fill=(255, 255, 255))
    X.paste_center(b, X.title('WHICH PIPE?', 130), W_ / 2, 88)
    b.convert('RGB').save(os.path.join(OUT, 'ep06m_thumb_B.png'))


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'check'
    if mode == 'thumb':
        return thumbnails()
    ep, M = build()
    if mode == 'check':
        print(f'length {ep.length:.1f} s'); print({k: round(v, 1) for k, v in M.items()})
        check.report(ep)
    elif mode == 'contact':
        a, b = (float(argv[2]), float(argv[3])) if len(argv) > 3 else (0, ep.length)
        n = int(argv[4]) if len(argv) > 4 else 24
        name = argv[5] if len(argv) > 5 else 'ep06m_contact.png'
        render.contact(ep, [a + (b - a) * (i + 0.5) / n for i in range(n)], os.path.join(OUT, name), cols=4, w=480)
    elif mode == 'main':
        render.render(ep, os.path.join(OUT, 'ep06m_main.mp4'), fps=30)


if __name__ == '__main__':
    main(sys.argv)
