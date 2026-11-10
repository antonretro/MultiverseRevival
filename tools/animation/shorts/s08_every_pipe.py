"""Short 8 (Thu): EVERY PIPE IS A DIFFERENT GAME - Mario dives into pipe after pipe; each one drops him into another game
style. The last one turns him into Wario. He goes back in to undo it... and comes out as a Goomba.
Format: "every time" gimmick (see SERIES.md). Mario only on screen (every style has him). Standalone, ~13 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X
from mvanim import cards

G = 192
PIPES = [3, 9, 15, 21, 27]                     # tile x of each 2-wide pipe (top row 10 = y 160)
STYLES = ['SMW', 'YoshiIsland', 'SML2', 'WarioLand']    # the game after each pipe


def build():
    lv = world.Level(36).ground(0, 35)
    for p in PIPES:
        lv.pipe(p, 10)
    ep = make('Every Pipe Is a Different Game', ['EVERY PIPE IS A', 'DIFFERENT GAME'], lv, 'SMB3', cx=40, z=1.5)
    mario = ep.char('mario', 'Mario', -8)

    def top(i):
        return PIPES[i] * 16 + 16

    def dive(t, i):
        """Hop onto pipe i and sink into it. Returns when he's gone."""
        t = mario.walk(t, top(i) - 26, speed=100)
        t = mario.jump(t, x=top(i), y=160, h=24, dur=0.4, sfx='JumpSmall')
        mario.set_anim(t + 0.1, 'Crouch')
        mario.move(t + 0.1, 0.4, y=188, kind='in')
        mario.grow(t + 0.1, 0.4, 1.0, 0.0, 'in')
        ep.sfx(t + 0.1, 'PipeEnter')
        ep.allow(t, t + 0.55, 'scenery', 'pose')
        return t + 0.5

    def pop(t, i):
        """Rise out of pipe i (in whatever he is now). Pipe travel = a quick fade, like the games."""
        cards.fade_cut(ep, t, half=0.12)
        mario.at(t, top(i), 188, 'Idle', 1)
        mario.grow(t, 0.4, 0.0, 1.0, 'out')
        mario.move(t, 0.4, y=160, kind='out')
        ep.sfx(t, 'PipeEnter')
        ep.allow(t - 0.05, t + 0.45, 'scenery', 'pose', 'floating')
        return t + 0.4

    t = dive(0, 0)
    for i, style in enumerate(STYLES):
        t += 0.1
        ep.switch(t, style, count=False)                 # a new game...
        t = pop(t, i + 1)
        if i == 0:
            ep.emote(mario, t, t + 0.6, '!')
        elif i == 1:
            ep.emote(mario, t, t + 0.6, 'COOL!')
        elif i == 2:
            ep.emote(mario, t, t + 0.7, '?')             # where did the colours go
        else:
            break                                        # WarioLand: he IS Wario now
        t = mario.jump(t + 0.25, x=top(i + 1) + 30, y=G, h=26, dur=0.45, sfx=None)   # hops down the far side
        t = dive(t, i + 2) if i + 2 < len(PIPES) else t
    ep.follow(0, t, mario, dx=14)                        # the camera rides with him pipe to pipe
    ep.cam_set(t, mario.xy(t)[0] + 14, None, 1.5)
    # he's Wario
    ep.zoom_on(t, 0.25, mario, z=2.3, hold=1.6, dy=-8)
    ep.emote(mario, t + 0.3, t + 1.3, '?!')              # (Mario in WarioLand talks like Wario)
    t += 1.8
    # back in to undo it...
    mario.set_anim(t, 'Crouch')
    mario.move(t, 0.4, y=188, kind='in'); mario.grow(t, 0.4, 1.0, 0.0, 'in')
    ep.sfx(t, 'PipeEnter'); ep.allow(t - 0.05, t + 0.45, 'scenery', 'pose')
    t += 0.6
    ep.switch(t, 'SMB3', count=False)
    mario.become(t, 'enemy', species='goomba')            # ...and out pops a Goomba
    mario.at(t, top(4), 188)
    mario.grow(t, 0.4, 0.0, 1.0, 'out'); mario.move(t, 0.4, y=160, kind='out')
    ep.sfx(t, 'PipeEnter'); ep.allow(t - 0.05, t + 0.45, 'scenery', 'pose', 'floating')
    t += 0.6
    ep.zoom_on(t, 0.2, mario, z=2.6, hold=2.0, dy=-4)
    ep.emote(mario, t + 0.2, t + 1.4, '...')
    ep.sfx(t + 0.3, 'NotCorrect')
    t += 2.2
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's08_every_pipe', sys.argv)
