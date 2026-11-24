"""Makes data/ours/WorldMap/classic.json: the Classic Adventure world map (ours), one island per world, in a Super Mario
Bros. Deluxe style arrangement of our own. Run once to (re)make the layout; after that the JSON is the source and can be
edited by hand (format: game/levels/WorldMap.h).

  python -I tools/worldmap/make_classic_map.py [--out data/ours/WorldMap/classic.json]

Per world: Start -> x-1 -> x-2 -> x-3 -> castle x-4, a Toad house off x-2, and (worlds 1-7) a pipe on a small island
across a bridge that leads to the next world's start. Paths open by SMW-style events: clearing a node reveals the
paths it unlocks. Three node arrangements, picked per world, and seeded wobble on the island's edges.
"""
import argparse
import json
import os
import random

W, H = 26, 13  # cells of 16 px: 416 x 208 under a 32 px HUD

# (start, x-1, x-2, x-3, castle, toad) cells per arrangement; the pipe islet is always at the right.
LAYOUTS = [
    {'start': (2, 8), 'l1': (6, 8), 'l2': (6, 4), 'l3': (12, 4), 'l4': (17, 7), 'toad': (9, 2)},
    {'start': (2, 4), 'l1': (6, 4), 'l2': (10, 7), 'l3': (14, 4), 'l4': (18, 7), 'toad': (10, 9)},
    {'start': (2, 6), 'l1': (5, 3), 'l2': (10, 3), 'l3': (10, 8), 'l4': (17, 8), 'toad': (14, 3)},
]
PIPE = (23, 7)


def lpath(a, b, vertical_first):
    """Cells strictly between a and b along an L (horizontal then vertical, or the other way)."""
    (ax, ay), (bx, by) = a, b
    cells = []
    if vertical_first:
        corner = (ax, by)
    else:
        corner = (bx, ay)
    def line(p, q):
        (px, py), (qx, qy) = p, q
        out = []
        if px == qx:
            step = 1 if qy > py else -1
            out = [(px, y) for y in range(py + step, qy + step, step)] if py != qy else []
        else:
            step = 1 if qx > px else -1
            out = [(x, py) for x in range(px + step, qx + step, step)]
        return out
    cells = line(a, corner) + line(corner, b)
    return [c for c in cells if c != b]


