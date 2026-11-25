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


# The SM64 style's themes: one per Super Mario 64 course (Anthony: "every single theme from the game"), drawn from that
# course's own texture bank and skybox (levels/<course>/script.c LOAD_MIO0 banks; skybox per course). Keys:
#   label  the course's name          top / fill  ground surface strip / ground body      brick / hard  blocks 1 / 6
#   lip    grass / snow / sand fringe colour (None: a lit edge instead)                    edge  dark side lines
#   sky    skybox (None: a wall drawn from `wall`, brightness `wall_k`)                     tint  sky colour (water)
#   env    1 = water physics (the game's Underwater environment)    music  the base style's BGM it plays
def _t(grp, n):
    return f'textures/{grp}/{n}.rgba16.png'


def _l(level, n):
    return f'levels/{level}/{n}.rgba16.png'


THEMES = {
    'BobombBattlefield': dict(label="Bob-omb Battlefield", top=_t('generic', 'bob_textures.05800'),
                              fill=_t('generic', 'bob_textures.0A000'), brick=_t('generic', 'bob_textures.01000'),
                              hard=_t('generic', 'bob_textures.02000'), lip=(170, 236, 90), edge=(40, 22, 10),
                              sky='water', music='Overworld'),
    'WhompsFortress': dict(label="Whomp's Fortress", top=_t('grass', 'wf_textures.05800'), fill=_t('grass', 'wf_textures.04800'),
                           brick=_t('grass', 'wf_textures.00800'), hard=_t('grass', 'wf_textures.07000'),
                           lip=(120, 220, 70), edge=(40, 24, 12), sky='cloud_floor', music='Athletic'),
    'JollyRogerBay': dict(label="Jolly Roger Bay", top=_t('water', 'jrb_textures.02800'), fill=_t('water', 'jrb_textures.01800'),
                          brick=_t('water', 'jrb_textures.00800'), hard=_t('water', 'jrb_textures.07800'),
                          lip=None, edge=(10, 20, 40), sky='clouds', tint=(40, 90, 190), env=1, music='Underwater'),
    'CoolCoolMountain': dict(label="Cool, Cool Mountain", top=_t('snow', 'ccm_textures.08800'),
                             fill=_t('snow', 'ccm_textures.03800'), brick=_t('snow', 'ccm_textures.08000'),
                             hard=_t('snow', 'ccm_textures.02800'), lip=(240, 248, 255), edge=(20, 24, 40),
                             sky='ccm', music='Snow'),
    'BigBoosHaunt': dict(label="Big Boo's Haunt", top=_t('spooky', 'bbh_textures.08000'), fill=_t('spooky', 'bbh_textures.01800'),
                         brick=_t('spooky', 'bbh_textures.05000'), hard=_t('spooky', 'bbh_textures.04800'),
                         lip=None, edge=(12, 8, 16), sky='bbh', music='Ghosthouse'),
    'HazyMazeCave': dict(label="Hazy Maze Cave", top=_t('cave', 'hmc_textures.01800'), fill=_t('cave', 'hmc_textures.05800'),
                         brick=_t('cave', 'hmc_textures.07800'), hard=_t('cave', 'hmc_textures.08800'),
                         lip=None, edge=(14, 10, 8), sky=None, wall=_t('cave', 'hmc_textures.0A800'), wall_k=0.35,
                         music='Underground'),
    'LethalLavaLand': dict(label="Lethal Lava Land", top=_t('fire', 'lll_textures.05800'), fill=_t('fire', 'lll_textures.03000'),
                           brick=_t('fire', 'lll_textures.04800'), hard=_t('fire', 'lll_textures.01000'),
                           lip=None, edge=(30, 10, 6), sky='bitfs', music='Castle'),
    'ShiftingSandLand': dict(label="Shifting Sand Land", top=_l('ssl', 2), fill=_t('generic', 'bob_textures.02800'),
                             brick=_l('ssl', 3), hard=_t('generic', 'bob_textures.0A800'), lip=(250, 226, 150),
                             edge=(70, 46, 20), sky='ssl', music='Athletic'),
    'DireDireDocks': dict(label="Dire, Dire Docks", top=_t('water', 'jrb_textures.02800'), fill=_t('water', 'jrb_textures.0A000'),
                          brick=_l('ddd', 2), hard=_t('water', 'jrb_textures.07800'), lip=None, edge=(6, 14, 34),
                          sky='water', tint=(20, 50, 150), env=1, music='Underwater'),
    'SnowmansLand': dict(label="Snowman's Land", top=_l('sl', 4), fill=_t('snow', 'ccm_textures.03800'),
                         brick=_t('snow', 'ccm_textures.05000'), hard=_l('sl', 2), lip=(250, 252, 255),
                         edge=(20, 30, 50), sky='ccm', music='Snow'),
    'WetDryWorld': dict(label="Wet-Dry World", top=_t('grass', 'wf_textures.07000'), fill=_t('grass', 'wf_textures.08000'),
                        brick=_l('wdw', 1), hard=_l('wdw', 0), lip=None, edge=(30, 26, 20), sky='wdw', music='Overworld'),
    'TallTallMountain': dict(label="Tall, Tall Mountain", top=_l('ttm', 5), fill=_t('mountain', 'ttm_textures.03800'),
                             brick=_t('mountain', 'ttm_textures.08800'), hard=_t('mountain', 'ttm_textures.04000'),
                             lip=(110, 190, 60), edge=(50, 30, 16), sky='water', music='Athletic'),
    'TinyHugeIsland': dict(label="Tiny-Huge Island", top=_t('grass', 'wf_textures.05800'), fill=_t('grass', 'wf_textures.04800'),
                           brick=_t('grass', 'wf_textures.03000'), hard=_t('grass', 'wf_textures.08800'),
                           lip=(140, 230, 80), edge=(40, 24, 12), sky='water', music='Overworld'),
    'TickTockClock': dict(label="Tick Tock Clock", top=_t('machine', 'ttc_textures.06800'), fill=_t('machine', 'ttc_textures.08400'),
                          brick=_t('machine', 'ttc_textures.07000'), hard=_t('machine', 'ttc_textures.05000'),
                          lip=None, edge=(30, 24, 8), sky=None, wall=_t('machine', 'ttc_textures.02800'), wall_k=0.45,
                          music='Castle'),
    'RainbowRide': dict(label="Rainbow Ride", top=_t('sky', 'rr_textures.01800'), fill=_t('sky', 'rr_textures.01000'),
                        brick=_t('sky', 'rr_textures.03000'), hard=_t('sky', 'rr_textures.07800'), lip=None,
                        edge=(40, 40, 50), sky='cloud_floor', music='AirShip'),
    'CastleGrounds': dict(label="Castle Grounds", top=_t('outside', 'castle_grounds_textures.03800'),
                          fill=_t('outside', 'castle_grounds_textures.00000'),
                          brick=_t('outside', 'castle_grounds_textures.06800'),
                          hard=_t('outside', 'castle_grounds_textures.00800'), lip=(120, 240, 70), edge=(30, 30, 40),
                          sky='water', music='Overworld'),
    'PeachsCastle': dict(label="Peach's Castle", top=_t('inside', 'inside_castle_textures.05000'),
                         fill=_t('inside', 'inside_castle_textures.03000'), brick=_t('inside', 'inside_castle_textures.03800'),
                         hard=_t('inside', 'inside_castle_textures.04000'), lip=None, edge=(40, 20, 16), sky=None,
                         wall=_t('inside', 'inside_castle_textures.0A000'), wall_k=0.8, wall_flat=True, music='Castle'),
    'BowserInTheDarkWorld': dict(label="Bowser in the Dark World", top=_l('bitdw', 1), fill=_l('bitdw', 0),
                                 brick=_t('sky', 'rr_textures.01000'), hard=_t('sky', 'rr_textures.07800'), lip=None,
                                 edge=(10, 20, 30), sky='bidw', music='Castle'),
    'BowserInTheFireSea': dict(label="Bowser in the Fire Sea", top=_t('fire', 'lll_textures.06000'),
                               fill=_t('fire', 'lll_textures.02000'), brick=_t('fire', 'lll_textures.04800'),
                               hard=_t('fire', 'lll_textures.01000'), lip=None, edge=(30, 14, 10), sky='bitfs', music='Castle'),
    'BowserInTheSky': dict(label="Bowser in the Sky", top=_l('bits', 0), fill=_t('sky', 'rr_textures.00800'),
                           brick=_t('sky', 'rr_textures.01000'), hard=_t('sky', 'rr_textures.07800'), lip=None,
                           edge=(30, 20, 40), sky='bits', music='AirShip'),
}

