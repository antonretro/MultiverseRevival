"""Short 4 (Thu, warms up Saturday's Ep 2): NEVER LET A GOOMBA EAT THIS — a Goomba eats a weird mushroom and every hop
does something to Mario: weird, tiny, giant... a coin, which Luigi pockets. Standalone, ~18 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X

G = 192
THEME = 'SMB3'


def build():
    lv = world.Level(30).ground(0, 29)
    ep = make('Never Let a Goomba Eat THIS', ['NEVER LET A GOOMBA', 'EAT THIS'], lv, THEME, cx=150, z=1.4)
    mario = ep.char('mario', 'Mario', 80)        # walks in from off-screen at frame one
    luigi = ep.char('luigi', 'Luigi', 76)
    goomba = ep.enemy('goomba', 'goomba', 240, face=-1)
    shroom = ep.item('shroom', 'mystery', 186, G)

    def hop(t, h=12):
        goomba.jump(t, h=h, dur=0.36, sfx='JumpSmall', land=None)
        ep.sfx(t + 0.17, 'MagicBlast', vol=0.6)
        ep.flash(t + 0.17, 0.15, (200, 120, 255), 0.2)
        return t + 0.17

    t = 0.0
    mario.walk(t, 122, speed=40)
    t = goomba.walk(t, 200, speed=40)
    ep.emote(mario, t - 0.4, t + 0.6, 'NO!!')
    mario.walk(t - 0.2, 150, speed=110)
    goomba.walk(t, 190, speed=40)
    shroom.hide(t + 0.25); ep.sfx(t + 0.25, 'PowerUpWeird')
    goomba.grow(t + 0.25, 0.3, 1.0, 1.4, 'out'); goomba.grow(t + 0.55, 0.3, 1.4, 1.0, 'inout')
    t += 1.2
    ep.emote(goomba, t, t + 1.0, ':)')
    t += 1.1
    w = hop(t); mario.set_form(w, 'Weird'); ep.sfx(w, 'PowerUpWeird', vol=0.5)
    t += 1.3
    w = hop(t); mario.set_form(w, 'Big'); mario.grow(w, 0.2, 1.0, 0.4, 'out'); ep.sfx(w, 'PowerDown', vol=0.5)
    t += 1.3
    w = hop(t); mario.grow(w, 0.4, 0.4, 2.6, 'back'); ep.sfx(w, 'PowerUpMega'); ep.shake(w, 0.4, 5)
    ep.allow(w, w + 1.6, 'overlap')            # giant Mario looming over the Goomba
    ep.emote(goomba, w + 0.5, w + 1.3, '!!!')
    t += 1.6
    w = hop(t, 18)
    mario.grow(w, 0.01, 2.6, 1.0); mario.become(w, 'item', species='coin'); ep.sfx(w, 'Coin')
    mario.move(w, 0.3, y=G - 6, kind='in')
    t = w + 1.0
    mx, _ = mario.xy(t)
    t = luigi.walk(t, mx - 4, speed=70)
    mario.hide(t); ep.sfx(t, 'Coin')
    ep.effect(t, 'coinpop', mx, G - 30, dur=0.4)
    ep.emote(luigi, t + 0.2, t + 1.4, ':D')
    t += 2.2
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's04_goomba_eats', sys.argv)
