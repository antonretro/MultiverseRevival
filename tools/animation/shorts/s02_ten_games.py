"""Short 2 (Thu, warms up Saturday's Ep 1): MARIO IN 10 GAMES IN 10 SECONDS — every jump is a new game, the music
hard-cuts each time, and the tenth jump lands him as... Wario. Standalone, ~9.5 s.

LOOPS (Anthony's pick): after the "?!" one more jump snaps him back to plain SMB1 Mario (counter back to GAME 1) and
he runs off to the right, so the last frame (empty SMB1 screen, GAME 1) flows straight into the first (Mario running
in from the left). The opening music starts at the same offset the closing SMB1 music reaches, so the song carries
on across the seam."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X

G = 192
STYLES = ['SMB3', 'SMW', 'NSMBU', 'SML2', 'YoshiIsland', 'SMB2', 'MarioInKA', 'SMBS', 'WarioLand']   # SMB1 + 9 = 10 games
CX, Z = 120, 1.35
X_IN, X_OUT = 44, 210         # just off the left / right edge of the 133 px wide view (CX +- 66)
SPEED = 160


def build():
    lv = world.Level(30).ground(0, 29)
    ep = make('Mario in 10 Games in 10 Seconds', ['MARIO IN 10 GAMES', 'IN 10 SECONDS'], lv, None,
              hud_label='GAME', cx=CX, z=Z, music=None)
    ep.hud_style = True                         # the game's name pops up with every jump
    mario = ep.char('mario', 'Mario', X_IN)     # runs in from off-screen: the first jump comes within half a second
    # Loop seam: the counter and the game-name pill must NOT pop in at frame 0 (they're settled on the last frame),
    # so GAME 1 / SMB1 are set before the video starts instead of at t=0.
    ep.set_jumps(-1, 1)
    ep.theme_keys = [k for k in ep.theme_keys if k != (0, None)]
    t = mario.walk(0.0, 110, speed=SPEED, end_anim=None)
    for i, th in enumerate(STYLES):
        dur = 0.62 if i < len(STYLES) - 1 else 0.7
        mario.jump(t, h=34, dur=dur - 0.1)
        ep.switch(t + 0.08, th, music_vol=0.5)
        t += dur
    # the tenth game: Wario Land. Silence.
    ep.music_stop(t - 0.1)
    ep.cam_move(t, 0.15, cx=110, z=2.2, kind='out')
    ep.emote(mario, t + 0.2, t + 1.6, '?!')
    ep.sfx(t + 0.25, 'NotCorrect')
    t += 1.7
    # loop back: wide shot again, one more jump = plain SMB1 Mario, GAME 1, and off he runs to the right
    t = ep.cam_move(t, 0.3, cx=CX, z=Z)
    t += 0.1
    mario.jump(t, h=34, dur=0.52)
    back = t + 0.08
    ep.switch(back, None, count=False, music_vol=0.5)
    ep.set_jumps(back, 1)
    t = mario.walk(t + 0.6, X_OUT, speed=SPEED, end_anim=None)
    t += 0.05
    ep.length = t
    # the song at the seam: the opening picks up where the closing SMB1 music leaves off
    ep.music(0, 'Overworld', theme=None, vol=0.5, offset=t - back)
    return ep


if __name__ == '__main__':
    run(build(), 's02_ten_games', sys.argv)
