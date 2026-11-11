"""Short 6 (Thu): MARIO VS LUIGI - FIRST TO THE STAR. A race. Luigi's floaty super-jump puts him in the lead, he takes a
"shortcut" warp pipe... which drops him back at the START, while Mario grabs the star. Ends at the start pipe (loops).
Format: Mario VS Luigi (see SERIES.md). Standalone, ~13 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X
from mvanim import cards

G = 192
THEME = 'SMB3'
START_PIPE, OBST_PIPE, WARP_PIPE = 2, 13, 33          # tile x of each 2-wide pipe (top row 10 = y 160)
GAP = (24, 26)                                        # the pit, tiles
STAR_X = 50 * 16


def build():
    lv = world.Level(60).ground(0, 59).gap(*GAP)
    for px in (START_PIPE, OBST_PIPE, WARP_PIPE):
        lv.pipe(px, 10)
    ep = make('Mario VS Luigi: First to the Star', ['MARIO VS LUIGI', 'FIRST TO THE STAR'], lv, THEME, music='Athletic',
              cx=40, z=1.35)
    mario = ep.char('mario', 'Mario', -30)
    luigi = ep.char('luigi', 'Luigi', -62)
    star = ep.item('star', 'star', STAR_X, G)
    ep.allow_overlap(0, 6.0)                          # a race: they pass through each other's lane, like in the games

    def px(tile):
        return tile * 16

    # ---- Mario: steady and sensible ----
    t = mario.walk(0, px(START_PIPE) - 26, speed=120)
    t = mario.jump(t, x=px(START_PIPE) + 58, h=56, dur=0.6)                 # over the start pipe
    t = mario.walk(t, px(OBST_PIPE) - 26, speed=120)
    t = mario.jump(t, x=px(OBST_PIPE) + 58, h=56, dur=0.6)
    t = mario.walk(t, px(GAP[0]) - 28, speed=120)
    t = mario.jump(t, x=px(GAP[1] + 1) + 26, h=50, dur=0.7)                 # over the pit
    ep.emote(mario, t + 0.05, t + 0.8, '!')                                 # Luigi is ahead?!
    t = mario.walk(t, px(WARP_PIPE) - 26, speed=120)
    leap = t
    t = mario.jump(t, x=px(WARP_PIPE) + 64, h=74, dur=0.75)                # leapfrogs the pipe AND Luigi on it
    t_run = t
    t = mario.walk(t, STAR_X - 8, speed=120)
    win = t

    # ---- Luigi: the legendary floaty jump ----
    u = luigi.walk(0, px(START_PIPE) - 26, speed=125)
    u = luigi.jump(u, x=px(START_PIPE) + 58, h=56, dur=0.6)
    u = luigi.walk(u, px(OBST_PIPE) - 26, speed=125)
    ep.emote(luigi, u - 0.6, u, 'HEH')
    fly0 = u
    u = luigi.jump(u, x=px(GAP[1] + 1) + 40, h=92, dur=1.3, sfx='JumpBig')  # over the pipe, Mario AND the pit
    fly1 = u
    u = luigi.walk(u, px(WARP_PIPE) - 24, speed=125)
    u = luigi.jump(u, x=px(WARP_PIPE) + 16, y=160, h=24, dur=0.4, sfx='JumpSmall')   # onto the warp pipe
    luigi.face(u, 1)
    # (no ':)' here: Mario's line is still up - one bubble at a time; his HEH already says it)
    down = max(u + 1.0, leap + 0.55)                                        # after Mario has leapt over him
    luigi.set_anim(down, 'Crouch')
    luigi.move(down, 0.5, y=188, kind='in')
    luigi.grow(down, 0.5, 1.0, 0.0, 'in')
    ep.sfx(down, 'PipeEnter')
    luigi.hide(down + 0.5)
    ep.allow(down - 0.05, down + 0.55, 'scenery', 'pose')                  # going INTO the pipe on purpose

    # ---- camera: a race camera that frames BOTH racers (zooms out when they spread apart) ----
    def want(tt):
        mx = mario.xy(tt)[0]
        if luigi.visible(tt) and tt < down + 0.5:
            lx = luigi.xy(tt)[0]
            cx, spread = (mx + lx) / 2, abs(mx - lx)
        else:
            cx, spread = mx + 18, 0
        return cx, min(1.35, max(0.85, 150 / (spread + 75)))

    cx0, z0 = want(0.6)
    ep.cam_set(0, max(cx0, 56), None, z0)
    k, step = 0.6, 0.1
    while k < win + 2.0:
        cx, z = want(k + step)
        ep.cam_move(k, step, cx=max(cx, 56), z=z, kind='linear')
        k += step

    # ---- the win ----
    star.hide(win)
    ep.sfx(win, 'PowerUp'); ep.sfx(win + 0.1, 'ClapLong', vol=0.5)
    ep.flash(win, 0.25, (255, 240, 120), 0.5)
    ep.voice('Mario', win + 0.1, 'wahoo', speaker=mario)
    mario.hop(win + 0.2, 10); mario.hop(win + 0.6, 10)
    t = win + 2.0

    # ---- meanwhile, at the START... ----
    cards.fade_cut(ep, t, half=0.15)
    ep.cam_set(t, px(START_PIPE) + 30, None, 1.7)               # close on Luigi for the punchline
    lx = px(START_PIPE) + 16
    luigi.show(t + 0.2); luigi.at(t + 0.2, lx, 188, 'Idle', 1)
    luigi.grow(t + 0.2, 0.5, 0.0, 1.0, 'out')
    luigi.move(t + 0.2, 0.5, y=160, kind='out')
    ep.sfx(t + 0.2, 'PipeEnter')
    ep.allow(t + 0.15, t + 0.75, 'scenery', 'pose')
    t += 0.9
    ep.emote(luigi, t, t + 0.8, '?', silent=True)       # he just looks around - his line is the MAMA MIA
    luigi.face(t + 0.9, -1); luigi.face(t + 1.3, 1)                        # looks around... it's the START
    t += 1.6
    ep.emote(luigi, t, t + 1.6, 'MAMA MIA')
    t += 2.0
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's06_mario_vs_luigi', sys.argv)
