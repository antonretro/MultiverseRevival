"""Short 5: MARIO TRIES A ROBLOX OBBY — the noob floats over the kill bricks with Roblox physics; Mario touches them,
gets the Roblox OOF... and RESPAWNS on the spawn pad like a Roblox player. Twice. Then the noob just carries
him over. Our own Roblox-style world (art/themes/Roblox). Standalone, ~20 s."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from PIL import Image, ImageDraw
from common import make, run, world, X
from mvanim import core, cards

G = 192
SPAWN_X = 40
KILL0, KILL1 = 12, 16           # kill-brick tiles (x 192-271)


def spawn_pad():
    im = Image.new('RGBA', (30, 4), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 29, 3), fill=(120, 120, 128, 255), outline=(60, 60, 70, 255))
    d.rectangle((11, 1, 18, 2), fill=(80, 170, 255, 255))     # the little blue spawn mark
    return im


def build():
    lv = world.Level(50).ground(0, 49)
    for x in range(KILL0, KILL1 + 1):
        lv.put(x, 12, 6)                       # glowing red kill bricks in the floor
    lv.put(7, 8, 1).put(8, 8, 2).put(9, 8, 1)
    ep = make('Mario Tries a Roblox OBBY', ['MARIO TRIES A', 'ROBLOX OBBY'], lv, 'Roblox', music='Athletic', cx=75)
    pad = core.Actor(ep, 'spawnpad', 'image', x=SPAWN_X, y=G, image=spawn_pad(), z=3)
    noob = ep.char('noob', 'Noob', -30)
    ep.allow(0, 99, 'style_sprite')            # our own Roblox world: Mario visiting in his own look IS the joke
    mario = ep.char('mario', 'Mario', -60)
    mario.sound_theme = 'SMB'                  # the outsider keeps his own Mario sounds in Roblox
    noob.sound_theme = 'Roblox'
    land = (KILL1 + 1) * 16 + 30                # safe ground after the kill bricks

    def respawn(t):
        mario.flip_upside(t, False)
        mario.at(t, SPAWN_X, G, 'Idle', 1)
        ep.sfx(t, 'CheckPoint')
        for i in range(3):
            ep.effect(t + i * 0.07, 'star_hit', SPAWN_X - 8 + 8 * i, G - 30 + 6 * (i % 2), dur=0.15)
        cards.fade_cut(ep, t, half=0.12)        # respawn = a quick cut, like Roblox's own
        ep.cam_set(t, 75)

    # the noob shows how it's done (both walk in from off-screen at frame one)
    t = 0.0
    tn = noob.walk(t, KILL0 * 16 - 14, speed=100)
    mario.walk(t + 0.3, SPAWN_X + 30, speed=60)
    ep.follow(t, tn, noob, dx=-20)
    ep.cam_set(tn, noob.xy(tn)[0] - 20)                        # hand-off: the move starts where the follow ends
    tn = noob.jump(tn, x=land, h=58, dur=1.3, sfx='JumpBig')      # floaty Roblox physics
    ep.cam_move(tn - 1.3, 1.3, cx=land - 40)
    ep.emote(noob, tn + 0.1, tn + 1.0, 'ez')
    noob.face(tn + 0.2, -1)
    t = tn + 1.0
    # Mario tries
    ep.cam_move(t, 0.6, cx=KILL0 * 16 - 10)
    t = mario.walk(t, KILL0 * 16 - 12, speed=90)
    t = mario.jump(t, x=KILL0 * 16 + 30, h=34, dur=0.5)           # Mario physics: not far enough
    ep.allow(t - 0.1, t + 1.8, 'scenery')
    ep.death(t); mario.knock(t, dx=6, sfx=None)
    t += 1.8
    respawn(t)
    ep.emote(mario, t + 0.3, t + 1.3, '?!')
    t += 1.5
    # again, with a run-up
    ep.cam_move(t, 1.0, cx=KILL0 * 16 - 10)
    t = mario.walk(t, KILL0 * 16 - 12, speed=140)
    t = mario.jump(t, x=KILL0 * 16 + 52, h=40, dur=0.55)
    ep.allow(t - 0.1, t + 1.8, 'scenery')
    ep.death(t); mario.knock(t, dx=6, sfx=None)
    t += 1.8
    respawn(t)
    ep.emote(mario, t + 0.3, t + 1.4, '...')
    t += 1.5
    # the noob floats back and just carries him
    nb = SPAWN_X + 24
    noob.face(t, -1)
    ep.allow(t, t + 1.3, 'offscreen_event')   # he floats IN from off camera: an entrance, not a missed moment
    t = noob.jump(t, x=KILL0 * 16 - 16, h=58, dur=1.3, sfx='JumpBig')
    ep.cam_move(t - 1.3, 1.3, cx=nb + 20)
    t = noob.walk(t, nb, speed=90, end_anim='CarryIdle')
    ep.allow(t - 0.3, t + 4.0, 'overlap')
    mario.ride(t, t + 3.4, noob, dx=0, dy=-40)                     # (scripted after the noob's moves below)
    noob.set_anim(t, 'CarryIdle'); noob.face(t, 1)
    ep.sfx(t, 'ItemStackStore')
    t0 = t + 0.3
    t1 = noob.walk(t0, KILL0 * 16 - 16, speed=80, anim='CarryRun', end_anim='CarryIdle')
    ep.follow(t0, t1 + 1.3, noob, dx=10)
    t2 = noob.jump(t1, x=land, h=58, dur=1.3, sfx='JumpBig', land='CarryIdle')
    noob.set_anim(t1, 'CarryJump')
    # fix Mario's ride to the real carry end
    mario.attached[-1] = (t, t2 + 0.2, noob, 0, -40)
    mario.pos = [s for s in mario.pos if not (s[0] == t + 3.4 and s[1] == t + 3.4)]
    mario.at(t2 + 0.2, land + 32, G, 'Idle', 1)       # set down with a little room
    noob.set_anim(t2 + 0.2, 'Idle')
    ep.cam_set(t1 + 1.3, noob.xy(t1 + 1.3)[0] + 10)              # hand-off from the follow
    ep.cam_move(max(t2 + 0.2, t1 + 1.3), 0.3, cx=land + 5)
    ep.emote(mario, t2 + 0.4, t2 + 1.6, 'YAHOO!')
    mario.hop(t2 + 0.5, 8); ep.sfx(t2 + 0.6, 'Win', theme='Roblox')   # the old Roblox 'you win' sound
    t = t2 + 2.0
    ep.length = t
    return ep


if __name__ == '__main__':
    run(build(), 's05_roblox_obby', sys.argv)
