"""The unique creatures of the rebuilt stages as a shelf for every level: Resources/EnemyLibrary/<name>.json + index.json
(the editor's "Creatures" group). Each file carries the creature, the ones it turns into, and its pictures.

    python library.py <folder with the stages> <data folder>"""
import json, sys
from pathlib import Path
import msgpack

# shown name -> (stage, creature it starts as)
SHELF = {
    'Glass Pokey Head': ('A Pane in the Glass', 'GlassPokeyHead'), 'Glass Pokey Spikes': ('A Pane in the Glass', 'GlassPokeySpikes'),
    'Glass Pokey Ring': ('A Pane in the Glass', 'GlassPokeyRing'), 'White Pokey Head': ('A Pane in the Glass', 'WhitePokeyHead'),
    'White Pokey Ball': ('A Pane in the Glass', 'WhitePokeyBall'), 'Candle Guy': ('A Pane in the Glass', 'CandleGuy'),
    'Lava Column': ('Caliente Cavern', 'LavaColumn'), 'Bony Goomba': ('Caliente Cavern', 'BonyGoomba'),
    'Falling Leaf': ('Cinnamon Timbers', 'Leaf'),
    'Ice Flame': ('Emerging Emergency', 'IceFlame'), 'Ice Flame Wall': ('Emerging Emergency', 'IceFlameWall'),
    'Spike Ball': ('Emerging Emergency', 'SpikeBall'), 'Ice Spike': ('Emerging Emergency', 'IceSpike'),
    'Electric Beam Slow': ('Futuristic Frenzy', 'SlowOn'),
    'Electric Beam Fast': ('Futuristic Frenzy', 'FastOn'),
    'Tall Beam': ('Futuristic Frenzy', 'TallBeam'),
    'Amp': ('Futuristic Frenzy', 'Amp'),
    'Shocked Amp': ('Futuristic Frenzy', 'ShockedAmp'),
    'Rail Lift': ('Futuristic Frenzy', 'RailLift'),
    'Hive Barrel': ('Honeycomb Hustle & Buzzle', 'HiveBarrel'),
    'Stingby': ('Honeycomb Hustle & Buzzle', 'Stingby'),
    'Stingby Far': ('Honeycomb Hustle & Buzzle', 'StingbyFar'),
    'Big Stingby': ('Honeycomb Hustle & Buzzle', 'BigStingby'),
    'Hive Hound': ('Honeycomb Hustle & Buzzle', 'HiveHound'),
    'Baby Rex': ('Prehistoric Panic', 'BabyRex'),
    'Rex Egg': ('Prehistoric Panic', 'RexEgg'),
    'Bouncy Flower': ('Prehistoric Panic', 'BouncyFlower'),
    'Bouncy Flower Pink': ('Prehistoric Panic', 'BouncyFlowerPink'),
    'Floating Flower': ('Prehistoric Panic', 'FloatingFlower'),
    'Pokey Piranha': ('Prehistoric Panic', 'PokeyPiranha'),
    'Pokey Piranha Tall': ('Prehistoric Panic', 'PokeyPiranhaTall'),
    'Blue Butterfly': ('Prehistoric Panic', 'BlueButterfly'),
    'Green Butterfly': ('Prehistoric Panic', 'GreenButterfly'),
    'Jolly Goomba': ('Peppermint Peak', 'JollyGoomba'), 'Green Ornament': ('Peppermint Peak', 'GreenOrnamentSide'),
    'Green Ornament Up and Down': ('Peppermint Peak', 'GreenOrnamentUp'), 'Red Ornament': ('Peppermint Peak', 'RedOrnamentSide'),
    'Red Ornament Up and Down': ('Peppermint Peak', 'RedOrnamentUp'), 'Glowing Snowflake': ('Peppermint Peak', 'Snowflake0'),
    'Big Glowing Snowflake': ('Peppermint Peak', 'Snowflake0Big'),
    'Curly Vine': ('Malicious Mangrove', 'CurlyVine'), 'Blue Wisp': ('Malicious Mangrove', 'BlueWisp'),
    'Orange Wisp': ('Malicious Mangrove', 'OrangeWisp'), 'Night Bud': ('Malicious Mangrove', 'NightBud'),
    'Sleeping Wisp': ('Malicious Mangrove', 'SleepingWisp'),
    'Big Fire Face': ('Boney Badlands', 'Big Fire Face'), 'Ceiling Flame': ('Boney Badlands', 'Ceiling Flame'),
    'Rising Blaster': ('Boney Badlands', 'Blaster 47-78 5.6'), 'Giant Rising Blaster': ('Boney Badlands', 'Giant Blaster 0-127 5.3'),
    'Rising Cannon': ('Boney Badlands', 'Cannon 44-76 5.5'), 'Giant Blaster Head': ('Boney Badlands', 'Giant Blaster Head'),
    'Bullet Blaster': ('Boney Badlands', 'Bullet Blaster 64-96 5.8'),
    'Smiling Amp': ('Gravity Insanity', 'Amp'), 'Giant Smiling Amp': ('Gravity Insanity', 'Giant Amp'),
    'Gliding Fire Bar': ('Ventilation Venture', 'Standing Fire Bar 5 80 50'), 'Tall Gliding Fire Bar': ('Ventilation Venture', 'Standing Fire Bar 19 38 50'),
    'Rising Fire Bar': ('Ventilation Venture', 'Rising Fire Bar 11'), 'Lying Fire Bar': ('Ventilation Venture', 'Lying Fire Bar 11 up and down'),
    'Giant Boo': ('Mirrored Mansion', 'Giant Boo'), 'Giant Dry Bones': ('Until Death Do Us Part', 'Giant Dry Bones'),
    'Angry Red Goomba': ('The Pit of 100', 'PitRedGoomba')}