# Themes the SM64 style lacks (other styles' names, old levels) -> its closest course: lower-case keyword found in the
# theme name, first match wins; anything else is Bob-omb Battlefield (StyleCatalog::canonical, "MvrThemeMap").
THEME_MAP = [
    ('underwater', 'JollyRogerBay'), ('water', 'JollyRogerBay'), ('sea', 'DireDireDocks'), ('ocean', 'DireDireDocks'),
    ('sunken', 'DireDireDocks'), ('ghost', 'BigBoosHaunt'), ('haunt', 'BigBoosHaunt'), ('spook', 'BigBoosHaunt'),
    ('airship', 'BowserInTheSky'), ('sky', 'RainbowRide'), ('cloud', 'RainbowRide'), ('athletic', 'WhompsFortress'),
    ('snow', 'CoolCoolMountain'), ('ice', 'SnowmansLand'), ('frozen', 'SnowmansLand'), ('winter', 'CoolCoolMountain'),
    ('desert', 'ShiftingSandLand'), ('sand', 'ShiftingSandLand'), ('beach', 'ShiftingSandLand'),
    ('lava', 'LethalLavaLand'), ('volcano', 'LethalLavaLand'), ('fire', 'BowserInTheFireSea'),
    ('castle', 'BowserInTheFireSea'), ('fortress', 'WhompsFortress'), ('tower', 'WhompsFortress'),
    ('underground', 'HazyMazeCave'), ('cave', 'HazyMazeCave'), ('mine', 'HazyMazeCave'), ('dungeon', 'HazyMazeCave'),
    ('clock', 'TickTockClock'), ('factory', 'TickTockClock'), ('machine', 'TickTockClock'),
    ('mountain', 'TallTallMountain'), ('hill', 'TallTallMountain'), ('forest', 'TinyHugeIsland'),
    ('jungle', 'TinyHugeIsland'), ('island', 'TinyHugeIsland'), ('night', 'BowserInTheDarkWorld'),
    ('dark', 'BowserInTheDarkWorld'), ('space', 'BowserInTheDarkWorld'), ('city', 'WetDryWorld'), ('town', 'WetDryWorld'),
    ('house', 'PeachsCastle'), ('inside', 'PeachsCastle'),
]
DEFAULT_THEME = 'BobombBattlefield'


