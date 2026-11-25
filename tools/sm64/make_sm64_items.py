"""SM64 style items: the game's Item.sprite frame layout with 64's own coin, mushrooms, Power Star, heart and key.

    python -I tools/sm64/make_sm64_items.py <Demo 2.1 Resources/Sprite folder>

Writes Item.sprite (the Demo's rects, unchanged), ItemOverworld.png (1x) and ItemOverworld@2x.png (the HD partner, at
HDK x) into tools/sm64/cache/SM64 (env SM64_OUT), plus sm64_items.png (a contact sheet) next to it. Git-ignored.

Frames with a 64 version are painted from your own ROM; every other frame is left EMPTY (never SMB art): the items
that use them are hidden in this style (build_sm64_style.py UnsupportedTypes / SupportedPowerUps). Frame numbers are
game/objects/Item.cpp's: coin 1,13,14 (spin), Mushroom 2, 1UP 3, Star 8-10, key coin 18-21, key 22-25, heart 67-69,
sparkles 32-35. Coins, the 1-up and the heart are flat cards in 64 (billboards), so they are drawn from their textures
with 64's colours; the Power Star and the Bowser key are the 3D models, turning.
"""
import json, os, sys
import numpy as np
from PIL import Image, ImageDraw, ImageEnhance

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import rom, actor  # noqa: E402
from make_sm64_enemies import Shooter, HDK  # noqa: E402

OUT = os.environ.get('SM64_OUT', os.path.join(HERE, 'cache', 'SM64'))
GOLD, RED = (255, 214, 0), (255, 40, 40)   # 64's yellow / red coin colours (the coin texture is grey, tinted in-game)


def _card(tex, size, tint=None, sat=1.0):
    """A 64 texture fitted into size (w, h) keeping its shape, tinted like the game's vertex colour (ia16 coins)."""
    im = rom.texture(tex).convert('RGBA')
    if tint is not None:
        a = np.asarray(im).astype(float)
        a[..., :3] = a[..., :3] / 255.0 * np.array(tint, float)
        im = Image.fromarray(a.clip(0, 255).astype(np.uint8), 'RGBA')
    if sat != 1.0:
        im = ImageEnhance.Color(im).enhance(sat)
    bb = im.getbbox() or (0, 0, im.width, im.height)
    im = im.crop(bb)
    k = min(size[0] / im.width, size[1] / im.height)
    im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS)
    out = Image.new('RGBA', size, (0, 0, 0, 0))
    out.alpha_composite(im, ((size[0] - im.width) // 2, size[1] - im.height))
    return out


def _red_mushroom(im):
    """64 has no Super Mushroom: the 1-up recoloured (green cap -> red), as Mario Maker's 64 look does."""
    a = np.asarray(im).astype(float)
    r, g, b = a[..., 0], a[..., 1], a[..., 2]
    green = (g > r * 1.1) & (g > b * 1.1)
    out = a.copy()
    out[..., 0] = np.where(green, g * 1.1, r)
    out[..., 1] = np.where(green, r * 0.35, g)
    out[..., 2] = np.where(green, b * 0.35, b)
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), 'RGBA')


