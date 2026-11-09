"""Short 1 (Tue): EVERY COIN MAKES MARIO BIGGER — each coin he grabs grows him... until one coin too many pops him tiny.
Standalone, ~25 s, loops nicely (ends small, like it started)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X

G = 192
THEME = 'SMB3'


def build():
    lv = world.Level(60).ground(0, 59)
    ep = make('Every Coin Makes Mario BIGGER', ['EVERY COIN MAKES', 'MARIO BIGGER'], lv, THEME, hud_label='COINS', cx=75)
    mario = ep.char('mario', 'Mario', -14, form='Small')   # starts off-screen, walks in at frame one
    luigi = ep.char('luigi', 'Luigi', 330, face=-1)
    coin_x = [70, 100, 132, 166, 202, 250]
    coins = [ep.item(f'coin{i}', 'coin', x, G - 2) for i, x in enumerate(coin_x)]   # low enough for SMALL Mario to touch

    t = 0.0
    scale = 1.0
    ep.follow(t, 30, mario, dx=10)
    for i, (c, x) in enumerate(zip(coins, coin_x[:5])):
        mx, _ = mario.xy(t)
        reach = x - 5 * scale                      # his front overlaps the coin (he really touches it)
        t = mario.walk(t, reach, speed=45, end_anim='Idle')
        c.hide(t); ep.sfx(t, 'Coin'); ep.count(t)
        if i == 0:
            mario.set_form(t, 'Big'); ep.sfx(t, 'PowerUp', vol=0.5)
        else:
            mario.grow(t, 0.3, scale, scale + 0.45, 'back')
            scale += 0.45
            if scale > 2.0:
                ep.shake(t, 0.25, 3); ep.sfx(t + 0.05, 'HitGround', vol=0.6)
        t += 0.45
    # he's huge now: Luigi shows up and can't believe it
    luigi.walk(t - 2.0, coin_x[5] + 20, speed=60)   # in the shot, just past the last coin (out of Mario's way)
    ep.cam_move(t, 0.5, cx=mario.xy(t)[0] + 30, z=0.85)
    ep.emote(luigi, t + 0.5, t + 1.5, '!!!')      # once the camera has pulled back to show him
    ep.emote(mario, t + 0.4, t + 1.4, 'EZ')
    t += 1.6
    # the last coin: one too many
    t = mario.walk(t, coin_x[5] - 5 * scale, speed=35, end_anim='Idle')
    coins[5].hide(t); ep.sfx(t, 'Coin'); ep.count(t)
    mario.grow(t, 0.35, scale, scale + 0.6, 'out')
    ep.shake(t, 0.5, 6); ep.flash(t + 0.35, 0.25, (255, 255, 255), 0.6)
    ep.sfx(t + 0.35, 'PowerDown')
    mario.grow(t + 0.4, 0.2, scale + 0.6, 1.0, 'in')
    mario.set_form(t + 0.4, 'Small')
    ep.music_stop(t + 0.35)
    t += 0.9
    ep.caption(t, t + 2.4, 'ONE COIN TOO MANY', 'top', color=X.RED)
    ep.emote(mario, t + 0.3, t + 1.6, '...')
    ep.cam_move(t, 0.4, cx=mario.xy(t)[0] + 25, z=1.3)
    luigi.walk(t + 0.6, mario.xy(t)[0] + 34, speed=70)
    ep.emote(luigi, t + 1.5, t + 2.7, 'HA HA')
    luigi.hop(t + 1.5, 6); luigi.hop(t + 1.8, 6)
    t += 3.0
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's01_coin_bigger', sys.argv)
