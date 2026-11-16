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
    lv.put(30, 6, 'brick').put(31, 6, 'brick').put(32, 6, 'brick')    # high enough for tall Mario standing on a Goomba
    lv.put(70, 5, 'brick').put(71, 5, 'brick')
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
        if theme_up:                                  # switch first, so the jump is measured in the new game's size
            ep.switch(t + 0.05, theme_up)
        t1 = who.jump(t, x=tx, y=ty - top, h=40, dur=0.5)
        if target.species == 'goomba':
            target.set_anim(t1, 'goomba_flat')
        elif target.species == 'koopa':
            target.set_anim(t1, 'koopa_shell')
        target.at(t1)
        ep.sfx(t1, 'Pressed'); ep.sfx(t1 + 0.02, f'Combo{min(7, combo)}')
        ep.effect(t1, 'star_hit', tx, ty - 6, dur=0.12)
        ep.score(t1 + 0.05, tx, ty - 24, [100, 200, 400, 800, 1000, 2000, 4000, 8000][min(combo, 8) - 1])
        if theme_bounce:
            ep.switch(t1 + 0.05, theme_bounce)
        t2 = who.jump(t1, x=land_x, y=ground, h=26, dur=0.42, sfx=None)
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
    for i, th in enumerate(['SMW', 'NSMBU', 'YoshiIsland', 'SMB3']):
        tj = 0.35 + i * 0.62
        mario.jump(tj, h=36, dur=0.5)
        ep.switch(tj + 0.08, th, count=False)
    t = 2.95
    mario.jump(t, h=36, dur=0.5)
    ep.switch(t + 0.08, 'WarioLand', count=False)
    ep.music_stop(t + 0.5)
    M['wario_tease'] = t
    ep.zoom_on(t + 0.6, 0, mario, z=2.4)
    ep.emote(mario, t + 0.75, t + 1.9, 'WARIO?!')      # he IS Wario now: the bubble speaks in Wario's voice (once)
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
    t = mario.walk(t, 168, speed=110)             # runs in under the ? block
    luigi.hop(t - 0.8, h=6)                       # "hi!"
    t += 0.3
    M['hit'] = t
    mario.jump(t, h=18, dur=0.36)
    ep.bump(blk, t + 0.17)
    mush = ep.item('mush', 'mystery', 168, 144, z=4, visible=False)
    # Reveal from behind the top edge once the bouncing block is back in place.
    mush.show(t + 0.31)
    ep.sfx(t + 0.2, 'ItemPop')
    t = mush.move(t + 0.2, 0.55, y=128)
    ep.effect(t, 'star_hit', 160, 120, dur=0.15); ep.effect(t + 0.2, 'star_hit', 178, 116, dur=0.15)
    t = mush.move(t + 0.3, 0.22, x=186)           # slides off the block...
    t = mush.move(t, 0.25, x=200, y=G0, kind='in')
    ep.emote(luigi, t, t + 0.8, 'MINE!')          # Luigi wants it...
    luigi.walk(t + 0.1, 232, speed=60)
    M['eat'] = t - 1.6
    t = mario.walk(t + 0.1, 194, speed=90)        # ...but Mario steps out from under the block and grabs it first
    ep.emote(luigi, t, t + 1.4, '...')
    ep.sfx(t + 0.1, 'NotCorrect', vol=0.5)
    mush.hide(t)
    ep.sfx(t, 'PowerUpWeird')
    mario.grow(t, 0.25, 1.0, 1.25, 'out'); mario.grow(t + 0.25, 0.25, 1.25, 0.9, 'inout'); mario.grow(t + 0.5, 0.3, 0.9, 1.0, 'back')
    ep.shake(t, 0.6, 3); ep.flash(t + 0.1, 0.25, (255, 120, 255))
    t += 1.2
    ep.emote(mario, t, t + 1.0, 'I FEEL WEIRD')
    ep.hud(t + 0.4)
    t += 1.3
    mario.set_anim(t - 0.3, 'LookUp')
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'SMB3')
    M['first_switch'] = t - 0.55
    ep.emote(mario, t + 0.1, t + 1.0, 'WHERE AM I?!')
    ep.zoom_on(t + 0.1, 0, mario, z=1.8, hold=0.9)
    ep.emote(toad, t + 0.5, t + 1.4, 'WHOA!')
    t += 1.5
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'SMW')
    ep.emote(mario, t + 0.1, t + 0.8, 'AGAIN?!', voice=('Mario', 'ugh'))
    t += 0.9
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'YoshiIsland')            # only styles that have Luigi + Toad sprites while they're on screen
    ep.emote(mario, t + 0.1, t + 0.8, 'COOL!')
    t += 0.9
    M['hd_joke_end'] = t + 0.2
    t += 0.3
    t = luigi.jump(t, h=40, dur=0.55)            # Luigi tries it...
    ep.sfx(t + 0.05, 'NotCorrect')
    ep.emote(luigi, t + 0.1, t + 1.1, 'NOTHING?')
    toad.hop(t + 0.3); toad.hop(t + 0.6)
    ep.emote(toad, t + 0.3, t + 1.4, 'HA HA', voice=('Toad', 'wahoo'))
    t += 2.3
    M['scene1_end'] = t

    # ================= SCENE 2: GARY THE GOOMBA =================
    t0 = t
    mario.walk(t, 420, speed=100)                 # runs: long trips are runs, not slow walks
    ep.allow_overlap(t, t + 2.4)                  # Mario runs past Luigi and Toad (they share the lane, like in the games)
    ep.cam_move(t, 2.6, cx=440)
    luigi.walk(t + 0.4, 360, speed=90)
    toad.walk(t + 0.6, 330, speed=90)
    gary.show(t); gary.at(t, 600, G0, 'goomba', -1)
    t = gary.walk(t, 480, speed=40)
    gary.set_anim(t, ([0], 99))   # stands still
    t = max(t, t0 + 3.2)
    ep.emote(mario, t, t + 0.8, 'A GOOMBA!')
    ep.zoom_on(t + 0.3, 0, gary, z=2.2, hold=1.4, dy=-8)
    t += 3.5
    M['gary_stomp'] = t - 0.3
    t = stomp(t, mario, gary, 512, theme_up='SMW', theme_bounce='SMAS', combo=1)
    gary.set_anim(t, 'goomba'); gary.hop(t + 0.05, h=10)
    ep.emote(gary, t + 0.1, t + 1.3, "I'M FINE!")
    mario.face(t, -1)
    ep.emote(mario, t + 0.4, t + 1.4, "HE'S BACK?!", voice=('Mario', 'ooooh'))
    t += 3.4                                      # room for Mario's full 3.6 s 'ooooh' (Anthony: keep it whole, it's funny)
    t = stomp(t, mario, gary, 440, theme_up='YoshiIsland', theme_bounce='SMB3', combo=2)
    gary.set_anim(t, 'goomba'); gary.hop(t + 0.05, h=10)
    ep.emote(gary, t + 0.1, t + 1.4, '#@$%!', voice=('Goomba', 'huh'))   # angry grumble, not a happy 'yahoo'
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
    ep.emote(luigi, t + 0.1, t + 1.3, 'EZ')         # his EZ says it all (no score caption - Anthony)
    t += 2.4
    M['scene2_end'] = t

    # ================= SCENE 3: NO MORE JUMPING =================
    mario.face(t, -1)
    ep.emote(mario, t, t + 1.6, 'NO JUMPING!', voice=('Mario', 'mamamia'))          # he decides it himself (no announcement card)
    t += 1.8
    ep.music_stop(t - 0.25)
    cards.fade_cut(ep, t, half=0.25)
    ep.music(t, 'Overworld', theme='SMB3', vol=0.5)
    mario.face(t, 1); luigi.face(t, 1)
    mario.at(t, STEP_X - 90); luigi.at(t, STEP_X - 122); toad.at(t, STEP_X - 146)   # new shot near the step
    ep.cam_set(t, STEP_X - 50, cy)
    tw = mario.walk(t, STEP_X - 8, speed=36)      # tip-toe to the step
    ep.follow(t, tw, mario, dx=40)
    luigi.walk(t + 0.2, STEP_X - 40, speed=40)
    toad.walk(t + 0.3, STEP_X - 64, speed=40)
    t = tw
    ep.cam_set(t, STEP_X + 32)                     # hand-off from the follow (same spot: dx 40 from STEP_X - 8)
    ep.emote(mario, t + 0.1, t + 1.3, 'SHH...', silent=True)
    t += 1.4
    M['tiny_hop'] = t
    t = mario.jump(t, x=STEP_X + 10, y=G1, h=20, dur=0.35, sfx='JumpSmall')
    ep.switch(t - 0.3, 'SML2')
    ep.emote(mario, t + 0.1, t + 1.0, 'COLORS?!', voice=('Mario', 'wahoo'))          # before Luigi joins him on the step
    mario.walk(t + 1.0, STEP_X + 46, speed=70)    # makes room on the step for the others
    t += 2.3
    luigi.jump(t - 1.0, x=STEP_X + 24, y=G1, h=20, dur=0.4, sfx=None)   # after Mario's 'COLORS?!' line
    toad.jump(t - 1.2, x=STEP_X + 4, y=G1, h=20, dur=0.4, sfx=None)
    edge = PIT[0] * 16 - 10
    tw = mario.walk(t, edge, speed=60)
    ep.cam_move(t, 0.4, cx=mario.xy(t + 0.4)[0] + 40)          # ease into the follow (no snap)
    ep.follow(t + 0.4, tw, mario, dx=40)
    luigi.walk(t + 0.2, edge - 26, speed=60)
    toad.walk(t + 0.3, edge - 62, speed=60)
    t = tw
    ep.cam_set(t, edge + 50, cy)
    ep.emote(mario, t + 0.2, t + 1.2, 'UH OH', voice=('Mario', 'mamamia'))
    t += 1.3
    ep.emote(luigi, t, t + 0.9, 'IDEA!')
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
    ep.emote(luigi, t + 0.2, t + 1.4, 'LOOPHOLE!', voice=('Luigi', 'letsgo'))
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
    toad.jump(t + 0.5, x=pit_mid, y=G1 + 6, h=34, dur=0.5, land=None)
    t += 1.0
    toad.move(t, 0.8, y=G1 + 280, kind='in', anim='JumpDown')   # ...straight down the pit
    ep.death(t); ep.voice('Toad', t - 0.3, 'scream')    # SML2's own death jingle
    ep.emote(mario, t + 0.2, t + 1.3, 'TOAD!!')                 # one reaction, not two '!!'
    ep.emote(luigi, t + 1.5, t + 2.6, '...')
    t += 2.8
    toad.at(t, land + 44, -80, 'JumpDown', -1)                   # extra life! (lands on solid ground)
    toad.move(t, 0.45, y=G1, kind='in')
    toad.set_anim(t + 0.45, 'Idle')
    ep.sfx(t, '1UP')
    ep.effect(t + 0.45, 'oneup', land + 44, G1 - 36, dur=1.2)
    ep.music(t + 0.5, 'Overworld', theme='SML2', vol=0.5)
    ep.sfx(t + 0.5, 'ClapLong', vol=0.6)
    ep.cam_move(t, 0.4, cx=land + 20)
    mario.face(t + 0.6, 1); luigi.face(t + 0.6, 1)
    t += 2.4
    M['toad_end'] = t
    M['celebrate'] = t - 0.3
    mx0 = mario.xy(t)[0]
    t = mario.walk(t, mx0 + 230, speed=120)            # runs ahead on his own to celebrate...
    ep.follow(t - 1.9, t + 6.0, mario, dx=0)                   # stays with him to the scene's end
    t = mario.jump(t, h=40, dur=0.5, sfx='JumpSmall')   # ...with a jump
    ep.switch(t - 0.42, 'City', music='UnderGround')     # (alone: Toad has no City sprite)
    ep.emote(mario, t + 0.2, t + 1.6, '...')
    ep.zoom_on(t + 0.2, 0, mario, z=2.0, hold=2.0)
    t += 2.8
    t = mario.jump(t, h=40, dur=0.5)                    # jumps straight back out of it
    ep.switch(t - 0.42, 'SMB3')
    t = mario.walk(t + 0.2, mx0 + 52, speed=110)       # back in FRONT of Toad, not squeezed between him and Luigi (Anthony)
    M['corporate_end'] = t
    cards.fade_cut(ep, t + 0.25, half=0.25)                # scene change: cut through black
    t += 0.25

    # ================= SCENE 4: CHAOS =================
    base = land + 70                                 # Mario at the front, facing the Goombas
    ep.cam_set(t, base + 100, cy)
    ep.shake(t, 0.5, 4); ep.sfx(t, 'Cannon')
    # The cannon announces the Goombas entering from screen right.
    mario.face(t, 1); toad.face(t, 1)
    gary.show(t); gary.flip_upside(t, False); gary.at(t, base + 260, G1, 'goomba', -1)
    g2 = ep.enemy('g2', 'goomba', base + 290, y=G1, face=-1, visible=False); g2.show(t)
    g3 = ep.enemy('g3', 'goomba', base + 320, y=G1, face=-1, visible=False); g3.show(t)
    kp = ep.enemy('kp', 'koopa', base + 350, y=G1, face=-1, visible=False); kp.show(t)
    for e, x in ((gary, base + 130), (g2, base + 160), (g3, base + 190), (kp, base + 230)):
        e.walk(t, x, speed=45)
    M['chaos'] = t + 1.2
    ep.emote(gary, t + 1.6, t + 3.0, 'REVENGE!')
    ep.emote(mario, t + 2.0, t + 3.0, 'EEK!', voice=('Mario', 'ouch'))
    t += 3.1
    # Toad throws Mario a normal mushroom
    ep.emote(toad, t, t + 0.9, 'CATCH!', voice=('Toad', 'wahoo'))
    t = ep.last_bubble[0]                          # he throws AS he says it (the line can be queued later)
    sh = ep.item('shroom', 'mushroom', base - 30, G1 - 30, visible=False)
    sh.show(t); sh.at(t, *toad.xy(t))
    toad.face(t, 1)   # toss the mushroom forward to Mario
    mario.face(t, 1)
    t = sh.move(t, 0.5, x=base, y=G1 - 8, arc=30)
    sh.hide(t)
    ep.sfx(t, 'PowerUp')
    for i in range(5):
        mario.set_form(t + i * 0.1, 'Big' if i % 2 == 0 else 'Small')
    mario.set_form(t + 0.5, 'Big')
    t += 0.8
    gx, _ = gary.xy(t)
    # the montage: every stomp and every bounce is a new game
    toad.face(t + 0.4, 1)  # follow Mario once he leaps past Toad
    t = stomp(t, mario, gary, gx - 6, 'MarioArcade', None, combo=1, kill=True, ground=G1)
    ep.zoom_on(t, 0, mario, z=2.0, hold=1.2)
    t += 1.5
    t = stomp(t, mario, g2, base + 140, 'MarioInKA', None, combo=2, kill=True, ground=G1)
    ep.zoom_on(t, 0, mario, z=2.0, hold=0.8)
    t += 0.9
    lx, _ = luigi.xy(t)
    ep.cam_move(t, 0.2, cx=lx, z=2.0)
    luigi.face(t + 0.3, 1)  # Kirby reacts to Mario's jump off to the right
    ep.emote(luigi, t + 0.3, t + 1.6, 'POYO!', voice=('Kirby', 'poyo'))
    # The cutaway is Luigi's reaction to Mario. Toad keeps watching the jump.
    ep.allow(t + 0.3, t + 1.6, 'looks_away')
    t = ep.cam_move(t + 1.9, 0.2, cx=base + 120, z=1.0)
    t = stomp(t, mario, g3, base + 168, 'SMBS', None, combo=3, kill=True, ground=G1)
    toad.face(t - 0.4, 1)  # react to Mario's game switch
    ep.emote(toad, t - 0.4, t + 1.0, 'MY EYES!!!')
    t += 1.0
    t = mario.jump(t, h=36, dur=0.45)
    ep.switch(t - 0.4, 'SMB2')
    t += 0.1
    t = stomp(t, mario, kp, base + 205, 'SMEW', 'SMA4', combo=4, kill=True, ground=G1)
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
    ep.sfx(t + 0.1, '1UP')                         # the combo sounds + 1-UP show it: no 'COMBO x7!' caption
    t += 1.5
    M['chaos_end'] = t

    # ================= SCENE 5: WARIO =================
    M['wario'] = t
    t = mario.jump(t, h=40, dur=0.55)
    ep.switch(t - 0.47, 'WarioLand', music=None)
    ep.music_stop(t - 0.47)
    t += 0.6
    # Close in to see Mario while keeping Luigi to Toad's left.
    toad.walk(t - 2.5, mx - 40, speed=110)
    luigi.walk(t - 2.3, mx - 64, speed=110)
    ep.zoom_on(t, 0, mario, z=2.2, hold=1.4)
    ep.emote(mario, t + 0.1, t + 1.5, 'OH MY GOD!', voice=('Wario', 'huh'))
    ep.sfx(t + 0.1, 'NotCorrect')
    t += 1.6
    ep.cam_move(t, 0.3, cx=mx - 30, z=1.4)
    ep.emote(luigi, t + 0.3, t + 1.8, 'WAH?!', voice=('Waluigi', 'wah'))
    t += 2.7
    ep.music(t, 'Overworld', theme='WarioLand', vol=0.55)
    ep.cam_move(t, 0.3, cx=mx, z=1.0)
    t += 0.8
    M['wario_end'] = t
    # panic jumping home
    for th in ['SMB2', 'SML2', 'SMAS', 'MarioArcade', 'SMB3', None]:
        t = mario.jump(t, h=30, dur=0.42)
        ep.switch(t - 0.36, th)
        t += 0.05
    ep.emote(mario, t + 0.2, t + 1.4, 'PHEW')
    ep.sfx(t + 0.2, '1UP')
    ep.emote(mario, t + 0.3, t + 1.8, 'HOME SWEET 8-BIT!', voice=('Mario', 'herewego'))
    t += 2.4
    M['home'] = t

    # ================= SCENE 6: GARY'S TURN =================
    gary.flip_upside(t, False); gary.show(t)
    gary.at(t, mx + 200, G1, 'goomba', -1)
    # where the mushroom comes from (Anthony: "why is that mushroom there?"): Gary hops into a ? block like Mario
    # did in scene 1 - nothing happens to the world, then the weird mushroom gives HIS jumps the power.
    tx = int((mx + 120) // 16)
    bx = tx * 16 + 8
    blk2 = ep.block('qblock2', tx, 8)
    blk2.hide(0); blk2.show(t)
    ep.cam_move(t, 0.6, cx=mx + 80)
    M['gary_mush'] = t
    t = gary.walk(t + 0.2, bx, speed=40)
    gary.set_anim(t, ([0], 99))
    t += 0.4
    gary.jump(t, h=16, dur=0.36, sfx='JumpSmall')    # head just touches the block
    ep.bump(blk2, t + 0.18)
    mush2 = ep.item('mush2', 'mystery', bx, 144, z=4, visible=False)
    mush2.show(t + 0.34)                           # after the block's bounce settles: never peeks out underneath
    ep.sfx(t + 0.34, 'ItemPop')
    t = mush2.move(t + 0.34, 0.55, y=128)           # rises out of the block...
    t = mush2.move(t + 0.2, 0.22, x=bx - 18)        # ...slides off...
    t = mush2.move(t, 0.25, x=bx - 32, y=G1, kind='in')   # ...and lands in front of him
    gary.set_anim(t, 'goomba')
    t = gary.walk(t + 0.1, bx - 32, speed=40)       # he waddles over to it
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
    wario = ep.frame(M['wario_tease'] + 0.9, clean=True)          # Mario has just turned into Wario (camera centred on him)
    W, H = wario.size
    img = ep.frame(M['logo_end'] + 1.0, clean=True)                # left half: plain SMB1 Mario
    img.paste(wario.crop((W // 4, 0, W // 4 + W // 2, H)), (W // 2, 0))
    from PIL import ImageDraw
    ImageDraw.Draw(img).line([(W // 2, 0), (W // 2, H)], fill=(255, 255, 255, 255), width=10)
    X.paste_center(img, X.label('EVERY JUMP =\nNEW GAME', 150, X.YELLOW, 'impact', stroke=12), W / 2, H * 0.2)
    img.convert('RGB').save(os.path.join(OUT, 'ep01_thumb.png'))


if __name__ == '__main__':
    main(sys.argv)
