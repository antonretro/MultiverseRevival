"""Multiverse Mayhem, episode 2: "Every Time a GOOMBA Jumps, Mario Gets WEIRDER!"

Standalone: a Goomba eats a weird mushroom on screen. Every Gary hop does something weirder
to Mario: Weird Mushroom -> tiny -> giant -> a coin (Luigi pockets him) -> four Marios -> four Goombas ("IT'S-A ME") ->
upside down -> HD-only -> Wario -> Kirby (who swallows Gary) -> the final hop swaps them: Gary IS Mario now.

    python -I episodes/ep02_gary_jumps.py contact | contact_short | main | short | thumb
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from mvanim import core, world, render, cards, text as X

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out')
TITLE = 'Every Time a GOOMBA Jumps, Mario Gets WEIRDER!'
G = 192
BASE = 'SMB3'
Z = 1.8   # this episode is character comedy: the camera sits closer than episode 1


def make_level():
    lv = world.Level(160)
    lv.ground(0, 159)
    lv.put(26, 8, 'brick').put(27, 8, 'question').put(28, 8, 'brick')   # clear of giant Mario's head
    lv.put(48, 8, 'brick').put(49, 8, 'brick')
    lv.put(80, 7, 'question').put(81, 7, 'brick').put(82, 7, 'question')
    lv.put(112, 8, 'brick').put(113, 8, 'brick').put(114, 8, 'brick')
    return lv


def build(portrait=False):
    view, out = ((150, 266), (1080, 1920)) if portrait else ((384, 216), (1920, 1080))
    ep = core.Episode(TITLE, view=view, out=out, level=make_level())
    ep.hud_label = 'GOOMBA JUMPS'
    ep.hud_style = False
    M = {}
    cy = ep.base_cy

    mario = ep.char('mario', 'Mario', 200)
    luigi = ep.char('luigi', 'Luigi', 236, face=-1)
    toad = ep.char('toad', 'Toad', 262, face=-1)
    gary = ep.enemy('gary', 'goomba', 300, face=-1)

    def sparkle(t, a, n=2):
        x, y = a.xy(t)
        for i in range(n):
            ep.effect(t + i * 0.12, 'star_hit', x - 5 + 10 * i, y - 22 + 6 * (i % 2), dur=0.12)   # close: stays on screen

    def hop(t, h=14, sfx='MagicBlast', move=True):
        """Gary hops: the counter goes up and something weird happens to Mario at t + 0.18."""
        if move:
            gary.jump(t, h=h, dur=0.38, sfx='JumpSmall', land=None)
        else:
            ep.sfx(t, 'JumpSmall')
        ep.count(t + 0.18)
        if sfx:
            ep.sfx(t + 0.18, sfx, vol=0.6)
        ep.flash(t + 0.18, 0.15, (200, 120, 255), strength=0.2)
        sparkle(t + 0.18, gary)
        return t + 0.18

    def puff(t, a):
        x, y = a.xy(t)
        ep.effect(t, 'puff', x, y - 8, dur=0.25)

    # ================= COLD OPEN =================
    ep.set_theme(0, BASE)
    ep.music(0, 'Overworld', theme=BASE, vol=0.5)
    ep.cam_set(0, 250, None, Z)
    ep.hud(0)
    # Frame one = the most surprising image (Short 1 data: viewers decide in 1-2 s): a GIANT Mario already
    # towering over the Goomba, stomping. The first hop then turns him into a coin.
    mario.grow(0, 0.01, 2.6, 2.6)                 # giant at frame 0 (no grow-in)
    mario.at(0, 180, G, 'Idle', 1)                # a step left of his usual spot: room beside Luigi
    ep.allow_overlap(0, 0.9)                      # giant Mario looming over the Goomba
    for k in range(2):                            # stomp... stomp...
        mario.walk(k * 0.3, 180 + 7 * (k + 1), speed=40)
        ep.shake(k * 0.3 + 0.15, 0.15, 5); ep.sfx(k * 0.3 + 0.15, 'HitGround', vol=0.8)
    t = 0.7
    w = hop(t); mario.grow(w, 0.01, 2.6, 1.0); mario.become(w, 'item', species='coin'); ep.sfx(w, 'Coin')
    t += 0.6
    w = hop(t); mario.become(w); mario.set_form(w, 'Weird'); ep.sfx(w, 'PowerUpWeird', vol=0.5)
    t += 0.55
    w = hop(t); mario.set_form(w, 'Big'); mario.grow(w, 0.2, 1.0, 0.4, 'out'); ep.sfx(w, 'PowerDown', vol=0.5)
    t += 0.55
    w = hop(t); mario.grow(w, 0.01, 0.4, 1.0); mario.lock_theme(w, 'WarioLand'); ep.music_stop(w)
    ep.zoom_on(w + 0.25, 0, mario, z=2.3)         # after the hop's sparkles (they'd be off camera)
    ep.emote(mario, w + 0.2, w + 1.3, '?!')
    ep.sfx(w + 0.2, 'NotCorrect')
    t = w + 1.4
    M['hook_end'] = t
    cards.logo_sting(ep, t, 2.6)
    t += 2.6
    # reset everyone for the story
    mario.lock_theme(t, 'world'); mario.set_form(t, 'Big'); mario.become(t)
    mario.at(t, 200, G, 'Idle', 1)                # back to his spot (the giant stomps moved him)
    ep.set_jumps(t, 0)
    ep.cam_set(t, 280, None, Z)
    M['logo_end'] = t

    # ================= SET-UP =================
    ep.music(t, 'Overworld', theme=BASE, vol=0.5)
    gary.at(t, 420, G, 'goomba', -1)
    shroom = ep.item('shroom', 'mystery', 330, G, visible=False)
    shroom.show(t)
    t = gary.walk(t + 0.2, 334, speed=45)
    shroom.hide(t); ep.sfx(t, 'PowerUpWeird')
    gary.grow(t, 0.3, 1.0, 1.4, 'out'); gary.grow(t + 0.3, 0.3, 1.4, 1.0, 'inout')
    ep.flash(t + 0.1, 0.2, (200, 120, 255), 0.3)
    for k in range(3):
        sparkle(t + 0.2 + k * 0.3, gary, 1)
    t += 0.8
    t = gary.walk(t, 300, speed=45)
    gary.set_anim(t, ([0], 99))
    ep.emote(luigi, t + 0.1, t + 0.9, '!')        # (Mario is out of this close shot: he doesn't talk here)
    luigi.face(t, 1); toad.face(t, 1)
    ep.emote(gary, t + 0.6, t + 1.8, ':)')
    ep.zoom_on(t + 0.6, 0, gary, z=2.2, hold=1.1, dy=-8)
    t += 2.1

    # 1. Weird Mushroom Mario
    M['weird'] = t
    w = hop(t)
    mario.set_form(w, 'Weird'); ep.sfx(w, 'PowerUpWeird')
    t = w + 0.8
    mario.set_anim(t, 'LookUp')
    ep.emote(mario, t, t + 1.0, '?', voice=('Mario', 'hmm'))
    luigi.hop(t + 0.6, h=6); luigi.hop(t + 0.9, h=6)
    ep.emote(luigi, t + 0.6, t + 1.8, 'HA HA')
    t += 2.2
    mario.set_anim(t, 'Idle')

    # 2. Tiny Mario (lands on Gary's head and gets carried off)
    M['tiny'] = t
    mario.jump(t, x=300, y=G - 14, h=44, dur=0.6)
    w = hop(t + 0.15, h=6)
    mario.set_form(w, 'Big'); mario.grow(w, 0.2, 1.0, 0.35, 'out'); ep.sfx(w, 'PowerDown')
    t += 0.6
    ep.emote(mario, t + 0.1, t + 1.2, '...')
    ride0 = t
    ep.allow_overlap(t - 0.2, t + 3.0)            # tiny Mario riding the Goomba
    t = gary.walk(t + 0.6, 360, speed=40)
    gary.set_anim(t, ([0], 99))
    g_top = gary.bounds(ride0, tight=True)[1] - gary.xy(ride0)[1]      # Gary's REAL head top (measured, not guessed)
    mario.ride(ride0, t + 0.6, gary, dx=0, dy=g_top)                   # feet ON his head, not inside it
    gary.shiver(t, 0.5, 2)
    ep.emote(gary, t, t + 0.8, 'SHOO')
    t += 0.6
    mario.jump(t, x=330, y=G, h=20, dur=0.45, sfx=None)
    t += 0.9

    # 3. Giant Mario
    M['giant'] = t
    w = hop(t)
    mario.grow(w, 0.45, 0.35, 3.0, 'back'); ep.sfx(w, 'PowerUpMega'); ep.shake(w, 0.5, 5)
    ep.allow_overlap(w - 0.4, w + 2.6)            # giant Mario looming over the Goomba
    ep.music(w, 'Giant', vol=0.5)
    ep.cam_move(w, 0.4, cx=350, z=1.0)
    t = w + 0.9
    ep.emote(gary, t, t + 1.4, '!!!')
    for k in range(3):  # stomp... stomp...
        mario.walk(t + k * 0.45, 330 + 6 * (k + 1), speed=40)
        ep.shake(t + k * 0.45 + 0.2, 0.2, 5); ep.sfx(t + k * 0.45 + 0.2, 'HitGround', vol=0.8)
    t += 1.5

    # 4. Mario is a coin. Luigi pockets him.
    M['coin'] = t
    w = hop(t, h=20)
    mario.grow(w, 0.01, 3.0, 1.0); mario.become(w, 'item', species='coin'); ep.sfx(w, 'Coin')
    mario.move(w, 0.3, y=G - 6, kind='in')
    ep.music_stop(w)
    ep.cam_move(w, 0.4, cx=312, z=Z)
    t = w + 1.0
    ep.emote(toad, t, t + 1.0, '!')
    t = luigi.walk(t + 0.4, 340, speed=70)
    mario.hide(t); ep.sfx(t, 'Coin')
    ep.effect(t, 'coinpop', 342, G - 30, dur=0.4)
    ep.music(t + 0.4, 'Overworld', theme=BASE, vol=0.5)
    ep.emote(luigi, t + 0.3, t + 1.3, ':D', voice=('Luigi', 'bingo'))   # happy "Bingo, ho ho ho!" (was Mamma mia)
    # Toad's full over-the-top shriek (Anthony picked the funny one): kept WHOLE, the next beats wait for it
    s1 = ep.emote(toad, t + 1.3, t + 2.4, "THAT WAS MARIO", voice=('Toad', 'shriek'))   # bubble stretches to the clip
    toad.shiver(t + 1.4, s1 - t - 1.6, 2)
    luigi.shiver(t + 2.5, 0.8, 2)                 # Luigi realises what he just pocketed
    ep.emote(luigi, s1 + 0.1, s1 + 1.0, '!!!')
    t = s1 + 1.2
    w = hop(t, h=10)
    mario.become(w); mario.show(w); mario.at(w, 340, G - 30)
    mario.jump(w, x=310, y=G, h=26, dur=0.5, sfx=None)
    ep.sfx(w, 'ItemPop')
    t = w + 0.6
    ep.emote(mario, t, t + 1.2, '@_@', voice=('Mario', 'ugh'))      # dizzy
    mario.face(t, 1)
    t += 1.4
    M['coin_end'] = t

    # 4b. Mario is a ? block. Toad bonks him.
    M['block'] = t
    w = hop(t)
    mario.become(w, 'tile', anim=(world.QUESTION_ANIM, 8))
    mx, _ = mario.xy(w)
    mario.move(w, 0.3, y=G - 44, kind='out')
    ep.sfx(w, 'ItemPop')
    t = w + 0.6
    ep.emote(toad, t + 0.5, t + 1.4, '!')
    t = toad.walk(t + 0.6, mx, speed=60)
    blk_bottom = mario.bounds(t + 0.1, tight=True)[3]          # the block's real underside
    head = toad.bounds(t + 0.1, tight=True)[1]                  # Toad's real head top (his hitbox = his sprite)
    toad.jump(t + 0.2, h=head - blk_bottom, dur=0.36, sfx='JumpSmall')
    hit = t + 0.2 + 0.18                                        # at the top of the jump: head on the block
    ep.event_log.append((hit, 'block hit', mario))              # so the glitch checker verifies the contact
    mario.move(hit, 0.06, y=G - 50, kind='out'); mario.move(hit + 0.06, 0.08, y=G - 44, kind='in')
    mario.set_anim(hit, 5)
    ep.sfx(hit, 'HitBlock'); ep.sfx(hit + 0.03, 'Coin')
    ep.effect(hit, 'coinpop', mx, G - 64, dur=0.45)
    ep.emote(mario, hit + 0.15, hit + 1.3, 'OW', voice=('Mario', 'ouch'))
    ep.emote(toad, hit + 0.5, hit + 1.6, ':D')
    toad.walk(hit + 1.0, mx - 40, speed=60)
    t = hit + 2.4
    w = hop(t, h=8)
    mario.become(w); mario.move(w, 0.3, y=G, kind='in')
    ep.sfx(w + 0.3, 'HitGround')
    ep.emote(luigi, w + 0.45, w + 1.6, 'HELLO, MARIO!')   # Luigi greets Mario as he returns to normal
    t = w + 1.8
    M['block_end'] = t

    # 5. Four Marios
    M['clones'] = t
    luigi.walk(t - 1.0, 236, speed=90); toad.walk(t - 1.0, 212, speed=90); gary.walk(t - 1.0, 404, speed=90)
    mx0, _ = mario.xy(t)
    clones = [ep.char(f'clone{i}', 'Mario', mx0 + dx, visible=False) for i, dx in enumerate((-52, -26, 24))]
    w = hop(t)
    for i, c in enumerate(clones):
        c.show(w + 0.08 * i); c.at(w, None, G, 'Idle', 1)
        puff(w + 0.08 * i, c)
        ep.sfx(w + 0.08 * i, f'Combo{i + 1}', vol=0.6)
    t = w + 0.6
    for i, c in enumerate([mario] + clones):
        ep.emote(c, t + 0.1 * i, t + 1.0, '?')
    t += 1.3
    ep.emote(gary, t, t + 1.0, 'UH OH')
    t += 0.9
    for c in [mario] + clones:      # all four charge at Gary...
        c.walk(t, c.xy(t)[0] + 30, speed=110)
    w = hop(t + 0.2)                # ...and turn into Goombas
    for c in [mario] + clones:
        c.become(w, 'enemy', species='goomba')
        c.at(w + 0.27, None, G)
    ep.sfx(w, 'PowerUpWeird')                     # a transformation, not a stomp ('Pressed' = feet on a head)
    ep.allow_overlap(w - 0.3, w + 5.5)            # the Goomba crowd is the joke
    t = w + 0.8
    ep.emote(gary, t + 0.4, t + 1.8, 'BROTHERS?!')
    t += 2.0
    ep.emote(luigi, t, t + 1.4, 'WHICH ONE IS MARIO??')
    t += 1.5
    w = hop(t, h=8)
    for c in clones:
        puff(w, c); c.hide(w)
    ep.emote(mario, w + 0.2, w + 1.6, "IT'S-A ME")
    t = w + 1.8
    mario.become(t)
    puff(t, mario); ep.sfx(t, 'PowerUp')
    mario.walk(t + 0.3, 290, speed=60)            # make room for Luigi's plan
    t += 0.8
    M['clones_end'] = t

    # 5b. Luigi's plan: hold Gary up so he can't jump. He wiggles anyway.
    M['hold'] = t
    ep.emote(luigi, t, t + 1.6, "DON'T LET IT JUMP!", voice=('Luigi', 'letsgo'))
    gx, _ = gary.xy(t)
    t = luigi.walk(t + 0.3, gx - 4, speed=70, end_anim='CarryIdle')
    ep.sfx(t, 'ItemStackStore')
    hold0 = t
    luigi.set_anim(t, 'CarryIdle')
    t += 0.4
    t = luigi.walk(t, gx - 40, speed=40, anim='CarryRun', end_anim='CarryIdle')
    luigi.face(t, 1)
    ep.emote(luigi, t, t + 1.0, 'EZ', voice=('Luigi', 'ohyeah'))
    t += 1.2
    ep.emote(gary, t, t + 0.6, '...')
    w = hop(t + 0.6, move=False)              # a tiny wiggle is enough
    mario.become(w, 'char', who='Luigi')
    t = w + 0.9
    ep.emote(mario, t, t + 1.0, '?')
    ep.emote(toad, t + 0.6, t + 2.0, 'TWO LUIGIS??')
    t += 2.2
    gary.ride(hold0, t, luigi, dx=0, dy=-30)
    ep.allow_overlap(hold0 - 0.5, t + 0.3)        # Luigi holding the Goomba up
    gary.move(t, 0.25, y=G, kind='in')
    gary.walk(t + 0.4, 372, speed=50)             # and it wanders off a bit
    luigi.walk(t + 0.5, 250, speed=50)
    luigi.set_anim(t, 'Idle')
    ep.sfx(t + 0.25, 'HitGround', vol=0.5)
    t += 0.6
    M['hold_end'] = t

    # 6. Upside-down Mario
    M['upside'] = t
    w = hop(t)
    mario.become(w)
    mario.flip_upside(w, 'stand'); ep.sfx(w, 'Freeze')
    ep.glitch(w, 0.4)
    t = w + 0.5
    t = mario.walk(t + 0.3, 310, speed=30)
    t += 0.6
    mario.flip_upside(t, False)

    # 7. HD-only Mario (Luigi: not again...)
    M['hd'] = t
    w = hop(t)
    mario.lock_theme(w, 'NSMBU'); ep.sfx(w, 'PowerUp')
    t = w + 0.5
    ep.cam_move(t, 0.3, cx=262, z=2.2)
    ep.emote(luigi, t + 0.4, t + 1.9, 'NOT AGAIN...', voice=('Luigi', 'ohno'))
    t = ep.cam_move(t + 2.1, 0.3, cx=312, z=Z)

    # 8. Wario
    M['wario'] = t
    w = hop(t)
    mario.lock_theme(w, 'WarioLand')
    ep.music(w, 'Overworld', theme='WarioLand', vol=0.55)
    t = w + 0.4
    mx_, _ = mario.xy(t); tx_, _ = toad.xy(t)
    ep.cam_move(t, 0.12, cx=(mx_ + tx_) / 2, z=1.9, kind='out')     # Mario AND screaming Toad in shot
    ep.cam_move(t + 1.5, 0.25, cx=312, z=Z)
    ep.emote(toad, t + 0.5, t + 1.8, 'AAAAA!')
    toad.hop(t + 0.5, h=12)
    t += 2.0
    M['wario_end'] = t

    # 9. Kirby Mario swallows Gary
    M['kirby'] = t
    w = hop(t)
    mario.become(w, 'char', who='Luigi'); mario.lock_theme(w, 'MarioInKA')
    ep.music(w, 'Overworld', theme='MarioInKA', vol=0.5)
    t = w + 0.5
    ep.emote(mario, t + 0.3, t + 1.3, 'POYO!', voice=('Kirby', 'poyo'))
    t += 1.5
    gx, _ = gary.xy(t)
    kx = mario.xy(t)[0]
    to_gary = 1 if gx > kx else -1
    mario.face(t - 0.15, to_gary)                 # Kirby faces the Goomba before sucking it in
    gary.move(t, 0.35, x=kx + 6 * to_gary, kind='in')
    ep.sfx(t, 'YoshiTongue'); ep.sfx(t + 0.35, 'YoshiSwallow')
    gary.hide(t + 0.35)
    mario.grow(t + 0.35, 0.25, 1.0, 1.5, 'back')
    t += 0.8
    ep.emote(luigi, t + 0.2, t + 1.4, '!!!')
    t += 2.0
    gary.show(t); gary.at(t, kx + 10 * to_gary, G - 10)
    gary.move(t, 0.6, x=gx + 30 * to_gary, y=G, arc=30, kind='linear')   # spat out the way Kirby faces
    ep.sfx(t, 'YoshiSpit')
    mario.grow(t, 0.2, 1.5, 1.0)
    lx = luigi.xy(t)[0]
    mario.face(t + 0.7, 1 if lx > kx else -1)     # then turns to the others
    t += 0.9
    gary.set_anim(t, ([0], 99))
    ep.emote(gary, t, t + 1.2, '>:(', voice=('Goomba', 'ouch'))     # just got spat out
    t += 1.3
    M['kirby_end'] = t

    # 10. The swap
    M['swap'] = t
    ep.music_stop(t)
    ep.zoom_on(t, 0, gary, z=2.0, dy=-10)
    ep.emote(gary, t + 0.2, t + 1.0, '...')
    t += 1.2
    gary.jump(t, h=30, dur=0.6, sfx='JumpBig', land=None)
    w = t + 0.3
    ep.count(w)
    ep.flash(w, 0.5, (255, 255, 255)); ep.glitch(w, 0.5); ep.shake(w, 0.6, 6)
    ep.sfx(w, 'PowerUpMega'); ep.sfx(w + 0.05, 'MagicBlast')
    ep.cam_move(w, 0.3, cx=300, z=1.6)
    mario.become(w, 'enemy', species='goomba'); mario.lock_theme(w, 'world')
    gary.become(w, 'char', who='Mario')
    gary.face(w, -1); mario.face(w, 1)            # the swapped pair look at each other (Anthony)
    t += 1.0
    ep.emote(gary, t + 0.3, t + 1.4, '!!!', voice=('Mario', 'ooooh'))   # amazed in his new body
    ep.emote(mario, t + 1.0, t + 2.4, 'AAAAA!', voice=('Goomba', 'scream'))
    t += 2.4
    ep.emote(gary, t, t + 1.2, ':)')
    ep.music(t + 0.3, 'Boss', theme=BASE, vol=0.5)
    t += 1.3
    M['gary_mario_jump'] = t
    gary.jump(t, h=40, dur=0.55)
    ep.switch(t + 0.08, 'SMW', music=None, count=False)
    t += 0.7
    gary.jump(t, h=40, dur=0.55)
    ep.switch(t + 0.08, 'SMAS', music=None, count=False)       # Luigi + Toad are on screen: a style that has them
    t += 0.7
    gary.jump(t, h=40, dur=0.55)
    ep.switch(t + 0.08, 'SMB2', music=None, count=False)
    t += 1.0
    ep.hold(t, t + 3.0)
    cards.to_be_continued(ep, t, 3.0)
    ep.music_stop(t)
    t += 3.0
    M['tbc_end'] = t

    # end screen over a calm group shot
    ep.hud(t, False)
    ep.set_theme(t, BASE)
    ep.music(t, 'CharacterSelect', vol=0.45)
    gx = 290                                      # clear of the brick row at x 416+ (the subscribe button goes up here)
    for a, dx in ((mario, -30), (luigi, -6), (toad, 18), (gary, 44)):
        a.at(t, gx + dx, G, None, 1)
    ep.cam_set(t, gx, None, Z)
    # Subscribe bonk (Anthony: at the end, after the story, never inside it): the whole cast bonks it at once
    M['subscribe'] = t
    t = cards.subscribe_bonk(ep, t + 0.4, [mario, luigi, toad, gary])
    cards.end_card(ep, t, 8.0, 'EVERY TIME MARIO JUMPS, THE GAME CHANGES', preview=os.path.join(OUT, 'ep01_thumb.png'))
    t += 8.0
    ep.length = t
    return ep, M


def short_segments(M):
    return [
        (0.0, M['hook_end'] - 0.3),
        (M['weird'], M['tiny'] + 2.0),
        (M['giant'], M['coin_end'] - 1.4),
        (M['block'], M['block'] + 4.6),
        (M['clones'] + 3.0, M['clones_end'] - 0.6),
        (M['wario'], M['wario_end']),
        (M['kirby'] + 2.0, M['kirby_end'] - 1.3),
        (M['swap'] + 1.2, M['tbc_end']),
    ]


def short_banner(img, tc, ts):
    W, H = img.size
    X.paste_center(img, X.label('EVERY TIME A GOOMBA JUMPS\nMARIO GETS WEIRDER', int(W * 0.075), X.WHITE, 'impact', stroke=int(W * 0.007)),
                   W / 2, H * 0.09)


def thumbnail(ep, M):
    """One clean image (giant Mario towering over the tiny Goomba) + one title. No HUD, captions or bubbles."""
    tt = M['giant'] + 1.2
    gx, _ = [a for a in ep.actors if a.name == 'gary'][0].xy(tt)
    mx, _ = [a for a in ep.actors if a.name == 'mario'][0].xy(tt)
    ep.cam_set(tt - 0.005, (gx + mx) / 2 + 10, None, 1.25)   # whole giant Mario below the title
    img = ep.frame(tt, clean=True)
    W, H = img.size
    X.paste_center(img, X.label('GOOMBA JUMPS =' + chr(10) + 'MARIO GETS WEIRD', 130, X.YELLOW, 'impact', stroke=12), W / 2, H * 0.19)
    img.convert('RGB').save(os.path.join(OUT, 'ep02_thumb.png'))


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    if mode in ('contact', 'main', 'thumb'):
        ep, M = build(False)
        print(f'main length {ep.length:.1f}s', {k: round(v, 2) for k, v in M.items()})
        if mode == 'contact':
            render.contact(ep, [i * 2.0 for i in range(int(ep.length / 2))], os.path.join(OUT, 'ep02_contact_main.png'), cols=6, w=320)
        elif mode == 'main':
            render.render(ep, os.path.join(OUT, 'ep02_main.mp4'))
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
            render.contact(ep, times, os.path.join(OUT, 'ep02_contact_short.png'), cols=7, w=200)
        else:
            render.render_cut(ep, segs, os.path.join(OUT, 'ep02_short.mp4'), extra=short_banner)


if __name__ == '__main__':
    main(sys.argv)
