"""Multiverse Mayhem, episode 3: "A Roblox NOOB Fell Into Mario's World!"  (Super Mario World / SNES style)

Order: [Multiverse Mayhem intro] -> [swirl + pixelate-in (mvanim/transitions.py portal_swirl)] and the noob falls out of the
portal into Mario's world, T-posing, and lands with an OOF. Mario asks how he got here: "Well..." -> a quick FLASHBACK of the
real Roblox Studio footage (graded, wavy dissolve, SMW music) of him walking into a portal. He never changes style (he's not
from here), says OOF and respawns, jumps with floaty Roblox physics, can't use Mario items ("ERROR: ITEM NOT SUPPORTED"), wins a dance battle and
scares Bowser off with a T-pose. Then a portal opens... and pulls MARIO into Roblox (hook for episode 4).

    python -I episodes/ep03_noob.py contact | contact_short | main | short | thumb
"""
import math, os, sys
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..'))
from PIL import Image, ImageDraw
from mvanim import core, world, render, cards, roblox, transitions, text as X, assets as A

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out')
TITLE = "A Roblox NOOB Fell Into Mario's World!"
G = 192
BASE = 'SMW'
Z = 1.6
# Anthony (Dec 9): no cold open. The Roblox Studio footage is a quick FLASHBACK instead, under Mario music (not the
# custom piano score): Mario asks how he got here, the noob says "Well...", and we see him walk into the portal.
ROBLOX_CLIP = os.environ.get('MM_ROBLOX_CLIP', 'E:/mvr_c/roblox-coldopen/coldopen_v2.mp4')   # silent picture-only cut
FLASHBACK_CUTS = [(9.5, 10.8), (16.9, 18.5), (21.8, 23.3), (27.0, 29.3)]   # alone -> portal blooms -> walks up -> pulled in
FLASHBACK_XF = 0.25                                                       # soft crossfades between the shots
FLASHBACK_LEN = sum(b - a for a, b in FLASHBACK_CUTS) - FLASHBACK_XF * (len(FLASHBACK_CUTS) - 1)
WAVE_IN, WAVE_OUT = 0.5, 0.45                                             # the classic wavy dissolve in and out


def flashback_clip():
    """Cut + grade the Roblox Studio footage into a short flashback clip (cached in out/): faded, warm, vignetted."""
    import subprocess
    dst = os.path.join(OUT, 'ep03_flashback.mp4')
    if os.path.exists(dst) and os.path.getmtime(dst) >= os.path.getmtime(ROBLOX_CLIP):
        return dst
    parts, chain, off, last = [], [], 0.0, '[v0]'
    for i, (a, b) in enumerate(FLASHBACK_CUTS):
        parts.append(f'[0:v]trim={a}:{b},setpts=PTS-STARTPTS,fps=30[v{i}]')
    for i, (a, b) in enumerate(FLASHBACK_CUTS[:-1]):
        off += (b - a) - FLASHBACK_XF
        chain.append(f'{last}[v{i + 1}]xfade=transition=fade:duration={FLASHBACK_XF}:offset={off:.3f}[x{i}]')
        last = f'[x{i}]'
    grade = (f'{last}eq=saturation=0.45:contrast=0.95:brightness=0.03,'
             'colorbalance=rs=0.10:gs=0.04:bs=-0.10:rm=0.06:bm=-0.06,vignette=angle=PI/4,format=yuv420p[out]')
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', ROBLOX_CLIP, '-filter_complex', ';'.join(parts + chain + [grade]),
                    '-map', '[out]', '-an', '-c:v', 'libx264', '-crf', '14', '-preset', 'medium', dst], check=True)
    return dst


