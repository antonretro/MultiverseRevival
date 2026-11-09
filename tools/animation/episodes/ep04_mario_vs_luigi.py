"""Multiverse Mayhem, episode 4: "Mario VS Luigi, But Every Round Is a DIFFERENT GAME!"

Best of 5 races to the star, each round in another game style, with a live scoreboard:
  1 SMB3        - Luigi's floaty super-jump clears the pipe AND the pit: Luigi wins.
  2 SMW         - Mario uses Luigi's head as a springboard ("100"): Mario wins.
  3 SML2        - Game Boy grey: photo finish, they can't tell who's who; no point.
  4 YoshiIsland - Luigi stops to stomp a Goomba and show off ("100", "EZ"); Mario runs past: Mario wins.
  5 WarioLand   - the final: in Wario Land Mario IS Wario... the scoreboard says WARIO WINS.
Format: Mario VS Luigi (see SERIES.md). Standalone.

    python -I episodes/ep04_mario_vs_luigi.py contact | main | thumb
"""
import os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from mvanim import core, world, render, cards, text as X

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out')
TITLE = 'Mario VS Luigi, But Every Round Is a DIFFERENT GAME!'
G = 192
Z = 1.6
ROUND_W = 640                                   # px per race course
STYLES = ['SMB3', 'SMW', 'SML2', 'YoshiIsland', 'WarioLand']
RED = ((255, 150, 130), (225, 35, 25), (60, 0, 0))
GREEN = ((170, 255, 150), (40, 170, 40), (0, 50, 0))


def base(r):
    return 120 + r * ROUND_W                    # start line of round r (0-based)


