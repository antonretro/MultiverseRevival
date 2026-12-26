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
    'Beam Slow': ('Futuristic Frenzy', 'SlowOn'), 'Beam Fast': ('Futuristic Frenzy', 'FastOn'), 'Electric Face': ('Futuristic Frenzy', 'ElectricFace'),
    'Hive Barrel': ('Honeycomb Hustle & Buzzle', 'HiveBarrel'), 'Bee': ('Honeycomb Hustle & Buzzle', 'Bee'),
    'Biting Plant 1': ('Prehistoric Panic', 'Plant1'), 'Biting Plant 2': ('Prehistoric Panic', 'Plant2'), 'Biting Plant 3': ('Prehistoric Panic', 'Plant3'),
    'Flower 1': ('Prehistoric Panic', 'Flower1'), 'Flower 2': ('Prehistoric Panic', 'Flower2'), 'Flower 3': ('Prehistoric Panic', 'Flower3'),
    'Dinosaur': ('Prehistoric Panic', 'Dinosaur'), 'Baby Dinosaur': ('Prehistoric Panic', 'Baby'), 'Dinosaur Egg': ('Prehistoric Panic', 'Egg'),
    'Blue Butterfly': ('Prehistoric Panic', 'BlueButterfly'), 'Green Butterfly': ('Prehistoric Panic', 'GreenButterfly'),
    'Pit Goomba': ('The Pit of 100', 'PitGoomba'), 'Pit Red Goomba': ('The Pit of 100', 'PitRedGoomba')}


def stage(folder, name):
    p = next(f for f in Path(folder).glob('*.sfmb_map') if f.stem.replace(' (recreation)', '') == name)
    b = p.read_bytes()
    return msgpack.unpackb(b[b.index(b'|') + 1:], strict_map_key=False)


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
        blob = lambda o: o.decode('ascii')
        (out / f'{shown}.json').write_text(json.dumps({'Maker': d.get('Creator', ''), 'Templates': [kinds[k] for k in take], 'Texture': [pics[p] for p in art]}, default=blob), encoding='utf-8')
    (out / 'index.json').write_text(json.dumps({'Enemies': sorted(SHELF)}), encoding='utf-8')
    print(len(SHELF), 'creatures,', sum(f.stat().st_size for f in out.glob('*.json')) // 1024, 'KB')


if __name__ == '__main__':
    main(*sys.argv[1:3])
