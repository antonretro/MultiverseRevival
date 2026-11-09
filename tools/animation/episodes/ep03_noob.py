"""Multiverse Mayhem, episode 3: "A Roblox NOOB Fell Into Mario's World!"  (Super Mario World / SNES style)

A Roblox noob falls through a crack in the multiverse, T-posing. He never changes style (he's not from here), says OOF and
respawns, jumps with floaty Roblox physics, can't use Mario items ("ERROR: ITEM NOT SUPPORTED"), wins a dance battle and
scares Bowser off with a T-pose. Then a portal opens... and pulls MARIO into Roblox (hook for episode 4).

    python -I episodes/ep03_noob.py contact | contact_short | main | short | thumb
"""
import math, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from PIL import Image, ImageDraw
from mvanim import core, world, render, cards, text as X

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out')
TITLE = "A Roblox NOOB Fell Into Mario's World!"
G = 192
BASE = 'SMW'
Z = 1.6


def make_level():
    lv = world.Level(140)
    lv.ground(0, 139)
    lv.put(13, 8, 'brick').put(14, 8, 'question').put(15, 8, 'brick')
    for x in range(30, 34):
        lv.put(x, 5, 'brick')          # the high ledge only Roblox physics can reach
    lv.put(60, 8, 'question').put(61, 8, 'question')
    return lv