def make_level():
    lv = world.Level((base(5) + 200) // 16)
    lv.ground(0, lv.w - 1)
    for r in range(5):
        b = base(r) // 16
        lv.pipe(b + 8, 10)                      # a pipe to hurdle
        lv.gap(b + 18, b + 20)                  # a pit to leap
    return lv


def build(portrait=False):
    view, out = ((150, 266), (1920, 1080)) if portrait else ((384, 216), (1920, 1080))
    ep = core.Episode(TITLE, view=view, out=out, level=make_level())
    ep.hud_style = False
    M = {}
    mario = ep.char('mario', 'Mario', -40)
    luigi = ep.char('luigi', 'Luigi', -70)
    stars = [ep.item(f'star{r}', 'star', base(r) + 520, G, visible=False) for r in range(5)]
    score = [(0.0, 0, 0)]                       # (t, mario, luigi) - the live scoreboard

    def point(t, who):
        _, m, l = score[-1]
        score.append((t, m + (who == 'm'), l + (who == 'l')))
        ep.sfx(t, '1UP', vol=0.6)

    def board(img, t, e):
        if t < M.get('board_on', 1e9) or t >= M.get('board_off', 1e9):
            return
        m, l = [s for s in score if s[0] <= t][-1][1:]
        W, H = img.size
        wl = e.theme_at(t) == 'WarioLand'               # in Wario Land they ARE Wario and Waluigi
        a = X.title(f'{"WARIO" if wl else "MARIO"} {m}', int(H * 0.06), RED)
        b = X.title(f'{"WALUIGI" if wl else "LUIGI"} {l}', int(H * 0.06), GREEN)
        img.alpha_composite(a, (int(W * 0.02), int(H * 0.02)))
        img.alpha_composite(b, (W - b.size[0] - int(W * 0.02), int(H * 0.02)))
    ep.overlay(0, 1e6, board, z=70)

    # ---- helpers -------------------------------------------------------------------------------------------
    def over_pipe(a, t, b, h=56, dur=0.6, speed=120):
        p = b + 8 * 16
        t = a.walk(t, p - 26, speed=speed)
        return a.jump(t, x=p + 58, h=h, dur=dur)

    def over_pit(a, t, b, speed=120):
        x0, x1 = b + 18 * 16, b + 21 * 16
        t = a.walk(t, x0 - 28, speed=speed)
        return a.jump(t, x=x1 + 28, h=50, dur=0.7)

    def race_cam(t0, t1):
        """Frames both racers (zooms out as they spread apart), like a sports camera."""
        def want(tt):
            mx, lx = mario.xy(tt)[0], luigi.xy(tt)[0]
            return (mx + lx) / 2, min(Z, max(1.0, 384 / (abs(mx - lx) + 150)))
        k = t0
        cx, z = want(t0)
        ep.cam_set(t0, cx, None, z)
        while k < t1:
            cx, z = want(k + 0.1)
            ep.cam_move(k, 0.1, cx=cx, z=z, kind='linear')
            k += 0.1

    def start_round(t, r):
        """Fade to the next course, new game style, round card, countdown. Returns the GO time."""
        b = base(r)
        if r > 0:
            cards.fade_cut(ep, t, half=0.25)
        ep.switch(t, STYLES[r], count=False, flash=False, music='Athletic' if r < 4 else 'Boss')
        mario.show(t); luigi.show(t)
        mario.at(t, b - 20, G, 'Idle', 1); luigi.at(t, b - 46, G, 'Idle', 1)
        mario.become(t); mario.set_form(t, 'Big'); luigi.set_form(t, 'Big')
        stars[r].show(t)
        ep.cam_set(t, b + 10, None, Z)
        label = 'FINAL ROUND' if r == 4 else f'ROUND {r + 1}'
        ep.caption(t + 0.2, t + 1.4, label, 'center', color=X.YELLOW, size=int(ep.out[1] * 0.09))
        ep.sfx(t + 0.2, 'Pause')
        for i, n in enumerate(('3', '2', '1')):
            ep.caption(t + 1.5 + i * 0.4, t + 1.85 + i * 0.4, n, 'center', size=int(ep.out[1] * 0.1))
            ep.sfx(t + 1.5 + i * 0.4, 'MenuTak')
        go = t + 2.7
        ep.caption(go, go + 0.6, 'GO!', 'center', color=X.GREEN, size=int(ep.out[1] * 0.1))
        ep.sfx(go, 'CheckPoint')
        return go

    def grab(a, t, r, who):
        stars[r].hide(t)
        ep.sfx(t, 'PowerUp'); ep.flash(t, 0.2, (255, 240, 140), 0.4)
        if who:
            point(t + 0.2, who)

    # ---- COLD OPEN (hook) ------------------------------------------------------------------------------------
    t = 0.0
    ep.set_theme(0, 'SMB3')
    ep.music(0, 'Athletic', theme='SMB3', vol=0.5)
    b = base(0)
    mario.at(0, b - 90, G, 'Walk', 1); luigi.at(0, b - 115, G, 'Walk', 1)
    mario.walk(0, b + 60, speed=120); luigi.walk(0, b + 36, speed=120)
    ep.cam_set(0, b - 20, None, 1.3); ep.cam_move(0, 1.6, cx=b + 40)
    ep.caption(0.1, 1.7, 'MARIO VS LUIGI...', 'top')
    for i, th in enumerate(['SMW', 'SML2', 'YoshiIsland']):
        ep.switch(0.6 + i * 0.45, th, count=False)
    ep.caption(1.7, 3.4, '...BUT EVERY ROUND IS A DIFFERENT GAME!', 'top', color=X.YELLOW)
    ep.switch(1.95, 'WarioLand', count=False, music=None)
    ep.zoom_on(2.1, 0.2, mario, z=2.2, hold=1.2)
    ep.emote(mario, 2.3, 3.2, '?!')                      # (in Wario Land he IS Wario)
    t = 3.6
    M['hook_end'] = t
    mario.hide(t); luigi.hide(t)
    cards.logo_sting(ep, t, 2.6)
    t += 2.6
    M['logo_end'] = t

    # ---- ROUND 1 (SMB3): Luigi's floaty jump ----
    M['board_on'] = t
    go = start_round(t, 0)
    b = base(0)
    M['r1'] = go
    tm = over_pipe(mario, go, b)
    tm = over_pit(mario, tm, b)
    tl = luigi.walk(go, b + 8 * 16 - 26, speed=118)
    ep.emote(luigi, tl - 0.5, tl, 'HEH')
    tl = luigi.jump(tl, x=b + 21 * 16 + 60, h=96, dur=1.4, sfx='JumpBig')   # pipe + Mario + pit in one floaty jump
    tl = luigi.walk(tl, b + 512, speed=120)
    grab(luigi, tl, 0, 'l')
    mario.walk(tm, b + 470, speed=120)
    ep.emote(mario, tl + 0.3, tl + 1.3, '!?')
    ep.emote(luigi, tl + 0.4, tl + 1.6, 'EZ')
    luigi.hop(tl + 0.5, 8); luigi.hop(tl + 0.85, 8)
    race_cam(go, tl + 1.8)
    t = tl + 2.0
    M['r1_end'] = t

    # ---- ROUND 2 (SMW): Mario uses Luigi's head as a springboard ----
    go = start_round(t, 1)
    b = base(1)
    tl = over_pipe(luigi, go, b, speed=124)
    tm = over_pipe(mario, go + 0.25, b, speed=124)
    tl = luigi.walk(tl, b + 18 * 16 - 60, speed=110)          # Luigi slows down before the pit...
    luigi.set_anim(tl, 'Idle')
    ep.emote(luigi, tl, tl + 0.8, '...')
    head = luigi.bounds(tl + 0.6, tight=True)[1]
    lx = luigi.xy(tl + 0.6)[0]
    tm = mario.walk(tm, lx - 40, speed=124)
    tm = max(tm, tl + 0.3)
    ep.allow_overlap(go, tm)                                              # same lane: they pass through, like in the games
    hit = mario.jump(tm, x=lx, y=head, h=30, dur=0.45, land=None)      # ...Mario lands ON his head
    mario.set_anim(hit, 'Jump')
    ep.allow_overlap(hit - 0.1, hit + 0.3)
    ep.sfx(hit, 'Pressed'); ep.effect(hit, 'star_hit', lx, head + 2, dur=0.12); ep.score(hit + 0.05, lx + 14, head - 4, 100)
    luigi.set_anim(hit + 0.06, 'Crouch'); luigi.set_anim(hit + 0.45, 'Idle')   # squashed BY the landing
    ep.emote(luigi, hit + 0.2, hit + 1.0, 'OW')
    tm = mario.jump(hit, x=b + 21 * 16 + 70, y=G, h=70, dur=0.9, sfx='JumpBig')   # boosted clean over the pit
    tm = mario.walk(tm, b + 512, speed=124)
    grab(mario, tm, 1, 'm')
    ep.voice('Mario', tm + 0.1, 'wahoo', speaker=mario)
    mario.hop(tm + 0.3, 8)
    luigi.jump(hit + 1.2, x=b + 21 * 16 + 30, y=G, h=50, dur=0.7)    # Luigi limps after him
    race_cam(go, tm + 1.6)
    t = tm + 1.8
    M['r2_end'] = t

    # ---- ROUND 3 (SML2): grey Game Boy, photo finish ----
    go = start_round(t, 2)
    b = base(2)
    M['r3'] = go
    tm = over_pipe(mario, go, b, speed=120)
    tl = over_pipe(luigi, go, b, speed=128)
    tm = over_pit(mario, tm, b, speed=120)
    tl = over_pit(luigi, tl, b, speed=128)
    fin = max(mario.walk(tm, b + 508, speed=120), luigi.walk(tl, b + 516, speed=128))
    stars[2].hide(fin); ep.sfx(fin, 'PowerUp')
    ep.allow_overlap(fin - 0.5, fin + 4.0)
    ep.flash(fin, 0.15, (255, 255, 255), 0.9)
    ep.freeze.append((fin + 0.05, fin + 1.6))                              # photo finish
    ep.caption(fin + 0.1, fin + 1.6, 'PHOTO FINISH', 'top', color=X.WHITE)
    ep.sfx(fin + 0.1, 'Pause')
    t = fin + 1.6
    luigi.walk(t, luigi.xy(t)[0] + 26, speed=80)                            # steps apart to argue
    luigi.face(t + 0.4, -1); mario.face(t + 0.4, 1)
    ep.zoom_on(t, 0.2, mario, z=2.0, hold=2.6, dy=-8)
    ep.emote(mario, t + 0.2, t + 1.0, 'ME!')
    ep.emote(luigi, t + 0.6, t + 1.4, 'ME!')
    ep.emote(mario, t + 1.2, t + 2.0, 'ME!!')
    ep.emote(luigi, t + 1.6, t + 2.4, 'ME!!')
    ep.caption(t + 2.4, t + 3.8, 'NOBODY CAN TELL THEM APART', 'bottom', color=X.WHITE)
    race_cam(go, fin)
    t += 4.0
    M['r3_end'] = t

    # ---- ROUND 4 (Yoshi's Island): Luigi shows off ----
    go = start_round(t, 3)
    b = base(3)
    goomba = ep.enemy('goomba', 'goomba', b + 230, face=-1, visible=False)
    goomba.show(go)
    tl = over_pipe(luigi, go, b, speed=126)
    tm = over_pipe(mario, go + 0.3, b, speed=120)
    gx = goomba.xy(tl + 0.4)[0]
    tl = luigi.walk(tl, gx - 30, speed=126)
    top = goomba.bounds(tl + 0.5, tight=True)[1]
    stomp = luigi.jump(tl, x=gx, y=top + 10, h=34, dur=0.5)
    goomba.set_anim(stomp, 'goomba_flat'); goomba.hide(stomp + 0.4)
    ep.sfx(stomp, 'Pressed'); ep.score(stomp + 0.05, gx + 12, top - 8, 100)
    ep.allow_overlap(stomp - 0.1, stomp + 0.4)
    tl = luigi.jump(stomp, x=gx - 4, y=G, h=20, dur=0.35, sfx=None)
    luigi.face(tl, -1)                                                       # turns to the camera to show off...
    ep.emote(luigi, tl + 0.1, tl + 1.3, 'EZ')
    luigi.hop(tl + 0.3, 8); luigi.hop(tl + 0.7, 8); luigi.hop(tl + 1.1, 8)
    tm = mario.walk(tm, b + 18 * 16 - 28, speed=124)                         # ...while Mario runs right past
    ep.allow_overlap(tm - 1.0, tm)
    tm = mario.jump(tm, x=b + 21 * 16 + 28, h=50, dur=0.7)
    tm = mario.walk(tm, b + 512, speed=124)
    grab(mario, tm, 3, 'm')
    luigi.face(tm + 0.1, 1)
    ep.emote(luigi, tm + 0.3, tm + 1.4, '!!!')
    ep.voice('Mario', tm + 0.1, 'yahoo', speaker=mario)
    race_cam(go, tm + 1.6)
    t = tm + 1.8
    M['r4_end'] = t

    # ---- FINAL ROUND (Wario Land): Mario IS Wario here ----
    go = start_round(t, 4)
    b = base(4)
    M['r5'] = go
    ep.emote(mario, go - 1.0, go - 0.3, '?!')                                # Mario is Wario...
    ep.emote(luigi, go - 0.9, go - 0.2, '?!')                                # ...and Luigi is WALUIGI
    ep.caption(go + 0.6, go + 2.4, 'WARIO VS WALUIGI?!', 'top', color=X.YELLOW)
    tm = over_pipe(mario, go, b, speed=128)
    tl = over_pipe(luigi, go + 0.15, b, speed=124)
    tm = over_pit(mario, tm, b, speed=128)
    tl = over_pit(luigi, tl, b, speed=124)
    tm = mario.walk(tm, b + 512, speed=128)
    luigi.walk(tl, b + 470, speed=124)
    grab(mario, tm, 4, None)
    ep.hold(tm + 0.3, tm + 1.3)
    M['board_off'] = tm + 0.3
    ep.caption(tm + 0.3, tm + 2.6, 'WARIO WINS', 'top', color=X.YELLOW, size=int(ep.out[1] * 0.11))
    ep.sfx(tm + 0.3, 'ClapLong', vol=0.7)
    t = tm + 1.4
    ep.zoom_on(t, 0.2, mario, z=2.3, hold=3.0)
    mario.face(t, -1)
    ep.emote(mario, t + 1.2, t + 2.2, 'HA HA')                               # Wario's laugh: he doesn't mind
    ep.emote(luigi, t + 0.3, t + 1.3, '...')
    race_cam(go, tm + 1.4)
    t += 2.8
    M['r5_end'] = t

    # ---- end screen ----
    ep.music(t, 'CharacterSelect', vol=0.45)
    cards.end_card(ep, t, 8.0, 'A ROBLOX NOOB FELL INTO MARIO\'S WORLD', preview=os.path.join(OUT, 'ep03_thumb.png'))
    t += 8.0
    ep.length = t
    return ep, M


def thumbnail(ep, M):
    tt = M['r1'] + 2.6                                     # Luigi's floaty super-jump over Mario
    ep.cam_set(tt - 0.005, (ep.actors[0].xy(tt)[0] + ep.actors[1].xy(tt)[0]) / 2, None, 2.0)
    img = ep.frame(tt, clean=True)
    W, H = img.size
    X.paste_center(img, X.title('MARIO VS LUIGI', 150, X.GOLD), W * 0.5, H * 0.17)
    img.convert('RGB').save(os.path.join(OUT, 'ep04_thumb.png'))


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    ep, M = build(False)
    print(f'main length {ep.length:.1f}s', {k: round(v, 2) for k, v in M.items()})
    if mode == 'contact':
        render.contact(ep, [i * 2.0 for i in range(int(ep.length / 2))], os.path.join(OUT, 'ep04_contact_main.png'), cols=6, w=320)
    elif mode == 'main':
        render.render(ep, os.path.join(OUT, 'ep04_main.mp4'))
    elif mode == 'thumb':
        thumbnail(ep, M)
    elif mode == 'check':
        from mvanim import check
        check.report(ep)


if __name__ == '__main__':
    main(sys.argv)
