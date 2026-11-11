"""Multiverse Mayhem, episode 5: "Mario Meets VERITY!"

Verity (Anthony's round yellow talking ball from Circle of Eggs, real voice clips) bounces into Mario's world:
  hook   - "Hello, I'm Verity!" ... Mario: ?!
  1      - Luigi: "A NEW POWER-UP?!"  Verity: "YES!"  Luigi grabs... Verity bounces off his head. "SO YOU'RE JUST A BALL?"
           "EXACTLY!"
  2      - Mario counts coins 1..5, Verity: "6 7!" - the counter jumps to 67.
  3      - Goombas attack; Verity sings; the Goombas dance and wander off.
  end    - everyone dances to Verity's theme song.
Format: "Mario meets ___" (see SERIES.md). Standalone.

    python -I episodes/ep05_verity.py contact | check | main | thumb
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from mvanim import core, world, render, cards, text as X, assets as A

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out')
TITLE = 'Mario Meets VERITY!'
G = 192
Z = 1.6
BASE = 'SMB3'
SONG = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'art', 'sfx', 'verity_song.mp3')
COINS = [262, 286, 310, 334, 358]


def build(portrait=False):
    view, out = ((150, 266), (1080, 1920)) if portrait else ((384, 216), (1920, 1080))
    ep = core.Episode(TITLE, view=view, out=out, level=world.Level(70).ground(0, 69))
    ep.hud_label = 'COINS'
    ep.hud_style = False
    M = {}
    mario = ep.char('mario', 'Mario', -30)
    luigi = ep.char('luigi', 'Luigi', -60, visible=False)
    toad = ep.char('toad', 'Toad', -84, visible=False)
    verity = ep.char('verity', 'Verity', 206, face=-1, visible=False, z=4)   # starts INSIDE his box
    from PIL import Image
    ART = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'art')
    box_img, box_open = Image.open(os.path.join(ART, 'VerityBox.png')), Image.open(os.path.join(ART, 'VerityBoxOpen.png'))
    vbox = core.Actor(ep, 'box', 'image', x=208, y=G, image=box_img, z=6)            # flat, like the 2D world
    coins = [ep.item(f'coin{i}', 'coin', x, G - 2, visible=False) for i, x in enumerate(COINS)]

    def clip_len(clip, take=0):
        from mvanim import render as R
        return R.duration(A.voices('Verity', clip)[take])

    # what each clip actually says, in order, with where each part starts (fraction of the clip). Rule: the bubble
    # shows the WHOLE spoken line, not just its start.
    LINES = {'hi': [("HELLO, I'M VERITY!", 0.0), ('ASK ME ANYTHING!', 0.45)]}

    def say(t, text, clip=None, take=0):
        """Verity talks: the talking face for the whole clip; bubbles cover the whole spoken line."""
        n = clip_len(clip, take) if clip else 1.0
        verity.set_anim(t, 'Talk'); verity.set_anim(t + n, 'Idle')
        if clip in LINES:
            ep.voice('Verity', t, clip, speaker=verity)
            parts = LINES[clip]
            for i, (words, f) in enumerate(parts):
                f1 = parts[i + 1][1] if i + 1 < len(parts) else 1.0
                ep.emote(verity, t + n * f, t + n * f1 + (0.2 if i == len(parts) - 1 else 0), words, silent=True)
        else:
            ep.emote(verity, t, t + max(1.0, n), text)
        return t + n

    def hop_to(a, t, x, h=10, step=18, dur=0.28):
        """Verity moves by hopping (a ball has no legs)."""
        x0 = a.xy(t)[0]
        d = 1 if x > x0 else -1
        while abs(x - x0) > 1:
            nx = x0 + d * min(step, abs(x - x0))
            t = a.jump(t, x=nx, h=h, dur=dur, sfx=None, land='Idle')
            x0 = nx
        return t

    # ---- COLD OPEN (hook) ---------------------------------------------------------------------------------------
    ep.set_theme(0, BASE)
    ep.music(0, 'Overworld', theme=BASE, vol=0.5)
    ep.hud(0, False)
    ep.cam_set(0, 190, None, Z)
    t = mario.walk(0, 150, speed=100)                 # a box... next to Mario
    ep.emote(mario, t + 0.1, t + 0.8, '?')
    t += 0.9
    t = mario.walk(t, 186, speed=60)
    mario.set_anim(t, 'Kick'); ep.sfx(t, 'MenuTak')    # he opens it
    mario.set_anim(t + 0.3, 'Idle')
    vbox.set_anim(t + 0.1, box_open); ep.sfx(t + 0.1, 'ItemPop')
    verity.show(t + 0.3); verity.at(t + 0.3, 208, G - 4, 'Idle', -1)
    verity.move(t + 0.3, 0.5, y=G - 14, kind='out')    # ...and Verity peeks out
    t += 1.0
    ep.emote(mario, t, t + 0.6, '!')
    out = verity.jump(t + 0.5, x=236, y=G, h=26, dur=0.5, sfx='JumpSmall')   # hops out of the box
    ep.allow(t, out, 'scenery', 'floating', 'pose')
    verity.face(out, -1)
    vbox.hide(out + 0.4); ep.effect(out + 0.4, 'puff', 208, G - 8, dur=0.3, log=False); ep.sfx(out + 0.4, 'ItemPop', vol=0.5)   # the box folds away
    mario.walk(out, 150, speed=80); mario.face(out + 0.5, 1)   # Mario backs off a bit
    t = out + 0.6
    M['hello'] = t
    end = say(t, "HELLO, I'M VERITY!", 'hi')
    ep.emote(mario, t + 1.2, t + 2.2, '!?')
    mario.hop(t + 1.2, 10)
    t = end + 0.3
    M['hook_end'] = t
    cards.logo_sting(ep, t, 2.6)
    t += 2.6
    M['logo_end'] = t

    # ---- SCENE 1: "A NEW POWER-UP?!" -------------------------------------------------------------------------
    luigi.show(t); toad.show(t)
    luigi.at(t, 40, G, 'Walk', 1); toad.at(t, 14, G, 'Walk', 1)
    tl = luigi.walk(t, 120, speed=100)
    toad.walk(t + 0.2, 96, speed=100)
    t = tl + 0.2
    ep.emote(luigi, t, t + 1.3, 'A NEW POWER-UP?!')
    t += 1.4
    t = say(t, 'YES!', 'yes') + 0.2
    # Luigi grabs for it... and the ball bounces right off his head
    vx = verity.xy(t)[0]
    tl = luigi.walk(t, vx - 22, speed=110)
    head = luigi.bounds(tl + 0.05, tight=True)[1]
    land = verity.jump(tl, x=vx - 22, y=head, h=26, dur=0.4, sfx='JumpSmall', land=None)
    verity.set_anim(land, 'Crouch')
    ep.sfx(land, 'Pressed'); ep.effect(land, 'star_hit', vx - 22, head + 2, dur=0.12); ep.score(land + 0.05, vx - 8, head - 6, 100)
    ep.allow_overlap(land - 0.1, land + 0.3)
    luigi.set_anim(land + 0.06, 'Crouch'); luigi.set_anim(land + 0.6, 'Idle')
    back = verity.jump(land, x=vx, y=G, h=22, dur=0.45, sfx=None)
    ep.emote(luigi, land + 0.2, land + 1.2, 'OW')
    lw = luigi.walk(land + 1.3, 122, speed=70); luigi.face(lw + 0.05, 1)   # backs off, rubbing his head
    t = back + 1.6
    ep.emote(toad, t, t + 1.5, "SO YOU'RE JUST A BALL?")
    t += 1.6
    t = say(t, 'EXACTLY!', 'exactly') + 0.6
    M['scene1_end'] = t

    # ---- SCENE 2: 6 7 ----------------------------------------------------------------------------------------------
    for c in coins:
        c.show(t)
    ep.hud(t)
    ep.cam_move(t, 0.6, cx=300)
    verity.face(t, 1)
    hop_to(verity, t, 240)
    luigi.walk(t + 0.6, 186, speed=100); toad.walk(t + 0.8, 210, speed=100)   # the others tag along
    t0 = t + 0.3
    x0 = mario.xy(t0)[0]
    t = mario.walk(t0, COINS[-1] - 6, speed=90)          # one smooth run through the row (no stop-start)
    for c, x in zip(coins, COINS):
        tc = t0 + (x - 6 - x0) / 90                       # the moment his front reaches that coin
        c.hide(tc); ep.sfx(tc, 'Coin'); ep.count(tc)
    t += 0.4
    ep.emote(mario, t, t + 0.8, ':)')
    t += 0.9
    verity.face(t, 1)
    M['six_seven'] = t
    end = say(t, '6 7!', 'sixseven')
    ep.count(end - 0.2, by=62)                       # the counter jumps to 67
    ep.flash(end - 0.2, 0.2, (255, 240, 120), 0.4); ep.shake(end - 0.2, 0.3, 3)
    mario.face(t + 0.3, -1)
    ep.emote(mario, end + 0.1, end + 1.0, '?!')
    ep.emote(toad, end + 0.6, end + 1.8, 'HA HA')
    toad.hop(end + 0.6, 8); toad.hop(end + 1.0, 8)
    t = end + 2.0
    M['scene2_end'] = t

    # ---- SCENE 3: the song -----------------------------------------------------------------------------------------
    goombas = [ep.enemy(f'g{i}', 'goomba', 470 + i * 26, face=-1, visible=False) for i in range(3)]
    for i, g in enumerate(goombas):
        g.show(t); g.walk(t, 382 + i * 19, speed=40)   # they stop fully in the shot (never half off the edge)
    ep.cam_move(t, 0.8, cx=306, z=1.4)                # wide enough for Luigi, Mario AND the Goombas
    t += 1.6
    ep.emote(mario, t, t + 0.8, '!!!')              # one reaction for the group (one bubble at a time)
    t += 1.0
    vt = hop_to(verity, t, 330)
    verity.face(vt, 1)
    t = vt + 0.2
    ep.focus(t - 0.3, [verity, mario] + goombas, dur=0.5)   # rule: frame who's interacting
    M['song'] = t
    n = clip_len('melody')
    ep.music_stop(t)
    verity.set_anim(t, 'Talk'); verity.set_anim(t + n, 'Happy')
    ep.voice('Verity', t, 'melody', speaker=verity)
    ep.emote(verity, t, t + n, '~ LA LA LA ~')
    for i, g in enumerate(goombas):                  # the Goombas stop... and start dancing
        for k in range(int((n - 1.5) / 0.5)):
            g.hop(t + 1.2 + k * 0.5 + i * 0.08, 7)
    ep.emote(goombas[1], t + 2.5, t + 3.5, ':)')
    t += n
    for i, g in enumerate(goombas):                  # ...and wander off happy
        g.face(t + 0.2, 1); g.walk(t + 0.2 + i * 0.1, 560, speed=60)
    ep.emote(mario, t + 0.4, t + 1.4, 'COOL!')
    t += 1.8
    M['song_end'] = t

    # ---- ending: everyone dances to Verity's theme ----
    ep.music(t, SONG, vol=0.6)
    ep.cam_move(t, 0.6, cx=290, z=1.8)
    verity.set_anim(t, 'Dance')
    for a in (mario, luigi, toad):
        for k in range(6):
            a.hop(t + 0.3 + k * 0.45, 8)
    t += 3.2
    M['dance_end'] = t
    # ...then Mario gets close. And his face changes. (the big, huge smile)
    vx = verity.xy(t)[0]
    tm = mario.walk(t, vx - 26, speed=60)
    mario.face(tm, 1)
    ep.music_stop(tm + 0.2)
    verity.face(tm, -1)
    verity.set_anim(tm + 0.4, 'Grin')
    M['grin'] = tm + 0.4
    ep.sfx(tm + 0.4, 'Freeze'); ep.shake(tm + 0.4, 0.3, 2)
    ep.zoom_on(tm + 0.4, 0.15, verity, z=3.2, hold=1.6, dy=-6)
    ep.emote(mario, tm + 2.3, tm + 3.1, 'RUN!!!')                 # he's the one up close
    t = tm + 2.6
    for a, d in ((mario, 0), (luigi, 0.1), (toad, 0.2)):       # RUN!
        a.face(t + d, -1); a.walk(t + d, a.xy(t)[0] - 260, speed=170)
    ep.allow(t + 0.6, t + 2.4, 'speaker_offscreen', 'offscreen_event', 'looks_away')
    t += 2.4
    ep.hud(t, False)
    cards.end_card(ep, t, 8.0)
    t += 8.0
    ep.length = t
    return ep, M


def thumbnail(ep, M):
    tt = M['grin'] + 0.3                                   # the creepy HUGE smile, Mario right next to him
    ep.hud(tt - 0.01, False)
    mx, vx = ep.actors[0].xy(tt)[0], [a for a in ep.actors if a.name == 'verity'][0].xy(tt)[0]
    ep.cam_set(tt - 0.005, (mx + vx) / 2, None, 3.0)
    img = ep.frame(tt, clean=True)
    W, H = img.size
    X.paste_center(img, X.title('MARIO MEETS VERITY', 130, X.GOLD), W * 0.5, H * 0.15)
    img.convert('RGB').save(os.path.join(OUT, 'ep05_thumb.png'))


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    ep, M = build(False)
    print(f'main length {ep.length:.1f}s', {k: round(v, 2) for k, v in M.items()})
    if mode == 'contact':
        render.contact(ep, [i * 2.0 for i in range(int(ep.length / 2))], os.path.join(OUT, 'ep05_contact_main.png'), cols=6, w=320)
    elif mode == 'main':
        render.render(ep, os.path.join(OUT, 'ep05_main.mp4'))
    elif mode == 'thumb':
        thumbnail(ep, M)
    elif mode == 'check':
        from mvanim import check
        check.report(ep)


if __name__ == '__main__':
    main(sys.argv)