def portal_image():
    im = Image.new('RGBA', (28, 40), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for i, c in enumerate([(30, 10, 60), (120, 40, 220), (200, 90, 255), (120, 220, 255), (255, 255, 255)]):
        d.ellipse((i * 2, i * 3, 27 - i * 2, 39 - i * 3), fill=c + (255,))
    d.ellipse((10, 14, 17, 25), fill=(20, 0, 40, 255))
    return im


def build(portrait=False):
    view, out = ((150, 266), (1080, 1920)) if portrait else ((384, 216), (1920, 1080))
    ep = core.Episode(TITLE, view=view, out=out, level=make_level())
    ep.hud_label = 'OOFS'
    ep.hud_style = False
    M = {}

    mario = ep.char('mario', 'Mario', 150)
    luigi = ep.char('luigi', 'Luigi', 120)
    toad = ep.char('toad', 'Toad', 96)
    noob = ep.char('noob', 'Noob', 230, visible=False)
    gary = ep.enemy('gary', 'goomba', 600, face=-1, visible=False)
    bowser = ep.enemy('bowser', 'bowser', 700, face=-1, visible=False, z=8)
    portal = core.Actor(ep, 'portal', 'image', x=260, y=G, image=portal_image(), visible=False, z=6)

    def oof(t, respawn_x=200):
        """Noob touches something: OOF, lies flat, fades, respawns at the spawn point."""
        noob.set_anim(t, 'Oof')
        ep.sfx(t, 'PowerDown'); ep.sfx(t + 0.05, 'HitGround', vol=0.6)
        ep.count(t)
        ep.caption(t + 0.1, t + 1.2, 'OOF', 'upper', color=X.RED)
        noob.fade(t + 0.8, 0.4, 1.0, 0.0)
        t += 1.3
        noob.at(t, respawn_x, G, 'Front', 1)
        noob.fade(t, 0.3, 0.0, 1.0)
        ep.sfx(t, 'CheckPoint')
        for i in range(3):
            ep.effect(t + i * 0.08, 'star_hit', respawn_x - 10 + 10 * i, G - 40 + 8 * (i % 2), dur=0.15)
        noob.set_anim(t + 0.5, 'Idle')
        return t + 0.5

    # ================= COLD OPEN: he falls out of the sky, T-posing =================
    ep.set_theme(0, BASE)
    ep.music(0, 'Overworld', theme=BASE, vol=0.5)
    ep.cam_set(0, 190, None, Z)
    luigi.face(0, 1); toad.face(0, 1)
    t = 0.6
    ep.glitch(t, 0.5); ep.shake(t, 0.6, 3); ep.sfx(t, 'MagicBlast'); ep.flash(t, 0.2, (180, 120, 255), 0.4)
    ep.emote(mario, t + 0.2, t + 1.2, '?!')
    noob.show(t + 0.4); noob.at(t + 0.4, 230, -60, 'TPose', 1)
    noob.spin(t + 0.4, 1.0, 2.0)   # two full turns: lands upright
    t = noob.move(t + 0.4, 1.0, y=G, kind='in')
    noob.set_anim(t, 'Oof')
    ep.shake(t, 0.4, 6); ep.sfx(t, 'HitGround'); ep.sfx(t + 0.02, 'BowserFall', vol=0.5)
    ep.music_stop(t)
    ep.caption(t + 0.1, t + 2.4, "A ROBLOX NOOB FELL INTO MARIO'S WORLD", 'top', color=X.YELLOW)
    ep.zoom_on(t + 0.2, 0, noob, z=2.6, dy=-6)
    ep.emote(mario, t + 0.6, t + 1.8, '!!!'); ep.emote(luigi, t + 0.7, t + 1.8, '!!!')
    t += 2.4
    M['hook_end'] = t
    cards.logo_sting(ep, t, 2.6)
    t += 2.6
    ep.cam_set(t, 190, None, Z)
    ep.hud(t)
    M['logo_end'] = t

    # ================= SCENE 1: meet the noob =================
    ep.music(t, 'Overworld', theme=BASE, vol=0.5)
    ep.caption(t, t + 2.2, '(GARY AND MARIO SWAPPED BACK. LONG STORY.)', 'top')
    t += 0.6
    t = luigi.walk(t, 205, speed=50)
    ep.emote(luigi, t, t + 1.0, 'HELLO??')
    t += 1.1
    noob.set_anim(t, 'Idle'); ep.sfx(t, 'ItemPop', vol=0.5)
    luigi.hop(t, h=10); ep.emote(luigi, t, t + 0.8, '!')
    t += 0.8
    noob.set_anim(t, 'Front')
    t += 0.4
    noob.set_anim(t, 'Wave')
    ep.emote(noob, t, t + 1.4, 'hi :)')
    t += 1.6
    ep.emote(mario, t, t + 1.4, 'WHO ARE YOU?')
    t += 1.5
    ep.emote(noob, t, t + 1.3, 'noob')
    noob.set_anim(t, 'Idle')
    t += 1.4
    ep.caption(t, t + 1.8, "HE'S FROM ROBLOX", 'top', color=X.YELLOW)
    ep.emote(toad, t + 0.5, t + 2.0, "WHAT'S A ROBLOX?")
    t += 2.1
    M['meet_end'] = t

    # ================= SCENE 2: OOF and respawn =================
    M['oof'] = t
    gary.show(t); gary.at(t, 380, G, 'goomba', -1)
    t = gary.walk(t, 290, speed=40)
    gary.set_anim(t, ([0], 99))
    ep.emote(noob, t, t + 0.9, 'hi')
    noob.set_anim(t, 'Wave')
    t += 1.0
    t = noob.walk(t, 278, speed=40)
    t = oof(t)
    ep.caption(t - 0.3, t + 1.6, 'HE JUST... RESPAWNS?!', 'top', color=X.YELLOW)
    ep.emote(mario, t, t + 1.4, 'I ONLY HAVE 3 LIVES')
    t += 1.6
    t = noob.walk(t, 278, speed=60)                 # he does not learn
    t = oof(t)
    t += 0.2
    t = noob.walk(t, 278, speed=90)
    t = oof(t)
    ep.caption(t - 0.4, t + 1.6, "HE DOESN'T LEARN", 'top', color=X.RED)
    gary.set_anim(t, 'goomba')
    gary.walk(t + 0.6, 640, speed=50)
    ep.emote(gary, t + 0.2, t + 1.2, '...')
    t += 1.8
    M['oof_end'] = t

    # ================= SCENE 3: Roblox physics =================
    M['physics'] = t
    ledge_x = 31.5 * 16
    ep.cam_move(t, 1.2, cx=ledge_x - 60, z=1.0)   # wide enough to see the high ledge
    noob.walk(t, ledge_x - 60, speed=70)
    mario.walk(t + 0.2, ledge_x - 90, speed=70)
    luigi.walk(t + 0.3, ledge_x - 120, speed=70); toad.walk(t + 0.4, ledge_x - 140, speed=70)
    t += 2.6
    ep.emote(noob, t, t + 0.9, ':)')
    t += 0.9
    noob.jump(t, x=ledge_x, y=5 * 16, h=70, dur=1.5, sfx='JumpBig')   # floaty
    ep.caption(t + 0.3, t + 2.0, 'ROBLOX PHYSICS', 'top', color=X.YELLOW)
    t += 1.6
    ep.emote(noob, t, t + 1.0, 'ez')
    ep.emote(mario, t + 0.3, t + 1.1, '!')
    t += 1.2
    mario.jump(t, x=ledge_x - 40, h=40, dur=0.55)                    # Mario can't
    ep.sfx(t + 0.35, 'NotCorrect')
    t += 0.7
    ep.emote(mario, t, t + 1.1, '...')
    t += 1.3
    noob.jump(t, x=ledge_x - 70, y=G, h=20, dur=1.0, sfx=None)
    t += 1.2
    ep.cam_move(t, 0.5, z=Z)
    M['physics_end'] = t

    # ================= SCENE 4: Mario items don't work on him =================
    M['items'] = t
    nx, _ = noob.xy(t)
    for k, (sp, label) in enumerate((('mushroom', 'ERROR: ITEM NOT SUPPORTED'), ('flower', 'ERROR: STILL NOT SUPPORTED'),
                                      ('star', 'ERROR 404: STAR NOT FOUND'))):
        it = ep.item(f'gift{k}', sp, nx - 30, G - 30, visible=False)
        it.show(t); it.at(t, *toad.xy(t))
        ep.emote(toad, t, t + 0.8, 'TRY THIS!')
        tt = it.move(t + 0.3, 0.5, x=nx, y=G - 10, arc=24)
        it.hide(tt)
        ep.sfx(tt, 'NotCorrect')
        noob.set_anim(tt, 'Shock')
        ep.caption(tt, tt + 1.5, label, 'top', color=X.RED)
        noob.set_anim(tt + 1.0, 'Idle')
        t = tt + 1.6
    M['items_end'] = t

    # ================= SCENE 5: dance battle =================
    M['dance'] = t
    ep.music(t, 'Starman', vol=0.5)
    ep.caption(t, t + 2.0, 'DANCE BATTLE', 'center', color=X.YELLOW, size=int(ep.out[1] * (0.05 if portrait else 0.08)))
    noob.set_anim(t, 'Dance')
    for k in range(10):                      # Mario's "dancing": jump, crouch, jump, crouch
        mario.set_anim(t + k * 0.35, 'Crouch' if k % 2 else 'LookUp')
    luigi.hop(t + 0.8, 8); luigi.hop(t + 1.4, 8); luigi.hop(t + 2.0, 8)
    t += 2.4
    ep.emote(mario, t, t + 1.0, '...')
    mario.set_anim(t, 'Idle')
    ep.caption(t + 0.3, t + 1.9, 'WINNER: THE NOOB', 'top', color=X.GREEN)
    ep.sfx(t + 0.3, 'ClapLong', vol=0.6)
    t += 2.0
    M['dance_end'] = t

    # ================= SCENE 6: Bowser vs the T-pose =================
    M['bowser'] = t
    ep.music_stop(t)
    noob.set_anim(t, 'Idle')
    ep.shake(t, 0.3, 4); ep.sfx(t, 'HitGround')
    ep.music(t + 0.4, 'Boss', theme=BASE, vol=0.55)
    bx0, _ = noob.xy(t)
    bowser.show(t); bowser.at(t, bx0 + 200, G, 'bowser', -1)
    for k in range(4):
        ep.shake(t + 0.3 + k * 0.45, 0.2, 5); ep.sfx(t + 0.3 + k * 0.45, 'HitGround', vol=0.7)
    t = bowser.walk(t + 0.2, bx0 + 70, speed=70)
    bowser.set_anim(t, 'bowser_fire'); ep.sfx(t, 'BowserFire')
    ep.caption(t, t + 1.6, 'BOWSER', 'top', color=X.RED)
    for a, d in ((mario, -1), (luigi, -1), (toad, -1)):
        ep.emote(a, t + 0.2, t + 1.0, '!!!')
        ax, _ = a.xy(t)
        a.walk(t + 0.6, ax - 140, speed=150)
    t += 2.0
    ep.music_stop(t)
    noob.set_anim(t, 'Front')
    t += 0.5
    noob.set_anim(t, 'TPose'); ep.sfx(t, 'Freeze')
    ep.zoom_on(t, 0, noob, z=2.4, hold=1.6, dy=-8)
    ep.caption(t + 0.2, t + 2.0, '*T-POSES*', 'top', color=X.YELLOW)
    t += 1.9
    bowser.set_anim(t, 'bowser')
    ep.emote(bowser, t, t + 1.0, '?')
    t += 1.1
    bowser.walk(t, bx0 + 400, speed=60)
    ep.emote(bowser, t + 0.2, t + 1.2, '...')
    ep.caption(t, t + 2.0, 'T-POSE: SUPER EFFECTIVE', 'top', color=X.GREEN)
    ep.music(t + 0.3, 'Overworld', theme=BASE, vol=0.5)
    for a, dx in ((mario, -30), (luigi, -55), (toad, -80)):
        a.walk(t + 0.6, bx0 + dx, speed=120)
    ep.sfx(t + 1.0, 'ClapLong', vol=0.6)
    t += 2.6
    noob.set_anim(t, 'Idle')
    M['bowser_end'] = t

    # ================= SCENE 7: the portal (hook) =================
    M['portal'] = t
    px = bx0 + 60
    portal.show(t); portal.at(t, px, G)
    portal.grow(t, 0.5, 0.1, 1.0, 'back')
    ep.glitch(t, 0.4); ep.sfx(t, 'CircleOut'); ep.shake(t, 0.5, 3)
    ep.cam_move(t, 0.4, cx=px - 50, z=Z)
    ep.emote(noob, t + 0.6, t + 1.6, '!! home')
    ep.emote(mario, t + 0.8, t + 1.8, '?')
    t += 1.9
    mario.walk(t, px - 20, speed=40)            # curious Mario...
    t += 1.2
    mario.move(t, 0.7, x=px, y=G - 10, kind='in')
    mario.spin(t, 0.7, 2)
    mario.grow(t, 0.7, 1.0, 0.0, 'in')
    ep.sfx(t, 'PipeEnter'); ep.flash(t + 0.6, 0.3, (200, 140, 255), 0.6)
    t += 0.8
    mario.hide(t)
    ep.emote(luigi, t, t + 1.2, 'MARIO?!')
    ep.emote(noob, t + 0.3, t + 1.4, 'uh oh')
    portal.grow(t + 1.0, 0.4, 1.0, 0.0, 'in')
    ep.caption(t + 0.2, t + 2.0, 'MARIO WENT TO ROBLOX', 'top', color=X.YELLOW)
    t += 1.6
    ep.hold(t, t + 3.0)
    cards.to_be_continued(ep, t, 3.0)
    ep.music_stop(t)
    t += 3.0
    M['tbc_end'] = t

    # end screen
    ep.hud(t, False)
    ep.music(t, 'CharacterSelect', vol=0.45)
    portal.hide(t); mario.show(t); mario.grow(t, 0.01, 0.0, 1.0); mario.spin(t, 0.01, 0, 0)
    for a, dx in ((mario, -40), (luigi, -14), (toad, 10), (noob, 40)):
        a.at(t, 300 + dx, G, 'Idle', 1)
    ep.cam_set(t, 300, None, Z)
    cards.end_card(ep, t, 8.0, 'EVERY TIME GARY JUMPS, MARIO GETS WEIRDER', preview=os.path.join(OUT, 'ep02_thumb.png'))
    t += 8.0
    ep.length = t
    return ep, M


def short_segments(M):
    return [
        (0.0, M['hook_end'] - 0.2),
        (M['oof'] + 2.4, M['oof'] + 7.0),
        (M['physics'] + 3.5, M['physics_end'] - 1.2),
        (M['items'], M['items'] + 2.4),
        (M['bowser'] + 2.3, M['bowser_end'] - 1.0),
        (M['portal'], M['tbc_end']),
    ]


def short_banner(img, tc, ts):
    W, H = img.size
    X.paste_center(img, X.label("A ROBLOX NOOB FELL INTO\nMARIO'S WORLD", int(W * 0.072), X.WHITE, 'impact', stroke=int(W * 0.007)),
                   W / 2, H * 0.09)


def thumbnail(ep, M):
    from PIL import ImageDraw as D
    tt = M['bowser'] + 5.4                   # the T-pose vs Bowser
    ep.hud(tt - 0.01, False)
    nx, _ = ep.actors[3].xy(tt)              # the noob
    ep.cam_set(tt - 0.005, nx + 45, None, 2.0)
    img = ep.frame(tt)
    W, H = img.size
    X.paste_center(img, X.label('ROBLOX NOOB\nIN MARIO?!', 150, X.YELLOW, 'impact', stroke=12), W * 0.5, H * 0.2)
    img.convert('RGB').save(os.path.join(OUT, 'ep03_thumb.png'))


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    if mode in ('contact', 'main', 'thumb'):
        ep, M = build(False)
        print(f'main length {ep.length:.1f}s', {k: round(v, 2) for k, v in M.items()})
        if mode == 'contact':
            render.contact(ep, [i * 2.0 for i in range(int(ep.length / 2))], os.path.join(OUT, 'ep03_contact_main.png'), cols=6, w=320)
        elif mode == 'main':
            render.render(ep, os.path.join(OUT, 'ep03_main.mp4'))
        else:
            thumbnail(ep, M)
    if mode in ('contact_short', 'short'):
        ep, M = build(True)
        segs = short_segments(M)
        print(f'short length {sum(b - a for a, b in segs):.1f}s')
        if mode == 'contact_short':
            ep.overlay(0, ep.length, lambda img, t, e: short_banner(img, t, t), z=99)
            times = []
            for a, b in segs:
                times += [a + (b - a) * k / 3 for k in range(3)]
            render.contact(ep, times, os.path.join(OUT, 'ep03_contact_short.png'), cols=6, w=200)
        else:
            render.render_cut(ep, segs, os.path.join(OUT, 'ep03_short.mp4'), extra=short_banner)


if __name__ == '__main__':
    main(sys.argv)
