"""Short 1 (Tue): EVERY COIN MAKES MARIO BIGGER — each coin he grabs grows him... until one coin too many pops him tiny.
Standalone, ~25 s, loops nicely (ends small, like it started)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from common import make, run, world, X
from mvanim import assets as A

G = 192
THEME = 'SMB3'


def build():
    lv = world.Level(60).ground(0, 59)
    ep = make('Every Coin Makes Mario BIGGER', ['EVERY COIN MAKES', 'MARIO BIGGER'], lv, THEME, hud_label='COINS', cx=75)
    mario = ep.char('mario', 'Mario', -14, form='Small')   # starts off-screen, walks in at frame one
    luigi = ep.char('luigi', 'Luigi', 600, face=-1)   # waits off camera; walks IN toward Mario (on camera) later
    coin_x = [70, 104, 150, 208, 278, 360]          # spaced out: bigger Mario never covers the next coin early
    coins = [ep.item(f'coin{i}', 'coin', x, G - 2) for i, x in enumerate(coin_x)]   # low enough for SMALL Mario to touch

    t = 0.0
    scale = 1.0
    ep.follow(t, 30, mario, dx=10)
    for i, (c, x) in enumerate(zip(coins, coin_x[:5])):
        mx, _ = mario.xy(t)
        reach = x - 5 * scale                      # his front overlaps the coin (he really touches it)
        t = mario.walk(t, reach, speed=45, end_anim='Idle')
        c.hide(t); ep.sfx(t, 'Coin'); ep.count(t)
        mario.grow(t, 0.3, scale, scale + 1, 'back')       # Small Mario, whole sizes only (2x, 3x...): crisp at rest
        scale += 1
        ep.sfx(t, 'PowerUp', vol=0.5)
        if scale > 3:
            ep.shake(t, 0.25, 3); ep.sfx(t + 0.05, 'HitGround', vol=0.6)
        t += 0.45
    # he's huge now: Luigi shows up and can't believe it
    ep.cam_move(t, 0.5, cx=mario.xy(t)[0] + 30, z=0.85)
    ep.emote(mario, t + 0.4, t + 1.4, 'EZ')
    t += 1.6
    # the sixth coin: HUGE
    t = mario.walk(t, coin_x[5] - 5 * scale, speed=35, end_anim='Idle')
    coins[5].hide(t); ep.sfx(t, 'Coin'); ep.count(t)
    sizes = [2, 3, 4, 5, 6, 8]                         # his size after coins 1..6 (coin 6 = HUGE); whole sizes only
    mario.grow(t, 0.4, scale, sizes[-1], 'back')
    ep.shake(t, 0.6, 7); ep.sfx(t + 0.05, 'PowerUpMega'); ep.music_stop(t)
    ep.voice('Mario', t + 0.15, 'wahoo', speaker=mario)   # he LOVES being huge
    LX = coin_x[5] + 80                                # well back from giant Mario: room for a real leap
    # stop following Mario here (the follow would pin the camera on him), then pull back: HUGE Mario... and Luigi
    ep.cam_follow = [(a, min(b, t + 0.2), w, dx) for a, b, w, dx in ep.cam_follow]
    ep.cam_set(t + 0.2, mario.xy(t)[0] + 10, None, ep.camera(t + 0.19)[2])
    ep.cam_move(t + 0.2, 0.4, cx=(mario.xy(t)[0] + LX) / 2, z=0.75)
    arrive = luigi.walk(t + 0.2, LX, speed=120, end_anim='Idle')     # walks in from the right, facing Mario
    ep.emote(luigi, arrive + 0.1, arrive + 1.1, '!!!')
    t = arrive + 1.3
    # Luigi fixes it the Mario way: six stomps, one per coin
    mx, _ = mario.xy(t)
    lx, _ = luigi.xy(t)
    luigi.face(t, -1)
    ep.allow(t - 0.1, t + 6.0, 'overlap', 'bubble')
    ep.voice('Luigi', t, 'letsgo', speaker=luigi)

    def head(at):                                  # the REAL top of Mario's visible sprite at that moment
        return mario.bounds(at, tight=True)[1]

    # frame it so Luigi's highest bounce stays well below the counter and the title banner
    vh = ep.view[1] / 0.75
    top = head(t) - 40 - 34 - 0.34 * vh
    ep.cam_move(t, 0.4, cx=mx + 20, cy=top + vh / 2, z=0.75)
    # a real ground pound: spin at the top, then slam butt-first; the slam pose holds on contact
    gp = A.sheet('LuigiBig', THEME).anims['GroundPound'][0]
    POUND = (gp + [gp[-1]] * 40, 2)

    def pound_jump(start, **kw):
        end = luigi.jump(start, land=None, **kw)
        luigi.set_anim(start + kw['dur'] * 0.5 + 0.001, POUND)     # from the top of the arc down
        return end

    t = pound_jump(t, x=mx, y=head(t + 0.8), h=40, dur=0.8, sfx='JumpBig')   # a big leap from further back
    for k in range(6):
        # contact: Luigi's feet are on Mario's head and stay there for a beat
        ep.sfx(t, 'Pressed'); ep.sfx(t + 0.02, f'Combo{k + 1}'); ep.count(t, by=-1)
        ep.effect(t, 'star_hit', mx, head(t) + 4, dur=0.12)
        ep.score(t + 0.05, mx + 14, head(t) - 6, [100, 200, 400, 800, 1000, 2000][k])
        if k % 2 == 0:                             # every other stomp (the clip is longer than a bounce)
            ep.voice('Mario', t + 0.03, 'ouch', speaker=mario)
        off = t + 0.14
        if k < 5:
            mario.grow(off, 0.15, sizes[5 - k], sizes[4 - k], 'out')
            t = pound_jump(off, x=mx, y=head(off + 0.42), h=22, dur=0.42, sfx=None)
        else:                                      # last stomp: back to tiny Small Mario
            mario.grow(off, 0.15, sizes[0], 1, 'out'); ep.sfx(off + 0.05, 'PowerDown')   # back to normal Small Mario
            t = luigi.jump(off, x=mx + 26, y=G, h=26, dur=0.5, sfx=None)
    luigi.face(t, -1)
    ep.cam_move(t, 0.4, cx=mx + 14, z=1.4)
    ep.music(t + 0.3, 'Overworld', theme=THEME, vol=0.5)
    # tiny again: Mario's bubble lasts exactly as long as his line (emote stretches it to the clip), THEN Luigi laughs
    m_end = ep.emote(mario, t + 0.3, t + 0.8, 'MAMA MIA')
    l0 = m_end + 0.15
    l_end = ep.emote(luigi, l0, l0 + 2.9, 'HA HA')   # the bubble stays for his whole laugh
    luigi.hop(l0, 6); luigi.hop(l0 + 0.3, 6); luigi.hop(l0 + 0.6, 6)
    t = l_end + 0.3                                # his laugh finishes before the end
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's01_coin_bigger', sys.argv)
