"""Render the 'SM64' style's art from Anthony's own Super Mario 64 ROM + the n64decomp source.

From branch feature/sm64-style (made for the Multiverse Mayhem video, 2026-11-10). The game style is assembled from
this output by tools/build_sm64_style.py.

    python -I tools/sm64/make_sm64_style.py          # everything
    python -I tools/sm64/make_sm64_style.py mario    # only the sprite sheet

Writes (all git-ignored, Nintendo-derived) to tools/sm64/cache/SM64 (env SM64_OUT overrides):
    Mario<Form>.png + .sprite (+ @2x)   real 64 Mario (model + animations) rendered to pixel art, MarioBig names
    TileOverworld.png (+ @2x)           Bob-omb Battlefield grass/dirt ground + checkerboard blocks, game tile ids
    FarBackgroundOverworld.png (+ @2x)  the BoB 'water' skybox panorama + distant hills
    PowerMeter0..8.png, Sound/*.wav     64's power meter and sounds
    ../sm64_preview.png                 every animation, 4x, for a quick look
Only this code goes into git.
"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rom, model, render  # noqa: E402

KIT = os.path.normpath(os.path.join(HERE, '..', 'animation'))   # mvanim.world: the game's ground auto-tile rules
OUT = os.environ.get('SM64_OUT', os.path.join(HERE, 'cache', 'SM64'))
FW, FH = 48, 48
FEET = (24, 46)
SIDE = 90                     # camera yaw: pure side view, Mario faces straight screen-right like a 2D side-scroller sprite
SAME_FORMS = ('Big', 'Small', 'Fire', 'Ice', 'Hammer', 'Boomerang', 'Raccoon', 'Tanooki', 'Frog', 'Penguin',
              'Propeller', 'Shell', 'Cloud', 'Weird')   # Giant keeps the game's own art (64 has no mega form)
HD_FIT = 1.0                  # HD body size vs 2x the pixel one (the pixel frames' 1 px outline adds height)
# The HD partner (<name>@2x.png) is rendered at HDK x: the game scales a partner by its real size (TextureCache pick)
# and draws the world up to 4x on big windows, so 4x keeps 64 Mario smooth at 1080p+.
HDK = 4
SCALE = 0.0507               # model units -> px: idle Mario 32 px tall with outline, same as the game's MarioBig

# MARIO_ANIM_* ids (include/mario_animation_ids.h)
A = dict(IDLE=0xC5, WALK=0x48, RUN=0x72, JUMP=0x4D, DJ_RISE=0x50, DJ_FALL=0x4C, FALL=0x56, LAND=0x4E, SKID=0x0F,
         CROUCH=0x98, SHOCKED=0x7A, GP=0x3D, SPIN=0x6F, TWIRL=0x94, SWIM=0xAB, WATER_IDLE=0xB2, CLIMB=0x05,
         POLE_IDLE=0x0D, CARRY_IDLE=0x3F, CARRY_WALK=0x16, CARRY_JUMP=0x41, KICK=0x66, STAR=0xCD, PEACE=0x27,
         LOOK_UP=0x1E, BACKFLIP=0x04, TRIPLE=0xC1, DIVE=0x88, LONGJUMP=0x14, YAWN=0x83, SLEEP=0x85, DEAD=0x03,
         WALLKICK=0xCC, A_POSE=0x0E)


def frames_of(aid, n=None, pick=None):
    a = model.load_anim(aid)
    if pick is not None:
        return a, list(pick)
    n = n or a.frames
    return a, [int(i * a.frames / n) for i in range(n)]


class Builder:
    def __init__(self):
        self.models = {}
        self.frames, self.names, self.delays = [], {}, {}

    def m(self, hands='fist', eyes='open'):
        k = (hands, eyes)
        if k not in self.models:
            self.models[k] = model.Model(hands, eyes)
        return self.models[k]

    def shot(self, aid, f, yaw=SIDE, hands='fist', eyes='open', lock_y=False, pitch=0):
        anim = model.load_anim(aid)
        mdl = self.m(hands, eyes)
        cam = render.Cam(yaw=yaw, pitch=pitch, scale=SCALE, size=(FW, FH), feet=FEET)
        if lock_y:                      # keep him in the cell when the clip moves his root up/down a lot
            tr, rots = anim.pose(f)
            class _A:                   # same pose, root height pinned to the idle's
                frames = anim.frames
                def pose(self, g, tr=tr, rots=rots):
                    return (tr[0], 170, tr[2]), rots
            anim = _A()
        # Smooth N64 look at every size (Anthony: not pixelated): the HD render (HDK x, Gouraud, bilinear textures,
        # anti-aliased) is the picture; the 1x frame is that render shrunk with a box filter, not pixel art.
        hcam = render.Cam(yaw=yaw, pitch=pitch, scale=SCALE * HDK * HD_FIT, size=(FW * HDK, FH * HDK),
                          feet=(FEET[0] * HDK, FEET[1] * HDK))
        hd = render.render_hd(mdl, anim, f, hcam)
        im = hd.resize((FW, FH), Image.BOX)
        im.info['hd'] = hd
        return im

    def add(self, name, imgs, delay=0):
        self.names.setdefault(name, [])
        for im in imgs:
            self.names[name].append(len(self.frames)); self.frames.append(im)
        if delay:
            self.delays[name] = delay

    def same(self, name, src, first=False):
        self.names[name] = self.names[src][:1] if first else list(self.names[src])
        if src in self.delays and not first:
            self.delays[name] = self.delays[src]

    def clip(self, name, key, n=None, pick=None, delay=0, **kw):
        a, fs = frames_of(A[key], n, pick)
        self.add(name, [self.shot(A[key], f, **kw) for f in fs], delay)


def build():
    b = Builder()
    # Timing (2026-11-24, Anthony: 'so slow'): the game steps Walk/Run once per footstep and other clips once per
    # Delay ticks, so these follow the game's own Mario (3-frame walk, Delay 1-2) instead of the video's slow loops.
    # --- the kit's MarioBig animation names (recovery/data/v7.8/Resources/Sprite/MarioBig.sprite) ---
    b.clip('Idle', 'IDLE', n=6, delay=8)
    b.clip('Walk', 'WALK', n=5)          # game: one frame per footstep (PlayerAnim.h), no Delay
    b.clip('Run', 'RUN', n=4)
    b.same('RunMax', 'Run')
    b.clip('Jump', 'JUMP', pick=[6])
    b.clip('JumpDown', 'JUMP', pick=[11])
    b.clip('Skid', 'SKID', pick=[0])
    b.same('WallSlide', 'Skid')
    b.clip('Crouch', 'CROUCH', pick=[0])
    b.clip('LookUp', 'LOOK_UP', pick=[model.load_anim(A['LOOK_UP']).frames - 1])
    b.clip('Kick', 'KICK', pick=[4])
    b.clip('Climb', 'CLIMB', n=4, delay=3)
    b.clip('ClimbIdle', 'POLE_IDLE', pick=[0])
    b.same('ClimbBack', 'Climb')
    b.clip('Swim', 'SWIM', n=6, delay=3, lock_y=True)
    b.clip('SwimIdle', 'WATER_IDLE', n=4, delay=6, lock_y=True)
    b.same('CarrySwim', 'Swim')
    b.clip('CarryIdle', 'CARRY_IDLE', pick=[0], hands='open')
    b.clip('CarryRun', 'CARRY_WALK', n=6, delay=2, hands='open')
    b.clip('CarryJump', 'CARRY_JUMP', pick=[4], hands='open')
    b.same('CarryCrouch', 'Crouch', first=True)
    b.same('CarryLookUp', 'CarryIdle')
    b.add('SpinJump', [b.shot(A['JUMP'], 6, yaw=SIDE + k * 90) for k in range(4)], delay=2)
    b.same('AirSpin', 'SpinJump')
    b.clip('GroundPound', 'GP', pick=[0, 1, 2, 3, 4, 5], delay=2, lock_y=True)
    b.same('Head', 'Idle', first=True)
    b.same('Ride', 'Crouch')
    b.same('RideCommand', 'Idle', first=True)
    b.same('ToGiant', 'Idle')
    # --- 64 extras for the cartoons ---
    b.clip('Land', 'LAND', pick=[22, 25, 28, 31])
    b.clip('DoubleJump', 'DJ_RISE', pick=[2])
    b.clip('TripleJump', 'TRIPLE', n=8, delay=3, lock_y=True)
    b.clip('Backflip', 'BACKFLIP', n=8, delay=3, lock_y=True)
    b.clip('Dive', 'DIVE', pick=[6], lock_y=True)
    b.clip('LongJump', 'LONGJUMP', pick=[6], lock_y=True)
    b.clip('Shock', 'SHOCKED', n=4, delay=6)
    b.clip('StarDance', 'STAR', n=12, delay=4, hands='peace')
    b.clip('Peace', 'PEACE', pick=[model.load_anim(A['PEACE']).frames - 1], hands='peace')
    b.clip('Yawn', 'YAWN', n=6, delay=8, eyes='half')
    b.clip('Sleep', 'SLEEP', n=4, delay=12, eyes='closed')
    b.clip('Dead', 'DEAD', pick=[model.load_anim(A['DEAD']).frames - 1], eyes='dead', lock_y=True)
    b.clip('Blink', 'IDLE', pick=[0, 0], eyes='closed')
    b.add('Front', [b.shot(A['IDLE'], 0, yaw=0)])
    b.add('Back', [b.shot(A['IDLE'], 0, yaw=180)])
    b.add('Turn', [b.shot(A['IDLE'], 0, yaw=y) for y in (0, 15, 30, 45, 60, 75, 90, 120, 150, 180)])
    b.add('TPose', [b.shot(A['A_POSE'], 0, yaw=0)])
    return b


def save_sheet(b):
    os.makedirs(OUT, exist_ok=True)
    cols = 12
    rows = -(-len(b.frames) // cols)
    sheet = Image.new('RGBA', (cols * (FW + 1), rows * (FH + 1)), (0, 0, 0, 0))
    hd = Image.new('RGBA', (sheet.size[0] * HDK, sheet.size[1] * HDK), (0, 0, 0, 0))   # exact HDK x layout of the sheet
    fr = []
    for i, f in enumerate(b.frames):
        x, y = (i % cols) * (FW + 1), (i // cols) * (FH + 1)
        sheet.alpha_composite(f, (x, y))
        if 'hd' in f.info:
            hd.alpha_composite(f.info['hd'], (x * HDK, y * HDK))
        bb = f.getbbox()
        feet = bb[3] if bb else FEET[1]
        fr.append({'Offset': f'{FEET[0]} {max(FEET[1], feet)}', 'Rect': f'{x} {y} {x + FW} {y + FH}'})
    na = []
    for k, v in sorted(b.names.items()):
        e = {'Frames': ','.join(map(str, v)), 'Name': k}
        if b.delays.get(k):
            e['Delay'] = b.delays[k]
        na.append(e)
    meta = {'Frames': fr, 'NamedAnimations': na, 'SubPositions': '', 'Version': "Neoarc's Sprite v2.0"}
    # 64 Mario never shrinks or changes outfit: a hit costs power-meter wedges instead. Every form name the kit
    # can ask for (set_form(t, 'Small') after a hit, power-ups) gets this same sheet, so in this style he stays himself.
    for form in SAME_FORMS:
        sheet.save(os.path.join(OUT, f'Mario{form}.png'))
        hd.save(os.path.join(OUT, f'Mario{form}@2x.png'))
        json.dump(meta, open(os.path.join(OUT, f'Mario{form}.sprite'), 'w', newline='\n'), indent='\t')
    # preview
    S = 4
    order = list(b.names.items())
    pw = 140 + max(len(v) for _, v in order) * (FW + 2) * S
    prev = Image.new('RGBA', (pw, len(order) * (FH + 2) * S), (92, 148, 252, 255))
    d = ImageDraw.Draw(prev)
    for r, (k, idx) in enumerate(order):
        d.text((6, r * (FH + 2) * S + 8), k, fill=(0, 0, 0, 255))
        for j, i in enumerate(idx):
            prev.alpha_composite(b.frames[i].resize((FW * S, FH * S), Image.NEAREST), (140 + j * (FW + 2) * S, r * (FH + 2) * S))
    prev.save(os.path.join(os.path.dirname(OUT), 'sm64_preview.png'))
    return sheet


# ---------------------------------------------------------------------------------------------------------- world
def _tex(name, size=16, sat=1.15, con=1.1):
    """A 32x32 N64 texture as a size-px tile: 16 = squeezed (box filter) for the pixel look, 32 = the texture as is (HD)."""
    im = rom.texture(name).convert('RGBA')
    if im.size != (size, size):
        im = im.resize((size, size), Image.BOX if size < im.size[0] else Image.BILINEAR)
    im = ImageEnhance.Color(im).enhance(sat)
    return ImageEnhance.Contrast(im).enhance(con)


def _roles():
    """Which auto-tile ids (184-254) have open air above / left / right, from the game's own rule tables."""
    sys.path.insert(0, KIT)
    from mvanim import world as W
    roles = {}
    for pat, tid in W._P1:
        roles.setdefault(tid, set())
        if pat[1] == 0: roles[tid].add('top')
        if pat[3] == 0: roles[tid].add('left')
        if pat[5] == 0: roles[tid].add('right')
        if pat[7] == 0: roles[tid].add('bottom')
    for pat, tid in W._P2:
        roles.setdefault(tid, set())
        if pat[1] == 0: roles[tid].add('top')
        if pat[4] == 0: roles[tid].add('left')
        if pat[6] == 0: roles[tid].add('right')
        if pat[9] == 0: roles[tid].add('bottom')
    for base, vb in W._VBASE.items():          # random variants of a few tiles share their base's role
        for k in range(3):                     # bases are 3 apart (190, 193, ...): 3 variants each
            roles.setdefault(vb + k, set()).update(roles.get(base, set()))
    return roles


