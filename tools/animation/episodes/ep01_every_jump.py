"""Multiverse Mayhem, episode 1: "Every Time Mario JUMPS, the GAME Changes!"

Run from tools/animation:
    python -I episodes/ep01_every_jump.py contact      # contact sheets of both versions (fast check)
    python -I episodes/ep01_every_jump.py main         # 16:9 video  -> out/ep01_main.mp4
    python -I episodes/ep01_every_jump.py short        # 9:16 Short  -> out/ep01_short.mp4
    python -I episodes/ep01_every_jump.py thumb        # thumbnail   -> out/ep01_thumb.png

Running gags: only Mario's jumps change the game (bounces count too); Gary the Goomba comes back in every new game;
Luigi and Toad were "not invited to HD" (the HD style packs never had their art); Luigi never gets the power-up.
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from mvanim import core, world, render, cards, text as X
from mvanim.core import ITEM

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out')
TITLE = 'Every Time Mario JUMPS, the GAME Changes!'

G0, G1 = 192, 176          # ground before / after the step at tile 44
STEP_X = 44 * 16
PIT = (54, 58)             # pit tiles (inclusive)


def make_level():
    lv = world.Level(150)
    lv.ground(0, 43)
    lv.ground(44, PIT[0] - 1, top=11)
    lv.ground(PIT[1] + 1, 149, top=11)
    lv.put(30, 8, 'brick').put(31, 8, 'brick').put(32, 8, 'brick')
    lv.put(70, 7, 'brick').put(71, 7, 'brick')
    return lv


def build(portrait=False):
    view, out = ((150, 266), (1080, 1920)) if portrait else ((384, 216), (1920, 1080))
    ep = core.Episode(TITLE, view=view, out=out, level=make_level())
    M = {}
    cy = ep.base_cy

    mario = ep.char('mario', 'Mario', 150)
    luigi = ep.char('luigi', 'Luigi', -100, face=-1, visible=False)
    toad = ep.char('toad', 'Toad', -100, face=-1, visible=False)
    gary = ep.enemy('gary', 'goomba', -100, face=-1, visible=False)

    def stomp(t, who, target, land_x, theme_up=None, theme_bounce=None, combo=1, kill=False, top=12, ground=None):
        """Jump onto target (switching game if theme_up), squash it, bounce off (switching again if theme_bounce)."""
        ground = G0 if ground is None else ground
        tx, ty = target.xy(t + 0.5)
        t1 = who.jump(t, x=tx, y=ty - top, h=40, dur=0.5)
        if theme_up:
            ep.switch(t + 0.05, theme_up)
        if target.species == 'goomba':
            target.set_anim(t1, 'goomba_flat')
        elif target.species == 'koopa':
            target.set_anim(t1, 'koopa_shell')
        target.at(t1)
        ep.sfx(t1, 'Pressed'); ep.sfx(t1 + 0.02, f'Combo{min(7, combo)}')
        ep.effect(t1, 'star_hit', tx, ty - 6, dur=0.12)
        t2 = who.jump(t1, x=land_x, y=ground, h=26, dur=0.42, sfx=None)
        if theme_bounce:
            ep.switch(t1 + 0.05, theme_bounce)
        if kill:
            if target.species == 'koopa':
                target.set_anim(t1 + 0.1, 'koopa_spin')
                target.knock(t1 + 0.12, dx=180 * (1 if land_x < tx else -1), sfx='Kicked')
            else:
                target.hide(t1 + 0.35)
                ep.effect(t1 + 0.35, 'puff', tx, ty, dur=0.25)
        return t2

    # ================= COLD OPEN (hook) =================
    t = 0.0
    ep.set_theme(0, None)
    ep.music(0, 'Overworld', vol=0.5)
    ep.cam_set(0, 150, cy)
    ep.caption(0.0, 1.6, 'EVERY TIME MARIO JUMPS...', 'top')
    for i, th in enumerate(['SMW', 'NSMBU', 'YoshiIsland', 'SMB3']):
        tj = 0.35 + i * 0.62
        mario.jump(tj, h=36, dur=0.5)
        ep.switch(tj + 0.08, th, count=False)
    ep.caption(1.6, 3.6, '...THE GAME CHANGES!', 'top', color=X.YELLOW)
    t = 2.95
    mario.jump(t, h=36, dur=0.5)
    ep.switch(t + 0.08, 'WarioLand', count=False)
    ep.music_stop(t + 0.5)
    M['wario_tease'] = t
    ep.zoom_on(t + 0.6, 0, mario, z=2.4)
    ep.emote(mario, t + 0.75, t + 1.9, '?!'); ep.voice('Mario', t + 0.8, 'mamamia')
    ep.sfx(t + 0.75, 'NotCorrect')
    t += 2.0
    M['hook_end'] = t
    cards.logo_sting(ep, t, 2.6)
    ep.cam_set(t + 2.6, 192, cy)
    t += 2.6
    M['logo_end'] = t

    # ================= SCENE 1: THE MUSHROOM =================
    ep.set_theme(t, None)
    ep.music(t, 'Overworld', vol=0.5)
    ep.set_jumps(t, 0)
    ep.cam_set(t, 200, cy)
    luigi.show(t); luigi.at(t, 250, G0, 'Idle', -1)
    toad.show(t); toad.at(t, 278, G0, 'Idle', -1)
    mario.at(t, -20, G0, 'Idle', 1)
    blk = ep.block('qblock', 10, 8)
    blk.hide(0); blk.show(t)
    t = mario.walk(t, 168)                        # walks in under the ? block
    luigi.hop(t - 1.2, h=6)                       # "hi!"
    t += 0.3
    M['hit'] = t
    mario.jump(t, h=18, dur=0.36)
    ep.bump(blk, t + 0.17)
    mush = ep.item('mush', 'mystery', 168, 144, z=4, visible=False)
    mush.show(t + 0.2)
    ep.sfx(t + 0.2, 'ItemPop')
    t = mush.move(t + 0.2, 0.55, y=128)
    ep.caption(t, t + 2.0, 'THE MULTIVERSE MUSHROOM', 'top', color=X.YELLOW)
    ep.effect(t, 'star_hit', 160, 120, dur=0.15); ep.effect(t + 0.2, 'star_hit', 178, 116, dur=0.15)
    t = mush.move(t + 0.3, 0.22, x=186)           # slides off the block...
    t = mush.move(t, 0.25, x=196, y=G0, kind='in')
    ep.emote(luigi, t, t + 0.8, '!')
    luigi.walk(t + 0.1, 238, speed=60)
    t = mush.move(t, 0.6, x=228)                  # ...toward Luigi
    luigi.set_anim(t - 0.1, 'Crouch')
    t = mush.move(t + 0.05, 0.8, x=172)           # and turns right back to Mario
    ep.emote(luigi, t - 0.4, t + 1.2, '...')
    ep.sfx(t - 0.3, 'NotCorrect', vol=0.5)
    M['eat'] = t - 1.6
    mush.hide(t)
    ep.sfx(t, 'PowerUpWeird')
    mario.grow(t, 0.25, 1.0, 1.25, 'out'); mario.grow(t + 0.25, 0.25, 1.25, 0.9, 'inout'); mario.grow(t + 0.5, 0.3, 0.9, 1.0, 'back')
    ep.shake(t, 0.6, 3); ep.flash(t + 0.1, 0.25, (255, 120, 255))
    luigi.set_anim(t + 0.6, 'Idle')
    t += 1.2
    ep.emote(mario, t, t + 1.0, '?')
    ep.hud(t + 0.4)
    t += 1.3
    mario.set_anim(t - 0.3, 'LookUp')
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'SMB3')
    M['first_switch'] = t - 0.55
    ep.emote(mario, t + 0.1, t + 1.0, '!?')
    ep.zoom_on(t + 0.1, 0, mario, z=1.8, hold=0.9)
    ep.emote(toad, t + 0.5, t + 1.4, '!!')
    t += 1.5
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'SMW')
    ep.emote(mario, t + 0.1, t + 0.8, '!!')
    t += 0.9
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'NSMBU')
    # Luigi & Toad: not invited to HD
    t += 0.4
    ep.cam_move(t, 0.35, cx=262, z=2.0)
    ep.emote(luigi, t + 0.35, t + 1.9, '...')
    ep.sfx(t + 0.4, 'NotCorrect')
    ep.caption(t + 0.5, t + 2.6, 'LUIGI & TOAD WERE NOT INVITED TO HD', 'top', color=X.YELLOW)
    t = ep.cam_move(t + 2.0, 0.3, cx=205, z=1.0)
    M['hd_joke_end'] = t + 0.2
    t += 0.3
    t = luigi.jump(t, h=40, dur=0.55)            # Luigi tries it...
    ep.sfx(t + 0.05, 'NotCorrect')
    ep.emote(luigi, t + 0.1, t + 1.1, '?')
    ep.caption(t + 0.1, t + 2.2, "(ONLY MARIO'S JUMPS COUNT)", 'top')
    toad.hop(t + 0.3); toad.hop(t + 0.6)
    ep.emote(toad, t + 0.3, t + 1.4, 'HA HA')
    t += 2.3
    M['scene1_end'] = t

    # ================= SCENE 2: GARY THE GOOMBA =================
    t0 = t
    mario.walk(t, 420)
    ep.cam_move(t, 4.2, cx=440)
    luigi.walk(t + 0.6, 360, speed=50)
    toad.walk(t + 0.9, 330, speed=45)
    gary.show(t); gary.at(t, 640, G0, 'goomba', -1)
    t = gary.walk(t, 480, speed=38)
    gary.set_anim(t, ([0], 99))   # stands still
    t = max(t, t0 + 4.3)
    ep.emote(mario, t, t + 0.8, '!')
    ep.caption(t + 0.3, t + 1.8, 'THIS IS GARY.', 'upper', color=X.YELLOW)
    ep.caption(t + 1.8, t + 3.4, 'GARY IS ABOUT TO HAVE A BAD DAY.', 'upper', color=X.YELLOW)
    ep.zoom_on(t + 0.3, 0, gary, z=2.2, hold=1.4, dy=-8)
    t += 3.5
    M['gary_stomp'] = t - 0.3
    t = stomp(t, mario, gary, 512, theme_up='SMW', theme_bounce='NSMBU', combo=1)
    gary.set_anim(t, 'goomba'); gary.hop(t + 0.05, h=10)
    ep.emote(gary, t + 0.1, t + 1.3, '!!')
    mario.face(t, -1)
    ep.emote(mario, t + 0.4, t + 1.4, '?!')
    ep.caption(t + 0.4, t + 2.4, 'NEW GAME = NEW GOOMBA', 'top', color=X.YELLOW)
    t += 2.0
    t = stomp(t, mario, gary, 440, theme_up='YoshiIsland', theme_bounce='SMB3', combo=2)
    gary.set_anim(t, 'goomba'); gary.hop(t + 0.05, h=10)
    ep.emote(gary, t + 0.1, t + 1.4, '#@$%!')
    M['gary_revive_end'] = t + 1.5
    mario.face(t, 1)
    t += 1.6
    t = mario.walk(t, 470, speed=50)              # walks into Gary... ouch
    gary.at(t, 480)
    ep.sfx(t, 'PowerDown')
    for i in range(6):
        mario.fade(t + i * 0.12, 0.06, 1.0, 0.2); mario.fade(t + i * 0.12 + 0.06, 0.06, 0.2, 1.0)
    mario.set_form(t + 0.36, 'Small')
    mario.move(t, 0.3, x=452, kind='out')
    t += 0.9
    ep.emote(gary, t, t + 1.4, 'HA HA')
    gary.hop(t, h=6); gary.hop(t + 0.3, h=6)
    ep.emote(mario, t + 0.3, t + 1.5, '...')
    t += 1.6
    # Luigi's jumps don't change the game, so his stomp sticks
    luigi.walk(t, 410, speed=80)
    t = stomp(t + 0.7, luigi, gary, 500, combo=1, kill=True)
    luigi.set_anim(t, 'Idle')
    ep.emote(luigi, t + 0.1, t + 1.3, 'EZ')
    ep.caption(t + 0.2, t + 2.2, 'LUIGI: 1   MARIO: 0', 'top', color=X.GREEN)
    t += 2.4
    M['scene2_end'] = t

    # ================= SCENE 3: DON'T JUMP =================
    ep.sfx(t, 'Pause')
    ep.caption(t, t + 2.0, "NEW RULE: DON'T. JUMP.", 'center', color=X.RED, size=int(ep.out[1] * (0.05 if portrait else 0.085)))
    ep.hold(t, t + 2.0)
    ep.music_stop(t)
    ep.music(t + 2.0, 'Overworld', theme='SMB3', vol=0.5)
    t += 2.0
    mario.face(t, 1); luigi.face(t, 1)
    luigi.at(t, 420); toad.at(t, 396)           # behind Mario, not in his way
    tw = mario.walk(t, STEP_X - 8, speed=32)      # tip-toe to the step
    ep.follow(t, tw, mario, dx=40)
    luigi.walk(t + 0.5, STEP_X - 40, speed=32)
    toad.walk(t + 0.8, STEP_X - 64, speed=30)
    t = tw
    ep.cam_set(t, STEP_X + 32, cy)
    ep.emote(mario, t + 0.1, t + 1.3, '...')
    t += 1.4
    M['tiny_hop'] = t
    t = mario.jump(t, x=STEP_X + 10, y=G1, h=20, dur=0.35, sfx='JumpSmall')
    ep.switch(t - 0.3, 'SML2')
    ep.emote(mario, t + 0.1, t + 1.0, '!')
    mario.walk(t + 1.0, STEP_X + 46, speed=40)    # makes room on the step for the others
    ep.caption(t + 0.3, t + 2.2, 'WHERE DID THE COLORS GO', 'top')
    t += 2.3
    luigi.jump(t - 1.6, x=STEP_X + 24, y=G1, h=20, dur=0.4, sfx=None)
    toad.jump(t - 1.2, x=STEP_X + 4, y=G1, h=20, dur=0.4, sfx=None)
    edge = PIT[0] * 16 - 10
    tw = mario.walk(t, edge, speed=40)
    ep.follow(t, tw, mario, dx=40)
    luigi.walk(t + 0.3, edge - 26, speed=40)
    toad.walk(t + 0.5, edge - 62, speed=40)
    t = tw
    ep.cam_set(t, edge + 50, cy)
    ep.emote(mario, t + 0.2, t + 1.2, '?')
    t += 1.3
    ep.emote(luigi, t, t + 0.9, '!', fill=(255, 240, 120, 255))
    t += 1.0
    lx, _ = luigi.xy(t)
    t = luigi.walk(t, edge - 2, speed=50, end_anim='CarryIdle')
    ep.sfx(t, 'ItemStackStore')
    carry0 = t
    ep.allow_overlap(t - 0.6, t + 0.1)            # Luigi picks Mario up
    t += 0.4
    land = (PIT[1] + 1) * 16 + 24
    luigi.jump(t, x=land, y=G1, h=52, dur=0.85, sfx='JumpBig', land='CarryIdle')
    luigi.set_anim(t, 'CarryJump')
    ep.cam_move(t, 0.85, cx=land + 20)
    ep.caption(t + 0.2, t + 2.0, 'LOOPHOLE!', 'top', color=X.GREEN)
    t += 0.85
    t += 0.3
    mario.ride(carry0, t, luigi, dx=0, dy=-29)
    mario.at(t, land + 18, G1, 'Idle', 1)
    luigi.set_anim(t, 'Idle')
    mario.face(t + 0.3, -1); luigi.face(t + 0.3, -1)
    # Toad has nobody to carry him...
    pit_mid = (PIT[0] + PIT[1] + 1) * 8
    ep.cam_move(t, 0.4, cx=pit_mid + 30)
    t += 0.6
    M['toad_jump'] = t - 0.3
    ep.emote(toad, t, t + 0.8, '!')
    toad.jump(t + 0.5, x=pit_mid, y=G1 + 6, h=34, dur=0.5, land=None)
    t += 1.0
    toad.move(t, 0.8, y=G1 + 280, kind='in', anim='JumpDown')   # ...straight down the pit
    ep.music_stop(t)
    ep.sfx(t, 'Die'); ep.voice('Toad', t - 0.3, 'scream')
    ep.emote(mario, t + 0.2, t + 1.3, '!!')
    ep.emote(luigi, t + 0.3, t + 1.3, '!!')
    ep.caption(t + 0.6, t + 2.6, 'TOAD DID NOT MAKE IT', 'top', color=X.RED)
    ep.emote(luigi, t + 1.5, t + 2.6, '...')
    t += 2.8
    toad.at(t, land - 34, -80, 'JumpDown', 1)                    # extra life!
    toad.move(t, 0.45, y=G1, kind='in')
    toad.set_anim(t + 0.45, 'Idle')
    ep.sfx(t, '1UP')
    ep.effect(t + 0.45, 'oneup', land - 34, G1 - 36, dur=1.2)
    ep.music(t + 0.5, 'Overworld', theme='SML2', vol=0.5)
    ep.caption(t + 0.5, t + 2.4, 'TOAD HAD A 1-UP', 'top', color=X.GREEN)
    ep.sfx(t + 0.5, 'ClapLong', vol=0.6)
    ep.cam_move(t, 0.4, cx=land + 20)
    mario.face(t + 0.6, 1); luigi.face(t + 0.6, 1)
    t += 2.4
    M['toad_end'] = t
    M['celebrate'] = t - 0.3
    t = mario.jump(t, h=40, dur=0.5, sfx='JumpSmall')   # celebrates... with a jump
    ep.switch(t - 0.42, 'City', music='UnderGround')
    ep.emote(mario, t + 0.2, t + 1.6, '...')
    ep.zoom_on(t + 0.2, 0, mario, z=2.0, hold=2.0)
    ep.caption(t + 0.4, t + 2.6, 'MARIO HAS GONE CORPORATE', 'top', color=X.YELLOW)
    t += 2.8
    M['corporate_end'] = t

    # ================= SCENE 4: CHAOS =================
    base = land + 18
    ep.cam_set(t, base + 100, cy)
    ep.shake(t, 0.5, 4); ep.sfx(t, 'Cannon')
    gary.show(t); gary.flip_upside(t, False); gary.at(t, base + 260, G1, 'goomba', -1)
    g2 = ep.enemy('g2', 'goomba', base + 290, y=G1, face=-1, visible=False); g2.show(t)
    g3 = ep.enemy('g3', 'goomba', base + 320, y=G1, face=-1, visible=False); g3.show(t)
    kp = ep.enemy('kp', 'koopa', base + 350, y=G1, face=-1, visible=False); kp.show(t)
    for e, x in ((gary, base + 130), (g2, base + 160), (g3, base + 190), (kp, base + 230)):
        e.walk(t, x, speed=45)
    M['chaos'] = t + 1.2
    ep.emote(gary, t + 1.6, t + 3.0, 'REVENGE!')
    ep.emote(mario, t + 2.0, t + 3.0, '!!')
    t += 3.1
    # Toad throws Mario a normal mushroom
    sh = ep.item('shroom', 'mushroom', base - 30, G1 - 30, visible=False)
    sh.show(t); sh.at(t, *toad.xy(t))
    ep.emote(toad, t, t + 0.9, 'CATCH!')
    t = sh.move(t, 0.5, x=base, y=G1 - 8, arc=30)
    sh.hide(t)
    ep.sfx(t, 'PowerUp')
    for i in range(5):
        mario.set_form(t + i * 0.1, 'Big' if i % 2 == 0 else 'Small')
    mario.set_form(t + 0.5, 'Big')
    t += 0.8
    gx, _ = gary.xy(t)
    # the montage: every stomp and every bounce is a new game
    t = stomp(t, mario, gary, gx - 6, 'CandyArcade', None, combo=1, kill=True, ground=G1)
    ep.zoom_on(t, 0, mario, z=2.0, hold=1.2)
    ep.caption(t, t + 1.5, 'MARIO IS A... CAT??', 'top', color=X.YELLOW)
    t += 1.5
    t = stomp(t, mario, g2, base + 140, 'MarioInKA', None, combo=2, kill=True, ground=G1)
    lx, _ = luigi.xy(t)
    ep.cam_move(t, 0.2, cx=lx, z=2.0)
    ep.emote(luigi, t + 0.3, t + 1.6, '?!')
    ep.caption(t + 0.2, t + 2.0, 'LUIGI IS KIRBY NOW', 'top', color=X.YELLOW)
    t = ep.cam_move(t + 1.9, 0.2, cx=base + 120, z=1.0)
    t = stomp(t, mario, g3, base + 168, 'SMBS', None, combo=3, kill=True, ground=G1)
    ep.caption(t - 0.6, t + 1.0, 'MY EYES!!!', 'top', color=X.RED)
    ep.emote(toad, t - 0.4, t + 1.0, '!!!')
    t += 1.0
    t = mario.jump(t, h=36, dur=0.45)
    ep.switch(t - 0.4, 'SMB2')
    t += 0.1
    t = stomp(t, mario, kp, base + 205, 'NSMB', 'SMA4', combo=4, kill=True, ground=G1)
    t = mario.jump(t + 0.1, h=40, dur=0.45)
    ep.switch(t - 0.4, 'SMEW')
    ep.sfx(t, 'Combo5')
    t = mario.jump(t + 0.05, h=40, dur=0.45)
    ep.switch(t - 0.4, 'MarioArcade')
    ep.sfx(t, 'Combo6')
    t = mario.jump(t + 0.05, h=40, dur=0.45)
    ep.switch(t - 0.4, 'SMW')
    ep.sfx(t, 'Combo7')
    mx, _ = mario.xy(t)
    ep.effect(t, 'oneup', mx, G1 - 40, dur=1.0)
    ep.sfx(t + 0.1, '1UP')
    ep.caption(t, t + 1.4, 'COMBO x7!', 'top', color=X.GREEN)
    t += 1.5
    M['chaos_end'] = t

    # ================= SCENE 5: WARIO =================
    M['wario'] = t
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'WarioLand', music=None)
    ep.music_stop(t - 0.47)
    t += 0.6
    luigi.walk(t - 2.5, mx - 40, speed=60)
    toad.walk(t - 2.3, mx - 64, speed=60)
    ep.zoom_on(t, 0, mario, z=2.2, hold=1.4)
    ep.emote(mario, t + 0.1, t + 1.5, '?!')
    ep.sfx(t + 0.1, 'NotCorrect')
    t += 1.6
    ep.cam_move(t, 0.3, cx=mx - 30, z=1.4)
    ep.emote(luigi, t + 0.3, t + 1.8, '?!')
    ep.emote(toad, t + 0.5, t + 1.8, '?!')
    ep.caption(t + 0.3, t + 2.6, "WAIT... WE'RE ALL WARIO", 'top', color=X.YELLOW)
    t += 2.7
    ep.music(t, 'Overworld', theme='WarioLand', vol=0.55)
    ep.cam_move(t, 0.3, cx=mx, z=1.0)
    t += 0.8
    M['wario_end'] = t
    # panic jumping home
    for th in ['SMB2', 'SML2', 'NSMBU', 'CandyArcade', 'SMB3', None]:
        t = mario.jump(t, h=30, dur=0.42)
        ep.switch(t - 0.36, th)
        t += 0.05
    ep.emote(mario, t + 0.2, t + 1.4, 'PHEW')
    ep.sfx(t + 0.2, '1UP')
    ep.caption(t + 0.3, t + 2.3, 'HOME SWEET 8-BIT', 'top', color=X.YELLOW)
    t += 2.4
    M['home'] = t

    # ================= SCENE 6: GARY'S TURN =================
    gary.flip_upside(t, False); gary.show(t)
    gary.at(t, mx + 200, G1, 'goomba', -1)
    mush2 = ep.item('mush2', 'mystery', mx + 120, G1, visible=False); mush2.show(t)
    ep.cam_move(t, 0.6, cx=mx + 80)
    M['gary_mush'] = t
    t = gary.walk(t + 0.2, mx + 128, speed=40)
    mush2.hide(t)
    ep.sfx(t, 'PowerUpWeird')
    gary.grow(t, 0.4, 1.0, 1.6, 'back')
    ep.zoom_on(t + 0.2, 0, gary, z=2.4, dy=-14)
    ep.emote(gary, t + 0.6, t + 1.8, ':)')
    t += 2.0
    gary.jump(t, h=16, dur=0.35, sfx='JumpSmall')
    ep.glitch(t + 0.1, 0.6); ep.flash(t + 0.1, 0.4); ep.shake(t + 0.1, 0.6, 6)
    ep.set_theme(t + 0.15, 'SMBS')
    ep.music_stop(t + 0.15)
    ep.hold(t + 0.35, t + 3.4)
    cards.to_be_continued(ep, t + 0.35, 3.0)
    t += 3.4
    M['tbc_end'] = t
    ep.hud(t, False)
    ep.music(t, 'CharacterSelect', vol=0.45)
    # a calm group shot behind the (blurred) end screen
    ep.set_theme(t, 'SMB3')
    gx = mx + 60
    for a, dx in ((mario, -40), (luigi, -14), (toad, 12), (gary, 40)):
        a.at(t, gx + dx, G1, None, -1 if a is gary else 1)
    mario.set_anim(t, 'Idle'); luigi.set_anim(t, 'Idle'); toad.set_anim(t, 'Idle'); gary.set_anim(t, 'goomba')
    gary.grow(t, 0.01, 1.6, 1.0, 'linear')
    ep.cam_set(t, gx, cy, 1.0)
    cards.end_card(ep, t, 8.0, 'EVERY TIME A GOOMBA JUMPS, MARIO GETS WEIRDER', preview=os.path.join(OUT, 'ep02_thumb.png'))
    t += 8.0
    ep.length = t
    return ep, M


def short_segments(M):
    return [
        (0.0, M['hook_end'] - 0.2),
        (M['eat'], M['hd_joke_end']),
        (M['gary_stomp'], M['gary_revive_end']),
        (M['toad_jump'], M['toad_end'] - 1.0),
        (M['celebrate'], M['corporate_end']),
        (M['chaos'] + 1.5, M['chaos_end']),
        (M['wario'], M['wario_end']),
        (M['gary_mush'], M['tbc_end']),
    ]


def short_banner(img, tc, ts):
    W, H = img.size
    X.paste_center(img, X.label('EVERY TIME MARIO JUMPS\nTHE GAME CHANGES', int(W * 0.075), X.WHITE, 'impact', stroke=int(W * 0.007)),
                   W / 2, H * 0.09)


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    if mode in ('contact', 'main', 'thumb'):
        ep, M = build(False)
        print(f'main length {ep.length:.1f}s', {k: round(v, 2) for k, v in M.items()})
        if mode == 'contact':
            times = [i * 2.0 for i in range(int(ep.length / 2))]
            render.contact(ep, times, os.path.join(OUT, 'ep01_contact_main.png'), cols=6, w=320)
        elif mode == 'main':
            render.render(ep, os.path.join(OUT, 'ep01_main.mp4'))
        else:
            thumbnail(ep, M)
    if mode in ('contact_short', 'short'):
        ep, M = build(True)
        segs = short_segments(M)
        print(f'short length {sum(b - a for a, b in segs):.1f}s')
        if mode == 'contact_short':
            times = []
            for a, b in segs:
                times += [a + (b - a) * k / 3 for k in range(3)]
            ep.overlay(0, ep.length, lambda img, t, e: short_banner(img, t, t), z=99)
            render.contact(ep, times, os.path.join(OUT, 'ep01_contact_short.png'), cols=7, w=200)
        else:
            render.render_cut(ep, segs, os.path.join(OUT, 'ep01_short.mp4'), extra=short_banner)


def thumbnail(ep, M):
    from PIL import Image
    wario = ep.frame(M['wario_tease'] + 0.9)          # Mario has just turned into Wario (camera centred on him)
    W, H = wario.size
    img = ep.frame(M['logo_end'] + 1.0)                # left half: plain SMB1 Mario
    img.paste(wario.crop((W // 4, 0, W // 4 + W // 2, H)), (W // 2, 0))
    from PIL import ImageDraw
    ImageDraw.Draw(img).line([(W // 2, 0), (W // 2, H)], fill=(255, 255, 255, 255), width=10)
    X.paste_center(img, X.label('EVERY JUMP =\nNEW GAME', 150, X.YELLOW, 'impact', stroke=12), W / 2, H * 0.2)
    X.paste_center(img, X.label('?!', 260, X.RED, 'impact', stroke=14), W * 0.86, H * 0.55)
    img.convert('RGB').save(os.path.join(OUT, 'ep01_thumb.png'))


if __name__ == '__main__':
    main(sys.argv)