def tiles(k=1, theme=DEFAULT_THEME):
    """A theme's tile set; k=2 is the HD (@2x) version - 32 px tiles straight from the N64 textures, same layout."""
    th = THEMES[theme]
    T = 16 * k
    top = _tex(th['top'], T, sat=1.25 if th['lip'] else 1.1)
    dirt_in = _tex(th['fill'], T, con=1.0)
    checker = _tex(th['brick'], T, sat=1.1)
    stone = _tex(th['hard'], T)
    sheet = Image.new('RGBA', (16 * T, 16 * T), (0, 0, 0, 0))
    dark = th['edge'] + (255,)
    E = T - 1

    def ground(role):
        im = dirt_in.copy()
        if 'top' in role:
            im.paste(top.crop((0, 0, T, 6 * k)), (0, 0))
            d = ImageDraw.Draw(im)
            if th['lip']:
                for x in range(16):                 # ragged grass / snow lip (BoB's hill edge)
                    if x % 3 != 1:
                        d.rectangle([x * k, 6 * k, x * k + k - 1, 7 * k - 1], fill=top.getpixel((x * k, 6 * k - 1)))
                d.rectangle([0, 0, E, k - 1], fill=th['lip'] + (255,))
            else:                                   # a lit top edge and a dark seam under the surface strip
                d.rectangle([0, 0, E, k - 1], fill=(255, 255, 255, 70))
                d.rectangle([0, 6 * k, E, 6 * k + k - 1], fill=(0, 0, 0, 90))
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


# ----------------------------------------------------------------------------------- the rest of the tile sheet
# Tiles 64 has no art for (pipes, platforms, gimmick blocks) keep the base sheet's SHAPE and shading but get 64's
# textures: never SMB colours (Anthony: no SMB art in this style). Tile ids from the Demo's Tile sheets.
PIPE_TILES = {11, 12, 13, 14, 15, 27, 28, 29, 30, 31, 46, 47, 142, 143, 158, 159}
TOP_TILES = {51, 52, 53, 56, 57, 58, 59, 60, 61, 62, 63, 67, 68, 69, 97, 98, 99, 101, 115, 116, 117, 118, 131, 132,
             133, 134, 147, 148, 149, 150}
BODY_TILES = {8, 9, 10, 22, 23, 24, 25, 26, 38, 39, 40, 41, 42, 54, 55, 70, 71, 72, 73, 74, 75, 76, 77, 78, 79, 86, 87,
              88, 89, 90, 91, 92, 93, 94, 95, 103, 104, 105, 106, 107, 108, 109, 110, 111}
COLOUR_TILES = set(range(176, 184)) | set(range(256, 272))   # ON/OFF and coloured note blocks: keep their colour
WARP_PIPE = 'actors/warp_pipe/warp_pipe_side.rgba16.png'