def tiles(k=1):
    """The tile set; k=2 is the HD (@2x) version - 32 px tiles straight from the N64 textures, same layout."""
    T = 16 * k
    G = 'textures/generic/'
    grass = _tex(G + 'bob_textures.05800.rgba16.png', T, sat=1.25)
    dirt_in = _tex(G + 'bob_textures.0A000.rgba16.png', T, con=1.0)
    checker = _tex(G + 'bob_textures.01000.rgba16.png', T, sat=1.2)
    stone = _tex(G + 'bob_textures.02000.rgba16.png', T)
    sheet = Image.new('RGBA', (16 * T, 16 * T), (0, 0, 0, 0))
    dark = (40, 22, 10, 255)
    E = T - 1

    def ground(role):
        im = dirt_in.copy()
        if 'top' in role:
            im.paste(grass.crop((0, 0, T, 6 * k)), (0, 0))
            d = ImageDraw.Draw(im)
            for x in range(16):                     # ragged grass lip (BoB's hill edge)
                if x % 3 != 1:
                    d.rectangle([x * k, 6 * k, x * k + k - 1, 7 * k - 1], fill=grass.getpixel((x * k, 6 * k - 1)))
            d.rectangle([0, 0, E, k - 1], fill=(170, 236, 90, 255))
        d = ImageDraw.Draw(im)
        top0 = 0 if 'top' not in role else k
        if 'left' in role:
            d.rectangle([0, top0, k - 1, E], fill=dark)
        if 'right' in role:
            d.rectangle([T - k, top0, E, E], fill=dark)
        if 'bottom' in role:
            d.rectangle([0, T - k, E, E], fill=dark)
        return im

    def put(tid, im):
        sheet.alpha_composite(im, ((tid % 16) * T, (tid // 16) * T))
    roles = _roles()
    for tid in range(184, 256):
        put(tid, ground(roles.get(tid, set())))

    def bevel(im):
        im = im.copy(); d = ImageDraw.Draw(im)
        d.rectangle([0, 0, E, k - 1], fill=(255, 255, 255, 120)); d.rectangle([0, k, k - 1, E], fill=(255, 255, 255, 120))
        d.rectangle([k, T - k, E, E], fill=(0, 0, 0, 160)); d.rectangle([T - k, k, E, T - k - 1], fill=(0, 0, 0, 160))
        return im
    put(1, bevel(checker)); put(6, bevel(stone))
    # ? blocks -> 64's yellow item box (the "!" box); the 4 anim frames shine like the box in the game
    box = _tex('actors/exclamation_box/exclamation_box_front.rgba16.png', T, sat=1.1)
    put(2, box)
    for tid, b in zip((160, 161, 162, 163), (1.0, 1.12, 1.22, 1.12)):
        put(tid, ImageEnhance.Brightness(box).enhance(b))
    # used block: the box's plain yellow side, darkened (hit and empty)
    side = rom.texture('actors/exclamation_box/exclamation_box_side.rgba16.png').crop((16, 0, 48, 32))
    side = side.resize((T, T), Image.BOX if T < 32 else Image.BILINEAR)
    put(5, bevel(ImageEnhance.Brightness(ImageEnhance.Color(side).enhance(0.5)).enhance(0.62)))
    return sheet


SEA = 60          # px of sea under the horizon (the kit hides the far layer's bottom 32 px behind the ground)
HORIZON = 122     # skybox row of the horizon (the distant islands sit just above it)


def far_background(k=1):
    """The BoB skybox (water) as the kit's 512 x 432 far layer: clouds and far islands, the horizon low on screen, a
    strip of sea down to the ground, and the skybox's own top colour above (so any zoom shows sky, not a gap).
    k=2: the HD (@2x) layer, the skybox filtered smoothly like the N64 does (no square pixels)."""
    sky = rom.skybox('water')                        # 248 x 248 panorama strip
    W, H = 512 * k, 432 * k
    f = Image.BOX if k == 1 else Image.BICUBIC
    top_col = tuple(int(v) for v in np.asarray(sky.crop((0, 0, 248, 2)))[..., :3].reshape(-1, 3).mean(0))
    im = Image.new('RGBA', (W, H), top_col + (255,))
    above = sky.crop((0, 0, 248, HORIZON)).resize((256 * k, HORIZON * k), f)
    sea = sky.crop((0, HORIZON, 248, HORIZON + 40)).resize((256 * k, SEA * k), f)
    y_h = H - SEA * k
    for x in range(0, W, 256 * k):
        im.paste(above, (x, y_h - HORIZON * k))
        im.paste(sea, (x, y_h))
    return im


def power_meter():
    """64's power meter, laid out like actors/power_meter (64x64 base from two 32x64 halves; the wedge disc, 32x32,
    centred). -> {wedges 0..8: RGBA 64x64}. 0 wedges = empty base."""
    P = 'actors/power_meter/power_meter_'
    base = Image.new('RGBA', (64, 64), (0, 0, 0, 0))
    base.alpha_composite(rom.texture(P + 'left_side.rgba16.png'), (0, 0))
    base.alpha_composite(rom.texture(P + 'right_side.rgba16.png'), (32, 0))
    names = {1: 'one_segment', 2: 'two_segments', 3: 'three_segments', 4: 'four_segments', 5: 'five_segments',
             6: 'six_segments', 7: 'seven_segments', 8: 'full'}
    out = {0: base}
    for n, nm in names.items():
        im = base.copy()
        im.alpha_composite(rom.texture(P + nm + '.rgba16.png'), (16, 16))
        out[n] = im
    return out


# Kit sound name -> what 64 plays there: 'prog:<label>' = a sound-player program (00_sound_player.s), else a sample
# path under sound/samples/ (Mario's voice). Several parts are mixed (64's jump = jump thud + "hoo").
V = 'sound/samples/sfx_mario/'
VP = 'sound/samples/sfx_mario_peach/'
SOUNDS = {
    'JumpBig': ['prog:sound_action_jump_grass', V + '00_mario_jump_hoo.aiff'],
    'JumpSmall': ['prog:sound_action_jump_grass', V + '01_mario_jump_wah.aiff'],
    'JumpSpin': ['prog:sound_action_jump_grass', V + '04_mario_yahoo.aiff'],
    'JumpSpinOnce': [V + '14_mario_twirl_bounce.aiff'],
    'HitGround': ['prog:sound_action_landing_grass'],
    'Coin': ['prog:sound_general_coin'],
    '1UP': ['prog:sound_general_collect_1up'],
    'HitBlock': ['prog:sound_action_hit'],
    'BreakBlock': ['prog:sound_general_break_box'],
    'Pressed': ['prog:sound_action_bounce_off_object'],
    'Kicked': ['prog:sound_action_hit', V + '0A_mario_attacked.aiff'],
    'HPLose': ['prog:sound_action_hit', V + '0A_mario_attacked.aiff'],
    'Die': [VP + '03_mario_dying.aiff'],
    'MarioLetsGo': [V + '1A_mario_lets_a_go.aiff'],
    # 64 extras for the cartoons: ep.sfx(t, 'Yahoo')
    'Yahoo': [V + '04_mario_yahoo.aiff'], 'Wahoo': [V + '18_mario_waha.aiff'], 'Yippee': [V + '19_mario_yippee.aiff'],
    'HereWeGo': [V + '0C_mario_here_we_go.aiff'], 'Doh': [V + '10_mario_doh.aiff'], 'Ooof': [V + '0B_mario_ooof.aiff'],
    'Whoa': [V + '08_mario_whoa.aiff'], 'Haha': [V + '03_mario_haha.aiff'], 'Hello': [V + '12_mario_hello.aiff'],
    'Yawn': [V + '0D_mario_yawning.aiff'], 'Snore': [V + '0E_mario_snoring1.aiff'], 'ImaTired': [V + '17_mario_ima_tired.aiff'],
    'ItsAMe': [VP + '07_mario_its_a_me_mario.aiff'], 'MamaMia': [VP + '0A_mario_mama_mia.aiff'],
    'OkeyDokey': [VP + '0B_mario_okey_dokey.aiff'], 'Waaaooow': [VP + '00_mario_waaaooow.aiff'],
    'GameOver': [V + '11_mario_game_over.aiff'], 'SoLongaBowser': [V + '16_mario_so_longa_bowser.aiff'],
}


def _part(src):
    import sound
    if src.startswith('prog:'):
        return sound.sfx_program(src[5:])
    s = sound.samples()[sound.sample_index(src)]
    pcm = sound.decode(s).astype(np.float32) / 32768.0
    n = int(len(pcm) * sound.OUT_RATE / s.rate)
    return np.interp(np.arange(n) * s.rate / sound.OUT_RATE, np.arange(len(pcm)), pcm).astype(np.float32)


def save_sounds():
    import sound
    d = os.path.join(OUT, 'Sound')
    os.makedirs(d, exist_ok=True)
    for name, parts in SOUNDS.items():
        pcs = [_part(p) for p in parts]
        mix = np.zeros(max(len(p) for p in pcs), np.float32)
        for p in pcs:
            mix[:len(p)] += p
        sound.write_wav(os.path.join(d, name + '.wav'), mix)
    return len(SOUNDS)


def save_world():
    os.makedirs(OUT, exist_ok=True)
    for n, im in power_meter().items():
        im.save(os.path.join(OUT, f'PowerMeter{n}.png'))
    tiles().save(os.path.join(OUT, 'TileOverworld.png'))
    far_background().save(os.path.join(OUT, 'FarBackgroundOverworld.png'))
    tiles(2).save(os.path.join(OUT, 'TileOverworld@2x.png'))                 # HD: the kit draws these at video size
    far_background(2).save(os.path.join(OUT, 'FarBackgroundOverworld@2x.png'))


if __name__ == '__main__':
    what = sys.argv[1:] or ['mario', 'world', 'sounds']
    if 'sounds' in what:
        print(f'{OUT}/Sound: {save_sounds()} sounds')
    if 'mario' in what:
        b = build()
        sh = save_sheet(b)
        print(f'{OUT}/MarioBig: {len(b.frames)} frames, {len(b.names)} animations, sheet {sh.size}')
    if 'world' in what:
        save_world()
        print(f'{OUT}: TileOverworld, FarBackgroundOverworld, PowerMeter0-8')