def _model_frames(folder, geo, size, n, yaws):
    a = actor.Actor(folder, geo)
    s = Shooter(a, (size[0], size[1]), (size[0] // 2, size[1] - 1), size[1] - 1, None, yaw=yaws[0], pitch=0,
                width=size[0] - 1)
    return [s.shot(None, 0, yaw=y) for y in yaws[:n]]


def pictures():
    """frame -> (1x RGBA, HD RGBA) for each frame size; sizes are filled in by sheet()."""
    S = {}
    coin = {'front': 'actors/coin/coin_front.ia16.png', 'tilt': 'actors/coin/coin_tilt_right.ia16.png',
            'side': 'actors/coin/coin_side.ia16.png'}
    S[1] = lambda w, h: _card(coin['front'], (w, h), GOLD)
    S[13] = lambda w, h: _card(coin['tilt'], (w, h), GOLD)
    S[14] = lambda w, h: _card(coin['side'], (w, h), GOLD)
    for f, key in ((18, 'front'), (19, 'tilt'), (20, 'side'), (21, 'tilt')):       # key coins: 64's red coins
        S[f] = (lambda k: lambda w, h: _card(coin[k], (w, h), RED))(key)
    one_up = 'actors/mushroom_1up/1-up_mushroom.rgba16.png'
    S[3] = lambda w, h: _card(one_up, (w, h))
    S[2] = lambda w, h: _red_mushroom(_card(one_up, (w, h)))
    S[67] = lambda w, h: _card('actors/heart/spinning_heart.rgba16.png', (w, h))
    S[68] = lambda w, h: _squeeze(_card('actors/heart/spinning_heart.rgba16.png', (w, h)), 0.6)
    S[69] = lambda w, h: _squeeze(_card('actors/heart/spinning_heart.rgba16.png', (w, h)), 0.25)
    for i, f in enumerate((32, 33, 34, 35)):
        S[f] = (lambda j: lambda w, h: _card(f'actors/sparkle_animation/sparkle_animation_{j}.ia16.png', (w, h),
                                             (255, 255, 230)))(i)
    return S


def _squeeze(im, k):
    """The heart turning: narrower, centred."""
    w = max(1, round(im.width * k))
    s = im.resize((w, im.height), Image.LANCZOS)
    out = Image.new('RGBA', im.size, (0, 0, 0, 0))
    out.alpha_composite(s, ((im.width - w) // 2, 0))
    return out


def sheet(demo_sprite_dir):
    meta = json.load(open(os.path.join(demo_sprite_dir, 'Item.sprite'), encoding='utf-8-sig'))
    rects = [tuple(map(int, f['Rect'].split())) for f in meta['Frames']]
    W = max(r[2] for r in rects) + 1
    H = max(r[3] for r in rects) + 1
    px = Image.new('RGBA', (W, H), (0, 0, 0, 0))
    hd = Image.new('RGBA', (W * HDK, H * HDK), (0, 0, 0, 0))
    pics = pictures()
    done = []
    for f, make in pics.items():
        x0, y0, x1, y1 = rects[f]
        w, h = x1 - x0, y1 - y0
        big = make(w * HDK, h * HDK)
        hd.alpha_composite(big, (x0 * HDK, y0 * HDK))
        px.alpha_composite(big.resize((w, h), Image.BOX), (x0, y0))
        done.append(f)
    # the turning 3D ones: Power Star (Super Star 8-10, sparkle star 15) and the Bowser key (22-25)
    star = {f: rects[f] for f in (8, 9, 10, 15)}
    for (f, (x0, y0, x1, y1)), yaw in zip(star.items(), (0, 40, 80, 0)):
        w, h = x1 - x0, y1 - y0
        s = Shooter(actor.Actor('star', 'star_geo'), (w, h), (w // 2, h - 1), h - 1, None, yaw=yaw, pitch=0, width=w - 1)
        a, b = s.shot(None, 0)
        px.alpha_composite(a, (x0, y0)); hd.alpha_composite(b, (x0 * HDK, y0 * HDK)); done.append(f)
    key = actor.Actor('bowser_key', 'bowser_key_geo')
    for f, yaw in zip((22, 23, 24, 25), (30, 50, 70, 50)):
        x0, y0, x1, y1 = rects[f]
        w, h = x1 - x0, y1 - y0
        s = Shooter(key, (w, h), (w // 2, h - 1), h - 1, None, yaw=yaw, pitch=0, width=w - 1)
        a, b = s.shot(None, 0)
        px.alpha_composite(a, (x0, y0)); hd.alpha_composite(b, (x0 * HDK, y0 * HDK)); done.append(f)
    os.makedirs(OUT, exist_ok=True)
    px.save(os.path.join(OUT, 'ItemOverworld.png'))
    hd.save(os.path.join(OUT, 'ItemOverworld@2x.png'))
    with open(os.path.join(OUT, 'Item.sprite'), 'w', encoding='utf-8', newline='\n') as fh:
        json.dump(meta, fh, indent='\t')
    # contact sheet: the painted frames, 4x, numbered
    S = 4
    cs = Image.new('RGBA', (len(done) * (20 * S + 8) + 8, 20 * S + 24), (92, 148, 252, 255))
    d = ImageDraw.Draw(cs)
    for i, f in enumerate(sorted(done)):
        x0, y0, x1, y1 = rects[f]
        c = hd.crop((x0 * HDK, y0 * HDK, x1 * HDK, y1 * HDK)).resize(((x1 - x0) * S, (y1 - y0) * S), Image.LANCZOS)
        cs.alpha_composite(c, (8 + i * (20 * S + 8), 18)); d.text((8 + i * (20 * S + 8), 2), str(f), fill=(0, 0, 0, 255))
    p = os.path.join(os.path.dirname(OUT), 'sm64_items.png')
    cs.save(p)
    return sorted(done), p


def hud_sheet(demo_sprite_dir):
    """The Demo's Hud.png / Hud.sprite with 64's HUD icons in their frames: coin 12-14 (texture_hud_char_coin, then the
    coin turning) and Mario's head 25 (texture_hud_char_mario_head). Used by styles with "MvrOwnHud" (LevelViewer)."""
    meta = json.load(open(os.path.join(demo_sprite_dir, 'Hud.sprite'), encoding='utf-8-sig'))
    rects = [tuple(map(int, f['Rect'].split())) for f in meta['Frames']]
    im = Image.open(os.path.join(demo_sprite_dir, 'Hud.png')).convert('RGBA')
    icons = {12: _card('textures/segment2/segment2.05800.rgba16.png', (24, 32)),
             13: _card('actors/coin/coin_tilt_right.ia16.png', (24, 32), GOLD),
             14: _card('actors/coin/coin_side.ia16.png', (24, 32), GOLD),
             25: _card('textures/segment2/segment2.05A00.rgba16.png', (48, 48))}
    for f, pic in icons.items():
        x0, y0, x1, y1 = rects[f]
        im.paste((0, 0, 0, 0), (x0, y0, x1, y1))
        im.alpha_composite(pic.resize((x1 - x0, y1 - y0), Image.LANCZOS), (x0, y0))
    os.makedirs(OUT, exist_ok=True)
    im.save(os.path.join(OUT, 'Hud.png'))
    with open(os.path.join(OUT, 'Hud.sprite'), 'w', encoding='utf-8', newline='\n') as fh:
        json.dump(meta, fh, indent='\t')
    return im


if __name__ == '__main__':
    frames, p = sheet(sys.argv[1])
    print(f'Item: {len(frames)} frames painted {frames}; contact sheet {p}')
    hud_sheet(sys.argv[1])
    print('Hud: 64 coin and Mario head icons')
