"""Glitch-check every episode and Short at once:  python -I tools/animation/check_all.py [name ...]
Every video must report 0 before any render. Run after ANY change to mvanim/ (framework changes affect every video)."""
import importlib, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = [os.path.join(HERE, 'episodes'), os.path.join(HERE, 'shorts'), HERE]
import mvanim.check as C

VIDEOS = [('ep01_every_jump', False), ('ep02_gary_jumps', False), ('ep03_noob', False), ('ep04_mario_vs_luigi', False), ('ep05_verity', False),
          ('s01_coin_bigger', None), ('s02_ten_games', None), ('s03_luigi_powerup', None),
          ('s04_goomba_eats', None), ('s05_roblox_obby', None), ('s06_mario_vs_luigi', None),
          ('s07_cant_touch_red', None), ('s08_every_pipe', None)]

if __name__ == '__main__':
    only, total = sys.argv[1:], 0
    for name, arg in VIDEOS:
        if only and name not in only:
            continue
        m = importlib.import_module(name)
        ep = m.build() if arg is None else m.build(arg)
        ep = ep[0] if isinstance(ep, tuple) else ep
        probs = C.report(ep, quiet=True)
        total += len(probs)
        print(f'== {name}: {len(probs)}')
        for t0, t1, k, w in probs:
            print(f'  {t0:6.1f}-{t1:5.1f}s  {k:16s} {w}')
        del ep, m                                   # free each video before the next (keeps RAM - and the
        sys.modules.pop(name, None)                 # Windows swap file on C: - small)
        import gc; gc.collect()
    print(f'TOTAL: {total}')
    sys.exit(1 if total else 0)