def stage(folder, name):
    p = next(f for f in Path(folder).glob('*.sfmb_map') if f.stem.replace(' (recreation)', '') == name)
    b = p.read_bytes()
    return msgpack.unpackb(b[b.index(b'|') + 1:], strict_map_key=False)


def no_soil(t):
    """the flowers stand in soil in their stage; on the shelf only the flower itself"""
    import numpy as np
    from scipy import ndimage as nd
    from crisp import unpack, repack
    a = unpack(t); c = a[..., :3].astype(int); lit = (a[..., 3] == 0) | (c.sum(2) > 170); p = np.pad(lit, 1, constant_values=True); lb, _ = nd.label(p)
    out = (lb == lb[0, 0])[1:-1, 1:-1]; k, n = nd.label(~out, np.ones((3, 3))); big = 1 + int(np.argmax(nd.sum(~out, k, range(1, n + 1))))
    a[k != big] = 0; ys, xs = np.nonzero(a[..., 3]); t = dict(t); repack(t, a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]); return t


def no_strip(t):
    """the egg lay on soil: its last rows"""
    import numpy as np
    from crisp import unpack, repack
    a = unpack(t); r, g, b = (a[-4:, :, i].astype(int) for i in range(3)); a[-4:][(r > b + 40) & (g > b + 15)] = 0
    ys, xs = np.nonzero(a[..., 3]); t = dict(t); repack(t, a[ys.min():ys.max() + 1, xs.min():xs.max() + 1]); return t


def short_string(t):
    """in its stage the string reaches up to the ceiling; on the shelf the ornament hangs on a short one"""
    from crisp import unpack, repack
    t = dict(t); repack(t, unpack(t)[-96:]); return t


def names(t):  # every template or picture a creature's options point to
    for k, v in t.items():
        if isinstance(v, str) and k != 'ID':
            yield from (s.strip() for s in v.split(','))


def main(src, data):
    out = Path(data) / 'Resources' / 'EnemyLibrary'; out.mkdir(parents=True, exist_ok=True); open_ = {}
    for shown, (st, first) in SHELF.items():
        d = open_.setdefault(st, None) or open_.__setitem__(st, stage(src, st)) or open_[st]
        kinds = {t['ID']: t for t in d['CustomEnemyTemplate']}; pics = {t['ID']: t for t in d['Texture']}; take, i = [first], 0
        while i < len(take):
            take += [n for n in dict.fromkeys(names(kinds[take[i]])) if n in kinds and n not in take]; i += 1
        art = [p for p in dict.fromkeys(n for k in take for n in names(kinds[k])) if p in pics]
        assert art, shown
        if 'Ornament' in shown:
            pics = {k: short_string(t) if k in art else t for k, t in pics.items()}
        blob = lambda o: o.decode('ascii')
        if st in ('Boney Badlands', 'Ventilation Venture'):                                   # its names carry measures: the creature gets the shown name
            def clean(o): return {k: v.replace(first, shown) if isinstance(v, str) and k != 'Data' else v for k, v in o.items()}
            kinds, pics, take, art = {k.replace(first, shown): clean(kinds[k]) for k in take}, {p.replace(first, shown): clean(pics[p]) for p in art}, [k.replace(first, shown) for k in take], [p.replace(first, shown) for p in art]
        (out / f'{shown}.json').write_text(json.dumps({'Maker': d.get('Creator', ''), 'Templates': [kinds[k] for k in take], 'Texture': [pics[p] for p in art]}, default=blob), encoding='utf-8')
    for f in out.glob('*.json'):
        if f.stem not in SHELF and f.stem != 'index': f.unlink()         # made here earlier, no longer on the shelf
    (out / 'index.json').write_text(json.dumps({'Enemies': sorted(SHELF)}), encoding='utf-8')
    print(len(SHELF), 'creatures,', sum(f.stat().st_size for f in out.glob('*.json')) // 1024, 'KB')


if __name__ == '__main__':
    main(*sys.argv[1:3])