def flashback(ep, t0, music_resume):
    """Wavy dissolve out of the scene -> the Roblox footage (graded as a memory) -> wavy dissolve back. The world
    waits underneath. Returns the time the scene is back."""
    import numpy as np
    clip = flashback_clip()
    c0 = t0 + WAVE_IN                       # the footage starts
    c1 = c0 + FLASHBACK_LEN                 # ...and ends (on the full-screen portal colour)
    t1 = c1 + WAVE_OUT                      # back in the scene
    W, H = ep.out
    s = min(W / 1920, H / 1080)             # fit (letterboxed) in either format
    fw, fh = int(1920 * s) // 2 * 2, int(1080 * s) // 2 * 2
    rd = transitions._ClipReader(clip, (fw, fh), 30)
    last = [None]

    def wave(img, amp, phase):
        if amp < 0.5:
            return img
        a = np.asarray(img).copy()
        band = 6
        for y in range(0, a.shape[0], band):
            dx = int(round(amp * math.sin(y / a.shape[0] * math.pi * 6 + phase)))
            if dx:
                a[y:y + band] = np.roll(a[y:y + band], dx, axis=1)
        return Image.fromarray(a, img.mode)

    def fn(img, t, e):
        if c0 <= t < c1:                                   # the memory
            fr = rd.frame(int(round((t - c0) * 30 + 1e-6)))
            fr = fr if fr is not None else last[0]
            if fr is not None:
                last[0] = fr
                img.paste((0, 0, 0, 255), (0, 0, W, H))
                img.paste(fr.convert('RGBA'), ((W - fw) // 2, (H - fh) // 2))
        if t < c0:                                         # dissolving out of the scene
            u = (t - t0) / WAVE_IN
            amp, white = 40 * s * u, 0.85 * u
        elif t < c0 + 0.4:                                 # settling into the memory
            u = (t - c0) / 0.4
            amp, white = 40 * s * (1 - u), 0.85 * (1 - u)
        elif t < c1 - 0.35:
            amp, white = 0, 0
        elif t < c1:                                       # the memory dissolves
            u = (t - (c1 - 0.35)) / 0.35
            amp, white = 40 * s * u, 0.85 * u
        else:                                              # back in the scene
            u = (t - c1) / WAVE_OUT
            amp, white = 40 * s * (1 - u), 0.85 * (1 - u)
        out = wave(img, amp, t * 9)
        if white > 0.01:
            out = Image.blend(out, Image.new(out.mode, out.size, (255, 250, 235, 255)), white)
        if out is not img:
            img.paste(out, (0, 0))

    ep.overlay(t0, t1, fn, z=96)
    ep.hold(t0, t1)                                        # the scene waits while he remembers
    ep.hud(t0 + WAVE_IN, False); ep.hud(c1, True)
    ep.allow(t0, t1)                                       # the scene is under the footage: nothing to check there
    ep.music(t0, 'Underwater', theme=BASE, vol=0.5)        # SMW's dreamy waltz under the memory (Mario music, not the piano)
    ep.sfx(t0, 'Vine', vol=0.45)                           # the wavy "remembering" rise
    def shot(i):                                           # when shot i starts in the episode
        return c0 + sum(b - a - FLASHBACK_XF for a, b in FLASHBACK_CUTS[:i])
    ep.sfx(shot(1) + (17.0 - FLASHBACK_CUTS[1][0]), 'MagicBlast', vol=0.5)   # the portal blooms (source 17.0 s)
    ep.sfx(shot(3) + (27.1 - FLASHBACK_CUTS[3][0]), 'CircleOut', vol=0.6)    # yanked in (27.1 s)
    ep.sfx(shot(3) + (28.35 - FLASHBACK_CUTS[3][0]), 'PipeEnter', vol=0.7)   # swallowed (28.35 s)
    ep.music(t1, 'Overworld', theme=BASE, vol=0.5, offset=music_resume)     # the scene's music picks up where it was
    return t1


def make_level():
    lv = world.Level(140)
    lv.ground(0, 139)
    lv.put(4, 8, 'brick').put(5, 8, 'question').put(6, 8, 'brick')   # away from where people talk
    for x in range(30, 34):
        lv.put(x, 5, 'brick')          # the high ledge only Roblox physics can reach
    lv.put(60, 8, 'question').put(61, 8, 'question')
    return lv


def portal_image():
    im = Image.new('RGBA', (28, 40), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    for i, c in enumerate([(30, 10, 60), (120, 40, 220), (200, 90, 255), (120, 220, 255), (255, 255, 255)]):
        d.ellipse((i * 2, i * 3, 27 - i * 2, 39 - i * 3), fill=c + (255,))
    d.ellipse((10, 14, 17, 25), fill=(20, 0, 40, 255))
    return im


def build(portrait=False):
    view, out = ((150, 266), (1080, 1920)) if portrait else ((384, 216), (1920, 1080))
    ep = core.Episode(TITLE, view=view, out=out, level=make_level())
    ep.hud_label = 'OOFS'
    ep.hud_style = False
    M = {}
    Z = 1.0 if portrait else globals()['Z']        # the 9:16 Short is only 150 px wide: stay wide so speakers stay on camera

    mario = ep.char('mario', 'Mario', 150)
    luigi = ep.char('luigi', 'Luigi', 120)
    toad = ep.char('toad', 'Toad', 96)
    noob = ep.char('noob', 'Noob', 230, visible=False)
    noob.sound_theme = 'Roblox'                     # he keeps his Roblox sounds (classic jump) in Mario's world
    hp = roblox.Health(ep, noob)                    # Roblox overhead health bar
    gary = ep.enemy('gary', 'goomba', 600, face=-1, visible=False)
    bowser = ep.enemy('bowser', 'bowser', 700, face=-1, visible=False, z=8)
    portal = core.Actor(ep, 'portal', 'image', x=260, y=G, image=portal_image(), visible=False, z=6)

    def oof(t, respawn_x=250):
        """Health hits 0: OOF - he falls apart into his body parts (the Roblox death) and respawns at the spawn."""
        ep.voice('Noob', t, 'oof')                  # the real Roblox oof (heard: he's on camera as it happens)
        ep.count(t)
        end = roblox.fall_apart(ep, noob, t, ground=G)
        t = end - 0.4
        noob.show(t); noob.at(t, respawn_x, G, 'Front', 1)
        noob.fade(t, 0.3, 0.0, 1.0)
        hp.reset(t)
        ep.sfx(t, 'CheckPoint', theme='Roblox')      # the Roblox spawn sound
        for i in range(3):
            ep.effect(t + i * 0.08, 'star_hit', respawn_x - 10 + 10 * i, G - 40 + 8 * (i % 2), dur=0.15)
        noob.set_anim(t + 0.5, 'Idle')
        return t + 0.5

    # ================= INTRO (no cold open: the Roblox footage is the flashback in scene 1) =================
    ep.set_theme(0, BASE)
    ep.cam_set(0, 190, None, Z)
    luigi.face(0, 1); toad.face(0, 1)
    t = 0.0
    M['intro'] = t
    cards.logo_sting(ep, t, 2.6)
    t += 2.6
    M['logo_end'] = t

    # ================= SCENE 0: the noob falls OUT of the portal into Mario's world =================
    M['arrive'] = t
    ep.cam_set(t, 215, None, 1.15)                     # wide enough for the portal high in the sky
    ep.hud(t)
    ep.music(t, 'Overworld', theme=BASE, vol=0.5)
    transitions.portal_swirl(ep, t, 1.3)               # full-screen portal colour -> swirl + pixelate-in -> Mario's world
    exit_x, exit_y = 230, G - 105
    portal.show(t); portal.at(t, exit_x, exit_y + 20)  # the portal he came through hangs in the sky and closes behind him
    portal.grow(t + 1.0, 0.5, 1.0, 0.0, 'in')
    portal.hide(t + 1.6)
    ep.glitch(t + 0.9, 0.3); ep.shake(t + 0.9, 0.6, 3); ep.flash(t + 0.9, 0.25, (180, 120, 255), 0.4)
    ep.sfx(t + 0.9, 'MagicBlast')
    ep.emote(mario, t + 1.5, t + 2.4, '?!')
    ta = t + 0.9
    noob.show(ta); noob.at(ta, exit_x, exit_y, 'TPose', 1)
    noob.spin(ta, 1.0, 2.0)                            # two full turns: lands upright
    t = noob.move(ta, 1.0, y=G, kind='in')
    noob.set_anim(t, 'Oof')
    ep.voice('Noob', t + 0.05, 'oof')                  # Anthony: he says OOF when he hits the ground (the real Roblox oof)
    ep.shake(t, 0.4, 6); ep.sfx(t, 'HitGround'); ep.sfx(t + 0.02, 'BowserFall', vol=0.5)
    for i in range(4):                                 # landing dust puffs
        ep.effect(t + i * 0.05, 'star_hit', exit_x - 18 + 12 * i, G - 6, dur=0.15)
    ep.music_stop(t)
    if portrait:
        ep.focus(t + 0.2, [mario, noob], dur=0.4)
    else:
        ep.zoom_on(t + 0.2, 0, noob, z=2.6, dy=-6)
    ep.emote(mario, t + 0.6, t + 1.8, '!!!')
    t += 2.4
    M['hook_end'] = t
    ep.cam_set(t, 178 if portrait else 190, None, Z)

    # ================= SCENE 1: meet the noob =================
    crew = [mario, luigi, toad]
    ep.music(t, 'Overworld', theme=BASE, vol=0.5)
    t += 0.6
    t = luigi.walk(t, 196, speed=50)                 # (room between him and the noob)
    toad.walk(t, 128, speed=40)                      # Toad steps up to see (and stays on camera in the Short)
    ep.emote(luigi, t, t + 1.0, 'HELLO??')
    t += 1.1
    noob.set_anim(t, 'Idle'); ep.sfx(t, 'ItemPop', vol=0.5)
    noob.face(t, -1)                                 # he's talking with the crew: he looks at them (they're left)
    meet_start = t
    luigi.hop(t, h=10); ep.emote(luigi, t, t + 0.8, '!')
    t += 0.8
    noob.set_anim(t, 'Front')
    t += 0.4
    noob.set_anim(t, 'Wave')
    ep.emote(noob, t, t + 1.4, 'hi :)')
    t += 1.6
    ep.emote(mario, t, t + 1.4, 'WHO ARE YOU?')
    t += 1.5
    ep.emote(noob, t, t + 1.3, 'noob')
    noob.set_anim(t, 'Idle')
    t += 1.4
    ep.emote(noob, t, t + 1.6, "I'M FROM ROBLOX")
    ep.emote(toad, t + 0.5, t + 2.0, "WHAT'S A ROBLOX?")
    t += 2.2                                         # Toad's line finishes first (one bubble at a time)
    # ---- the flashback (Anthony): "How did you get here?" - "Well..." - the Roblox footage, under Mario music ----
    noob.face(t, -1)                                 # he's asked: he looks at Mario
    ep.emote(mario, t, t + 1.5, 'HOW DID YOU GET HERE?')
    t = ep.last_bubble[1] + 0.1                      # (the bubble queue may move a line: chain off when it's really said)
    noob.set_anim(t, 'Front')
    ep.emote(noob, t, t + 1.0, 'WELL...')
    t = max(ep.last_bubble[1], ep.last_bubble[2]) + 0.05   # the bubble is closed before the memory starts
    M['flashback'] = t
    t = flashback(ep, t, music_resume=t - M['hook_end'])
    noob.set_anim(t + 0.3, 'Idle')
    ep.emote(mario, t + 0.4, t + 1.4, '!!')
    t += 1.8                                         # the reaction finishes before the camera turns to the Goomba
    M['meet_end'] = t
    ep.conversation(meet_start, t, crew, [noob])

    # ================= SCENE 2: the Goomba, the health bar, OOF =================
    M['oof'] = t
    gary.show(t); gary.at(t, 380, G, 'goomba', -1)
    noob.walk(t + 0.6, 276, speed=50)                # the noob goes over to say hi (away from the others)
    t = gary.walk(t, 316, speed=40)                  # a Goomba wanders up...
    gary.set_anim(t, ([0], 99))
    t = max(t, noob.xy(t)[0] >= 275.5 and t or t + 0.6)
    ep.focus(t - 0.5, [noob, gary], dur=0.5)         # rule: they interact, so the shot is THEM (noob = subject)
    noob.face(t, 1)
    noob.set_anim(t, 'Wave')
    ep.emote(noob, t, t + 0.9, 'hi')                 # ...the noob waves AT it, facing it
    t += 1.0
    noob.set_anim(t, 'Idle')
    for k, dmg in enumerate((35, 35, 30)):           # it charges him: three hits, the bar drains
        nx = noob.xy(t)[0]
        gary.set_anim(t, 'goomba')
        th = gary.walk(t, nx + 13, speed=130)
        ep.allow_overlap(th - 0.15, th + 0.35)
        ep.sfx(th, 'Kicked'); ep.effect(th, 'star_hit', nx + 6, G - 22, dur=0.12)
        if hp.hit(th, dmg) > 0:
            noob.jump(th, x=nx - 16, h=10, dur=0.3, sfx=None, land='Idle')    # knocked back
            noob.face(th + 0.3, 1)
            gary.walk(th + 0.1, nx + 46, speed=70, face=-1)                     # backs up for another go
            t = th + 1.0
        else:
            gary.walk(th + 0.2, nx + 86, speed=80, face=-1)      # backs right off, job done (never half in shot)
            t = oof(th)
    ep.focus(t - 0.9, [mario, luigi, toad, noob], dur=0.5)   # back to the group for their reactions
    ep.emote(luigi, t - 0.3, t + 1.2, 'HE RESPAWNS?!')
    ep.emote(mario, t + 1.3, t + 2.7, 'I ONLY HAVE 3 LIVES')   # after Luigi's line (bubbles never overlap)
    noob.face(t - 2.4, -1)                           # respawned: looks at them while they talk about him
    ep.conversation(t - 2.4, t + 2.9, crew, [noob])
    t += 2.9
    gary.set_anim(t, 'goomba')
    gary.walk(t + 0.6, 640, speed=100)             # sulks off quickly (the others run past here next)
    t += 1.4
    M['oof_end'] = t

    # ================= SCENE 3: Roblox physics =================
    M['physics'] = t
    ledge_x = 31.5 * 16
    ep.cam_move(t, 1.2, cx=ledge_x - 60, z=1.0)   # wide enough to see the high ledge
    noob.walk(t, ledge_x - 60, speed=100)                             # long trip: they run
    mario.walk(t + 0.2, ledge_x - 120, speed=100)
    luigi.walk(t + 0.3, ledge_x - 145, speed=100); toad.walk(t + 0.4, ledge_x - 170, speed=100)
    t += 2.6
    noob.face(t - 0.1, -1)                           # :) at the crew
    ep.emote(noob, t, t + 0.9, ':)')
    t += 0.9
    noob.jump(t, x=ledge_x, y=5 * 16, h=70, dur=1.5, sfx='JumpBig')   # floaty
    t += 1.6
    noob.face(t - 0.05, -1)                          # showing off to them
    ep.emote(noob, t, t + 1.0, 'ez')
    ep.emote(mario, t + 0.3, t + 1.1, '!')
    t += 1.2
    mario.jump(t, x=ledge_x - 70, h=40, dur=0.55)                    # Mario can't
    ep.sfx(t + 0.35, 'NotCorrect')
    t += 0.7
    ep.emote(mario, t, t + 1.1, '...')
    mario.walk(t + 0.6, ledge_x - 118, speed=60)  # back off: Mega Noob needs the room
    t += 1.3
    t = noob.walk(t, 30 * 16 - 1, speed=50)                         # to the ledge's left edge
    noob.jump(t, x=30 * 16 - 25, y=G, h=50, dur=0.9, sfx='JumpSmall')   # lands clear of the ledge and the others
    t += 1.1
    noob.face(t, -1)
    ep.cam_move(t - 0.6 if portrait else t, 0.5, z=Z, cx=(30 * 16 - 25 - 65) if portrait else None)
    M['physics_end'] = t

    # ================= SCENE 4: power-ups (they work on him... his way) =================
    M['items'] = t
    ep.conversation(t, t + 60, crew, [noob])
    nx, _ = noob.xy(t)
    toad.face(t, 1)

    def give(t, species, label, say=None):
        it = ep.item(f'gift_{species}', species, nx - 30, G - 30, visible=False)
        it.show(t); it.at(t, *toad.xy(t))
        if say:                                    # only the first gift gets a line (one bubble at a time)
            ep.emote(toad, t, t + 0.8, say)
        tt = it.move(t + 0.3, 0.5, x=nx, y=G - 10, arc=24)
        it.hide(tt)
        return tt

    # mushroom -> MEGA NOOB
    tt = give(t, 'mushroom', 'MEGA NOOB', say='TRY THIS!')
    ep.sfx(tt, 'PowerUpMega'); ep.shake(tt, 0.4, 4)
    noob.grow(tt, 0.5, 1.0, 1.8, 'back')
    noob.set_anim(tt + 0.5, 'Shock')
    mario.face(tt + 0.4, 1)                          # gawping at Mega Noob
    ep.emote(mario, tt + 0.5, tt + 1.5, '!!')
    noob.set_anim(tt + 1.6, 'Idle')
    noob.grow(tt + 1.8, 0.3, 1.8, 1.0, 'inout'); ep.sfx(tt + 1.8, 'PowerDown', vol=0.6)
    t = tt + 2.3
    # fire flower -> FIRE NOOB, fireball
    tt = give(t, 'flower', 'FIRE NOOB')
    ep.sfx(tt, 'PowerUp')
    for k in range(6):
        noob.set_form(tt + k * 0.07, 'Fire' if k % 2 == 0 else 'Big')
    noob.set_form(tt + 0.42, 'Fire')
    noob.face(tt + 0.6, 1); noob.face(tt + 1.0, -1)    # turns to throw, then back to the crew
    noob.set_anim(tt + 0.7, 'Kick')
    fb = ep.enemy('fireball', 'piranha', nx + 12, y=G - 18, visible=False, z=12)
    fb.set_anim(tt + 0.7, ([77, 78], 4))
    fb.show(tt + 0.7); fb.grow(tt + 0.7, 0.01, 0.6, 0.6)
    ep.sfx(tt + 0.7, 'ThrowFireball')
    for k in range(4):                                      # bouncing along the ground
        fb.move(tt + 0.7 + k * 0.25, 0.25, x=nx + 12 + 40 * (k + 1), y=G - 6, arc=12)
    fb.hide(tt + 1.7)
    noob.set_anim(tt + 1.0, 'Idle')
    ep.emote(luigi, tt + 1.0, tt + 2.0, 'COOL!')
    t = tt + 2.2
    # star -> STAR NOOB, and the Goomba that kept oofing him gets payback
    tt = give(t, 'star', 'STAR NOOB')
    ep.music(tt, 'Starman', vol=0.55)
    star_end = tt + 4.2
    k = 0
    while tt + k * 0.07 < star_end:
        noob.set_form(tt + k * 0.07, ('Star1', 'Star2', 'Star3', 'Fire')[k % 4])
        k += 1
    noob.set_form(star_end, 'Big')
    gary.show(tt); gary.flip_upside(tt, False); gary.at(tt, nx + 170, G, 'goomba', -1)
    gary.walk(tt, nx + 120, speed=40)
    tr = noob.walk(tt + 0.8, nx + 110, speed=140, anim='RunMax', end_anim='Idle')
    cx0 = ep.camera_raw(tt + 0.8)[0]
    ep.cam_move(tt + 0.8, tr - tt - 0.8, cx=max(cx0, nx + 70))   # the camera goes with him: the hit happens on screen
    gary.knock(tr, dx=150, sfx='Kicked'); ep.sfx(tr + 0.02, 'Combo3'); ep.shake(tr, 0.2, 3)
    ep.effect(tr, 'star_hit', nx + 114, G - 10, dur=0.15)
    tb = noob.walk(tr + 1.6, nx, speed=120, anim='RunMax', end_anim='Idle')
    ep.cam_move(tr + 1.6, tb - tr - 1.6, cx=cx0)
    noob.face(tr + 2.4, -1)
    ep.music(star_end, 'Overworld', theme=BASE, vol=0.5)
    t = star_end + 0.4
    M['items_end'] = t

    # ================= SCENE 5: dance battle =================
    M['dance'] = t
    ep.music(t, 'Athletic', theme=BASE, vol=0.5)
    ep.emote(noob, t, t + 1.4, 'DANCE BATTLE!')
    noob.set_anim(t, 'Dance')
    for k in range(10):                      # Mario's "dancing": jump, crouch, jump, crouch
        mario.set_anim(t + k * 0.35, 'Crouch' if k % 2 else 'LookUp')
    luigi.hop(t + 0.8, 8); luigi.hop(t + 1.4, 8); luigi.hop(t + 2.0, 8)
    t += 2.4
    mario.face(t, 1)                                 # beaten: stares at the dancing noob
    ep.emote(mario, t, t + 1.0, '...')
    mario.set_anim(t, 'Idle')
    ep.sfx(t + 0.3, 'ClapLong', vol=0.6)
    t += 1.6
    M['dance_end'] = t

    # ================= SCENE 6: Bowser vs the T-pose =================
    M['bowser'] = t
    ep.music_stop(t)
    noob.set_anim(t, 'Idle'); noob.face(t, 1)
    ep.shake(t, 0.3, 4); ep.sfx(t, 'HitGround')
    ep.music(t + 0.4, 'Boss', theme=BASE, vol=0.55)
    bx0, _ = noob.xy(t)
    bowser.show(t); bowser.at(t, bx0 + 200, G, 'bowser', -1)
    for k in range(4):
        ep.shake(t + 0.3 + k * 0.45, 0.2, 5); ep.sfx(t + 0.3 + k * 0.45, 'HitGround', vol=0.7)
    t = bowser.walk(t + 0.2, bx0 + 70, speed=70)
    bowser.set_anim(t, 'bowser_fire'); ep.sfx(t, 'BowserFire')
    ep.cam_move(t, 0.3, cx=bx0 - 40, z=1.0)        # pull back: everyone who reacts is on screen
    ep.allow(t, t + 3.5, 'speaker_offscreen')       # they scream as they run off
    mario.face(t + 0.2, 1)                           # sees Bowser before he runs
    ep.emote(mario, t + 0.3, t + 1.0, '!!!')        # one reaction for the group (one bubble at a time)
    for a, d in ((mario, -1), (luigi, -1), (toad, -1)):
        ax, _ = a.xy(t)
        ran = a.walk(t + 0.6, ax - 140, speed=150)
        a.face(ran + 0.02, 1)                         # stop and look back at him
    t += 2.0
    ep.music_stop(t)
    noob.set_anim(t, 'Front')
    t += 0.5
    noob.set_anim(t, 'TPose'); ep.sfx(t, 'Freeze')
    if portrait:
        ep.focus(t, [noob, bowser], dur=0.5)
    else:
        ep.zoom_on(t, 0, noob, z=2.4, hold=1.6, dy=-8)
    t += 1.9
    bowser.set_anim(t, 'bowser')
    ep.emote(bowser, t, t + 1.0, '?')
    t += 1.1
    if portrait:                                     # 9:16 is narrow: stay in shot for the '...', then get right out
        tb = bowser.walk(t, bx0 + 105, speed=28)
        bowser.walk(tb + 0.05, bx0 + 400, speed=170)
    else:
        bowser.walk(t, bx0 + 400, speed=60)
    ep.emote(bowser, t + 0.2, t + 1.2, '...')
    ep.music(t + 0.3, 'Overworld', theme=BASE, vol=0.5)
    for a, dx in ((mario, -30), (luigi, -55), (toad, -80)):
        a.walk(t + 0.6, bx0 + dx, speed=120)
    ep.sfx(t + 1.0, 'ClapLong', vol=0.6)
    t += 2.6
    noob.set_anim(t, 'Idle')
    M['bowser_end'] = t

    # ================= SCENE 7: the portal (hook) =================
    M['portal'] = t
    px = bx0 + 60
    portal.show(t); portal.at(t, px, G)
    portal.grow(t, 0.5, 0.1, 1.0, 'back')
    ep.glitch(t, 0.4); ep.sfx(t, 'CircleOut'); ep.shake(t, 0.5, 3)
    ep.cam_move(t, 0.4, cx=px - 50, z=Z)
    noob.face(t + 0.5, 1)
    ep.allow(t, t + 12, 'speaks_away')               # '!! home' / 'uh oh' are to the portal, on purpose
    ep.emote(noob, t + 0.6, t + 1.6, '!! home')
    ep.emote(mario, t + 1.7, t + 2.6, '?')                # after the noob's line
    t += 1.9
    mx_, _ = mario.xy(t)
    tj = mario.walk(t, bx0 - 26, speed=40)        # curious Mario hops over the noob...
    tj = mario.jump(tj, x=bx0 + 26, h=52, dur=0.7)
    mario.walk(tj, px - 20, speed=40)
    t = tj + (px - 20 - bx0 - 26) / 40 + 0.1
    mario.move(t, 0.7, x=px, y=G - 10, kind='in')
    mario.spin(t, 0.7, 2)
    mario.grow(t, 0.7, 1.0, 0.0, 'in')
    ep.sfx(t, 'PipeEnter'); ep.flash(t + 0.6, 0.3, (200, 140, 255), 0.6)
    t += 0.8
    mario.hide(t)
    ep.emote(luigi, t, t + 1.2, 'MARIO?!')
    ep.emote(noob, t + 0.3, t + 1.4, 'uh oh')
    portal.grow(t + 1.0, 0.4, 1.0, 0.0, 'in')
    t += 1.6
    ep.hold(t, t + 3.0)
    cards.to_be_continued(ep, t, 3.0)
    ep.music_stop(t)
    t += 3.0
    M['tbc_end'] = t

    # end screen
    ep.hud(t, False)
    ep.music(t, 'CharacterSelect', vol=0.45)
    portal.hide(t); mario.show(t); mario.grow(t, 0.01, 0.0, 1.0); mario.spin(t, 0.01, 0, 0)
    for a, dx in ((mario, -40), (luigi, -14), (toad, 10), (noob, 40)):
        a.at(t, 300 + dx, G, 'Idle', 1)
    ep.cam_set(t, 300, None, Z)
    cards.end_card(ep, t, 8.0, 'EVERY TIME A GOOMBA JUMPS, MARIO GETS WEIRDER', preview=os.path.join(OUT, 'ep02_thumb.png'))
    t += 8.0
    ep.length = t
    return ep, M


def short_segments(M):
    return [
        (M['arrive'], M['hook_end'] - 0.2),
        (M['oof'] + 2.4, M['oof'] + 7.0),
        (M['physics'] + 3.5, M['physics_end'] - 1.2),
        (M['items'], M['items'] + 3.0),
        (M['items_end'] - 4.6, M['items_end'] - 1.6),
        (M['bowser'] + 2.3, M['bowser_end'] - 1.0),
        (M['portal'], M['tbc_end']),
    ]


def short_banner(img, tc, ts):
    W, H = img.size
    X.paste_center(img, X.label("A ROBLOX NOOB FELL INTO\nMARIO'S WORLD", int(W * 0.072), X.WHITE, 'impact', stroke=int(W * 0.007)),
                   W / 2, H * 0.09)


def thumbnail(ep, M):
    from PIL import ImageDraw as D
    tt = M['bowser'] + 5.4                   # the T-pose vs Bowser
    ep.hud(tt - 0.01, False)
    nx, _ = ep.actors[3].xy(tt)              # the noob
    ep.cam_set(tt - 0.005, nx + 45, None, 2.0)
    img = ep.frame(tt, clean=True)
    W, H = img.size
    X.paste_center(img, X.label('ROBLOX NOOB\nIN MARIO?!', 150, X.YELLOW, 'impact', stroke=12), W * 0.5, H * 0.2)
    img.convert('RGB').save(os.path.join(OUT, 'ep03_thumb.png'))


def main(argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    if mode in ('contact', 'main', 'thumb'):
        ep, M = build(False)
        print(f'main length {ep.length:.1f}s', {k: round(v, 2) for k, v in M.items()})
        if mode == 'contact':
            render.contact(ep, [i * 2.0 for i in range(int(ep.length / 2))], os.path.join(OUT, 'ep03_contact_main.png'), cols=6, w=320)
        elif mode == 'main':
            render.render(ep, os.path.join(OUT, 'ep03_main.mp4'))
        else:
            thumbnail(ep, M)
    if mode in ('contact_short', 'short'):
        ep, M = build(True)
        segs = short_segments(M)
        print(f'short length {sum(b - a for a, b in segs):.1f}s')
        if mode == 'contact_short':
            ep.overlay(0, ep.length, lambda img, t, e: short_banner(img, t, t), z=99)
            times = []
            for a, b in segs:
                times += [a + (b - a) * k / 3 for k in range(3)]
            render.contact(ep, times, os.path.join(OUT, 'ep03_contact_short.png'), cols=6, w=200)
        else:
            render.render_cut(ep, segs, os.path.join(OUT, 'ep03_short.mp4'), extra=short_banner)


if __name__ == '__main__':
    main(sys.argv)
