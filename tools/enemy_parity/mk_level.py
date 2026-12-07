"""Tiny test levels for the enemy side-by-side checks (original Demo 2.1 vs Revival).

  python -I tools/enemy_parity/mk_level.py <scenario> <out.sfmb_map> [enemy_type ...]

Arena: see arena() (Mario in a closet at the left, one-screen enemy zone with a wall on its left and a pit).
Scenarios choose where the enemy goes. No Nintendo data: only the map JSON keys, written from scratch.
"""
import sys, zlib, base64, struct
import os
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', 'recovery', 'tools'))
import sfmb_map

W, H = 256, 16
GROUND, HARD = 121, 6

def blank():
    return [0] * (W * H)

def put(t, col, row, v):
    t[row * W + col] = v

def arena(pit=(17, 21), ground_to=90):
    """Mario's closet is cols 0-3 behind a 6-high wall at col 4 (the original walks Mario right by itself at the start);
    the enemy zone is cols 5-25 (one screen), a pit at cols 17-20, ground on to col 90."""
    t = blank()
    for c in range(0, ground_to):
        if pit[0] <= c < pit[1]:
            continue
        for r in (13, 14, 15):
            put(t, c, r, GROUND)
    for r in range(6, 13):
        put(t, 4, r, HARD)
    return t

def encode(t):
    return base64.b64encode(zlib.compress(struct.pack('<%dH' % len(t), *t))).decode()

def level(title, t, enemies, start=None, items=(), objs=()):
    return {
        'BackgroundColor': -9401345, 'CanGoBack': False, 'Creator': 'parity', 'CustomEnemyTemplate': None,
        'Design': dict({'Camera': {'X': 0.0, 'Y': 0.0}}, **({'PlayBot': {'X': start[0], 'Y': start[1]}} if start else {})),
        'Enemy': [{'Type': ty, 'X': float(x), 'Y': float(y)} for ty, x, y in enemies],
        'EventObject': [], 'Helmet': None, 'InitialShape': -1, 'Item': list(items),
        'MapObject': list(objs), 'NextStageName': '', 'SubStage': None, 'Texture': None, 'Theme': 'Overworld',
        'TileData': encode(t), 'Title': title, 'Vehicle': None, 'Version': "Neoarc's Mario Map v2.4",
    }

def scenario(name, types):
    ty = types[0] if types else 3001
    t = arena()
    if name == 'walk':       # one enemy at col 10: walks left to the wall, back right to the pit
        return level(name, t, [(ty, 10 * 16 + 8, 208)])
    if name == 'open':       # no closet wall, Mario free at the left, enemy at col 14
        t = blank()
        for c in range(0, 90):
            if 17 <= c < 21: continue
            for r in (13, 14, 15): put(t, c, r, GROUND)
        return level(name, t, [(ty, 14 * 16 + 8, 208)])
    if name == 'near':       # like open, enemy at col 8 (Mario hops in place and the enemy walks under him)
        t = blank()
        for c in range(0, 90):
            if 17 <= c < 21: continue
            for r in (13, 14, 15): put(t, c, r, GROUND)
        return level(name, t, [(ty, 8 * 16 + 8, 208)])
    if name == 'stomp':      # Mario starts high above col 10 and falls on the enemy placed under him
        return level(name, t, [(ty, 10 * 16 + 8, 208)], start=(10 * 16 - 12.0, 100.0))
    if name == 'stompwall':  # same, Mario drops onto the enemy and then stays: shows what the stomped enemy does
        return level(name, t, [(ty, 10 * 16 + 8, 208)], start=(10 * 16 + 8.0, 150.0))
    raise SystemExit('unknown scenario ' + name)

if __name__ == '__main__':
    name, out = sys.argv[1], sys.argv[2]
    sfmb_map.save_bjson(scenario(name, [int(a) for a in sys.argv[3:]]), out)
    print('wrote', out)