def make_world(w, rnd):
    lay = LAYOUTS[(w - 1) % 3]
    last = w == 8
    grid = [['~'] * W for _ in range(H)]
    # Main island: columns 1..19, rows top..bottom with a seeded wobble.
    top, bottom, run = 2, 9, 0
    for x in range(1, 20):
        if run <= 0:  # the edges move in runs of 3-6 columns, so the coast and cliffs read as shapes, not noise
            top, bottom, run = 2 + rnd.randrange(2), 9 - rnd.randrange(2), rnd.randrange(3, 7)
        run -= 1
        if x in (1, 19):
            top, bottom = top + 1, bottom - 1
        for y in range(max(1, top), bottom + 1):
            grid[y][x] = 'g'
    if not last:  # the pipe islet
        for x in range(22, 25):
            for y in range(PIPE[1] - 1, PIPE[1] + 2):
                grid[y][x] = 'g'
    nodes = [
        {'Id': 'start', 'Type': 'Start', 'X': lay['start'][0], 'Y': lay['start'][1]},
        {'Id': '%d-1' % w, 'Type': 'Level', 'Course': '%d-1' % w, 'X': lay['l1'][0], 'Y': lay['l1'][1]},
        {'Id': '%d-2' % w, 'Type': 'Level', 'Course': '%d-2' % w, 'X': lay['l2'][0], 'Y': lay['l2'][1]},
        {'Id': '%d-3' % w, 'Type': 'Level', 'Course': '%d-3' % w, 'X': lay['l3'][0], 'Y': lay['l3'][1]},
        {'Id': '%d-4' % w, 'Type': 'Castle', 'Course': '%d-4' % w, 'X': lay['l4'][0], 'Y': lay['l4'][1]},
        {'Id': 'toad', 'Type': 'ToadHouse', 'X': lay['toad'][0], 'Y': lay['toad'][1]},
    ]
    if w > 1:
        nodes[0]['To'] = '%d:pipe' % (w - 2)  # back to the world before
    if not last:
        nodes.append({'Id': 'pipe', 'Type': 'Pipe', 'X': PIPE[0], 'Y': PIPE[1], 'To': '%d:start' % w})
    pos = {n['Id']: (n['X'], n['Y']) for n in nodes}
    s, a, b, c, d = 'start', '%d-1' % w, '%d-2' % w, '%d-3' % w, '%d-4' % w
    links = [('p1', s, a, None, False), ('p2', a, b, a, True), ('p3', b, c, b, False), ('p4', c, d, c, True),
             ('pt', b, 'toad', b, False)]
    if not last:
        links.append(('p5', d, 'pipe', d, False))
    paths = []
    for pid, f, t, unlock, vfirst in links:
        cells = lpath(pos[f], pos[t], vfirst)
        p = {'Id': pid, 'From': f, 'To': t, 'Cells': [list(cc) for cc in cells]}
        if unlock:
            p['Unlock'] = {'Node': unlock, 'Exit': 'Normal'}
        paths.append(p)
    # Paths and nodes stand on grass, except the bridge cells between the island and the pipe islet.
    used = set(pos.values())
    for p in paths:
        for x, y in p['Cells']:
            used.add((x, y))
            if not (20 <= x <= 21):
                grid[y][x] = 'g'
    for x, y in pos.values():
        grid[y][x] = 'g'
    # Cliffs: two rows under the lowest grass of every column (SMB Deluxe's striped island sides).
    for x in range(W):
        ys = [y for y in range(H) if grid[y][x] == 'g']
        if not ys:
            continue
        for y in range(max(ys) + 1, min(H, max(ys) + 3)):
            if grid[y][x] == '~':
                grid[y][x] = 'c'
    # Decor: a big hill and two small ones on free grass, rocks in open water.
    decor = []
    def free(x, y, wd, ht):
        return all(0 <= x + i < W and 0 <= y + j < H and grid[y + j][x + i] == 'g' and (x + i, y + j) not in used
                   and all(abs(x + i - ux) + abs(y + j - uy) > 1 for ux, uy in used)
                   for i in range(wd) for j in range(ht))
    tries = 0
    for kind, wd, ht, want in (('HillBig', 2, 2, 1), ('HillSmall', 1, 2, 2)):
        placed = 0
        while placed < want and tries < 400:
            tries += 1
            x, y = rnd.randrange(1, 20), rnd.randrange(1, 10)
            if free(x, y, wd, ht) and all(abs(x - d2['X']) > 2 or abs(y - d2['Y']) > 2 for d2 in decor):
                decor.append({'Type': kind, 'X': x, 'Y': y})
                for i in range(wd):
                    for j in range(ht):
                        used.add((x + i, y + j))
                placed += 1
    rocks = 0
    while rocks < 4 and tries < 1000:
        tries += 1
        x, y = rnd.randrange(0, W), rnd.randrange(0, H)
        if all(grid[yy][xx] == '~' for xx in range(max(0, x - 1), min(W, x + 2)) for yy in range(max(0, y - 1), min(H, y + 2))):
            decor.append({'Type': 'Rock', 'X': x, 'Y': y})
            rocks += 1
    return {'World': w, 'Name': 'World %d' % w, 'Terrain': [''.join(r) for r in grid], 'Decor': decor,
            'Nodes': nodes, 'Paths': paths}


def main():
    ap = argparse.ArgumentParser()
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument('--out', default=os.path.join(root, 'data', 'ours', 'WorldMap', 'classic.json'))
    a = ap.parse_args()
    areas = [make_world(w, random.Random(1985 + w)) for w in range(1, 9)]
    doc = {'Comment': 'Classic Adventure world map (ours). Made by tools/worldmap/make_classic_map.py; edit freely. '
                      'Format: game/levels/WorldMap.h. Terrain: ~ water, g grass, c cliff (16 px cells).',
           'Version': 1, 'Areas': areas}
    os.makedirs(os.path.dirname(a.out), exist_ok=True)
    with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
        f.write(json.dumps(doc, indent=1) + '\n')
    print('world map: %d areas -> %s' % (len(areas), a.out))


if __name__ == '__main__':
    main()
