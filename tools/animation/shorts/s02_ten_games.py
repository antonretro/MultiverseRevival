"""Short 2 (Thu, warms up Saturday's Ep 1): MARIO IN 10 GAMES IN 10 SECONDS — every jump is a new game, the music
hard-cuts each time, and the tenth jump lands him as... Wario. Standalone, ~16 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X

G = 192
STYLES = ['SMB3', 'SMW', 'NSMBU', 'SML2', 'YoshiIsland', 'SMB2', 'MarioInKA', 'SMBS', 'WarioLand']   # SMB1 + 9 = 10 games


def build():
    lv = world.Level(30).ground(0, 29)
    ep = make('Mario in 10 Games in 10 Seconds', ['MARIO IN 10 GAMES', 'IN 10 SECONDS'], lv, None,
              hud_label='GAME', cx=120, z=1.35)
    ep.hud_style = True                         # the game's name pops up with every jump
    mario = ep.char('mario', 'Mario', 40)       # runs in from off-screen
    ep.set_jumps(0, 1)
    t = mario.walk(0.0, 120, speed=140, end_anim=None)
    for i, th in enumerate(STYLES):
        dur = 0.62 if i < len(STYLES) - 1 else 0.7
        mario.jump(t, h=34, dur=dur - 0.1)
        ep.switch(t + 0.08, th, music_vol=0.5)
        t += dur
    # the tenth game: Wario Land. Silence.
    ep.music_stop(t - 0.1)
    ep.cam_move(t, 0.15, cx=120, z=2.2, kind='out')
    ep.emote(mario, t + 0.2, t + 1.6, '?!')
    ep.sfx(t + 0.25, 'NotCorrect')
    ep.caption(t + 0.5, t + 2.6, 'WAIT... WHO IS THIS', 'top', color=X.RED)
    t += 2.8
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's02_ten_games', sys.argv)
