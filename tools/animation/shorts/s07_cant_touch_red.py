"""Short 7 (Tue): MARIO CAN'T TOUCH RED - a challenge. He dodges a red mushroom and a red Koopa like a pro... then looks
down at his own red shirt. Format: challenge (see SERIES.md). Standalone, ~11 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X

G = 192
THEME = 'SMB3'


def build():
    lv = world.Level(40).ground(0, 39)
    ep = make("Mario Can't Touch RED", ["MARIO CAN'T", 'TOUCH RED'], lv, THEME, cx=90, z=1.4)
    mario = ep.char('mario', 'Mario', -8)
    shroom = ep.item('shroom', 'mushroom', 190, G)
    koopa = ep.enemy('koopa', 'redkoopa', 230, face=-1)

    t = mario.walk(0, 70, speed=95)                      # runs in, all confident
    ep.follow(0, 99, mario, dx=12)
    # 1. a red mushroom slides at him
    shroom.move(0.3, 2.2, x=40)
    ep.emote(mario, t, t + 0.6, '!')
    jt = 0.3 + 2.2 * (190 - 82) / 150 - 0.3              # jump just before it reaches him
    t = mario.jump(jt, h=34, dur=0.55)
    ep.allow(jt, jt + 0.55, 'overlap', 'caption')
    t += 0.15
    # 2. a red Koopa walks at him
    tk = koopa.walk(0, 160, speed=30)
    t = mario.walk(t, 110, speed=95)
    t = max(t, 1.0)
    ep.emote(mario, t, t + 0.6, '!!')
    t = mario.jump(t + 0.5, x=180, h=46, dur=0.7)        # clean over the Koopa
    koopa.walk(t, 60, speed=30)
    ep.voice('Mario', t, 'yahoo', speaker=mario)
    mario.face(t + 0.1, -1)
    ep.emote(mario, t + 0.3, t + 1.3, 'EZ')
    mario.hop(t + 0.4, 6); mario.hop(t + 0.75, 6)
    t += 1.6
    # 3. ...then he looks at himself
    ep.zoom_on(t, 0.3, mario, z=2.4, hold=2.4, dy=-10)
    ep.emote(mario, t + 0.4, t + 1.3, '...')
    ep.caption(t + 0.9, t + 2.6, 'MARIO IS RED', 'bottom', color=X.RED)   # the reveal
    t += 1.5
    ep.emote(mario, t, t + 1.0, '!!!')
    ep.flash(t + 0.6, 0.3, (255, 40, 40), 0.6)
    mario.knock(t + 0.8, dx=0, sfx=None)                 # the classic death hop
    ep.allow(t + 0.8, t + 3.4, 'speaker_offscreen')      # his scream carries him off screen
    ep.death(t + 0.8)
    t += 3.4
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's07_cant_touch_red', sys.argv)