def _retex(tile, tex, keep_colour=False):
    """tile's alpha and light/dark pattern, tex's colours: out = tex * luminance (scaled so the tile's mid tone = 1)."""
    a = np.asarray(tile).astype(float)
    alpha = a[..., 3:4]
    if alpha.max() == 0:
        return tile
    lum = (a[..., :3] @ np.array([0.299, 0.587, 0.114]))[..., None]
    mid = np.median(lum[alpha[..., 0] > 0]) or 1.0
    shade = (lum / mid).clip(0.25, 1.6)
    t = np.asarray(tex.convert('RGBA')).astype(float)[..., :3]
    rgb = t * shade
    if keep_colour:                         # colour-coded blocks: their own hue, 64's texture detail
        rgb = rgb * 0.45 + a[..., :3] * 0.55
    out = np.concatenate([rgb.clip(0, 255), alpha], -1)
    return Image.fromarray(out.astype(np.uint8), 'RGBA')


def full_tiles(k, theme, base_png):
    """The whole Tile sheet for a theme at k x: the base (Demo) sheet re-skinned with 64 textures, then the course's own
    64 tiles (tiles()) on top."""
    th = THEMES[theme]
    T = 16 * k
    base = Image.open(base_png).convert('RGBA')
    if k != 1:
        base = base.resize((base.width * k, base.height * k), Image.NEAREST)
    texs = {'pipe': _tex(WARP_PIPE, T, sat=1.1), 'top': _tex(th['top'], T), 'body': _tex(th['fill'], T),
            'other': _tex(th['hard'], T)}
    out = Image.new('RGBA', base.size, (0, 0, 0, 0))
    cols = base.width // T
    for tid in range((base.height // T) * cols):
        x, y = (tid % cols) * T, (tid // cols) * T
        tile = base.crop((x, y, x + T, y + T))
        if not tile.getbbox():
            continue
        kind = 'pipe' if tid in PIPE_TILES else 'top' if tid in TOP_TILES else 'body' if tid in BODY_TILES else 'other'
        out.alpha_composite(_retex(tile, texs[kind], keep_colour=tid in COLOUR_TILES), (x, y))
    own = tiles(k, theme)
    out.alpha_composite(own.crop((0, 0, min(own.width, out.width), min(own.height, out.height))))
    return out


SEA = 60          # px of sea under the horizon (the kit hides the far layer's bottom 32 px behind the ground)
HORIZON = 122     # skybox row of the horizon (the distant islands sit just above it)


def far_background(k=1, theme=DEFAULT_THEME):
    """The theme's skybox as a 512 x 432 far layer: the panorama with its horizon low on screen, a strip of its lower
    rows down to the ground, and the skybox's own top colour above (so any zoom shows sky, not a gap). A cave (64 has
    no cave skybox) is its rock texture tiled and darkened. k=2: the HD (@2x) layer, filtered smoothly like the N64."""
    th = THEMES[theme]
    W, H = 512 * k, 432 * k
    f = Image.BOX if k == 1 else Image.BICUBIC
    if th['sky'] is None:                                  # indoors: the course's wall texture, tiled
        rock = rom.texture(th['wall']).convert('RGBA').resize((64 * k, 64 * k), Image.BICUBIC)
        rock = ImageEnhance.Brightness(rock).enhance(th.get('wall_k', 0.35))
        im = Image.new('RGBA', (W, H))
        for y in range(0, H, rock.height):
            for x in range(0, W, rock.width):
                im.paste(rock, (x, y))
        if th.get('wall_flat'):
            return im
        a = np.asarray(im).astype(float)                   # darker towards the top, like a cave ceiling
        a[..., :3] *= np.linspace(0.45, 1.0, H)[:, None, None]
        return Image.fromarray(a.clip(0, 255).astype(np.uint8), 'RGBA')
    sky = rom.skybox(th['sky'])                            # 248 x 248 panorama strip
    if th.get('tint'):
        a = np.asarray(sky.convert('RGBA')).astype(float)
        lum = a[..., :3].mean(-1, keepdims=True) / 255.0
        a[..., :3] = a[..., :3] * 0.4 + np.array(th['tint'], float) * (0.35 + 0.5 * lum)
        sky = Image.fromarray(a.clip(0, 255).astype(np.uint8), 'RGBA')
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
    for th in THEMES:
        tiles(1, th).save(os.path.join(OUT, f'Tile{th}.png'))
        far_background(1, th).save(os.path.join(OUT, f'FarBackground{th}.png'))
        tiles(2, th).save(os.path.join(OUT, f'Tile{th}@2x.png'))           # HD: 32 px tiles straight from the N64 textures
        far_background(2, th).save(os.path.join(OUT, f'FarBackground{th}@2x.png'))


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
        print(f'{OUT}: Tile / FarBackground for', ', '.join(THEMES), '+ PowerMeter0-8')
