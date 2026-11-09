"""Short 3 (Tue): LUIGI FINALLY GETS A POWER-UP — he beats Mario to the ? block for once... and it's a poison mushroom.
Standalone, ~15 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X

G = 192
THEME = 'SMW'


def build():
    lv = world.Level(30).ground(0, 29)
    ep = make('Luigi FINALLY Gets a Power-Up', ['LUIGI FINALLY GETS', 'A POWER-UP'], lv, THEME, cx=140, z=1.3)
    blk = ep.block('qblock', 8, 8)              # x 128-144, bottom at y 144
    bx = 8 * 16 + 8
    luigi = ep.char('luigi', 'Luigi', 70, form='Small')
    mario = ep.char('mario', 'Mario', 230, face=-1)

    t = 0.0
    mario.walk(t, 168, speed=40)                # Mario goes for the block (both walk in from off-screen)...
    ep.emote(luigi, t + 0.9, t + 1.9, 'MY TURN!')
    t = luigi.walk(t + 0.5, bx, speed=110)      # ...Luigi sprints in first
    ep.emote(mario, t, t + 0.9, '!')
    t = luigi.jump(t + 0.1, h=34, dur=0.45, sfx='JumpSmall')
    hit = t - 0.25
    ep.bump(blk, hit)
    shroom = ep.item('poison', 'poison', bx, 144, z=4, visible=False)
    shroom.lock_theme(0, None)                  # the classic purple poison mushroom (SMW's sheet has another item there)
    shroom.show(hit + 0.05); ep.sfx(hit + 0.05, 'ItemPop')
    t = shroom.move(hit + 0.05, 0.5, y=128)
    ep.emote(luigi, t, t + 1.0, '!!')
    luigi.hop(t + 0.1, 6); luigi.hop(t + 0.4, 6)
    ep.caption(t, t + 1.6, 'FINALLY!!', 'bottom', color=X.GREEN)
    # it slides off the block and right into him
    t = shroom.move(t + 0.4, 0.2, x=bx - 18)
    t = shroom.move(t, 0.25, x=bx - 24, y=G, kind='in')
    lx, _ = luigi.xy(t)
    ep.allow(t, t + 0.6, 'overlap')
    t = shroom.move(t, 0.35, x=lx - 2)
    shroom.hide(t)
    ep.flash(t, 0.3, (190, 60, 220), 0.5)
    ep.sfx(t, 'PowerDown')
    ep.caption(t + 0.2, t + 2.2, 'IT WAS POISON', 'bottom', color=X.RED)
    luigi.knock(t + 0.4, dx=-20, sfx=None)       # the classic death hop off the screen
    ep.death(t + 0.4)
    t += 2.2
    ep.emote(mario, t, t + 1.4, '...')
    t += 1.2
    mario.walk(t, bx + 22, speed=40)            # Mario checks the block. It's empty.
    t += 1.6
    ep.emote(mario, t, t + 1.2, '?')
    t += 1.6
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's03_luigi_powerup', sys.argv)
