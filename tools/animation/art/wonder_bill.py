"""The giant Bullet Bill of ep 6, sharp at any size: Wonder's own model (EnemyKiller) and its Fly clip, rendered from Anthony's own dump.
The game's NSMBU sprite is only 32 x 28 px, far too small to fill the screen with (Anthony: "could you make it higher quality?").

    python -I tools/wonder/switch_romfs.py extract <Wonder.xci> <raw dir> 'Model/EnemyKiller*.bfres.zs'      # in the game's repo
    python -I art/wonder_bill.py <tools/wonder folder> <raw dir>                                             # -> out/ep06_assets/bill/NN.png

The pictures are Nintendo's: they stay in out/ (git-ignored)."""
import os
import sys
from pathlib import Path

sys.dont_write_bytecode = True
FRAMES = 20                    # of the clip's 60 (1 second)
LOOK = dict(ambient=.64, diffuse=.86, rim=.35, spec=.55, shininess=18, bands=0, outline_px=0, key=(-.2, .75, .6), tone=(1, 1, 1.02))


def main():
    sys.path.insert(0, sys.argv[1])
    import actors
    from PIL import Image
    actors.RAW = Path(sys.argv[2])
    a = actors.Actor('EnemyKiller', yaw=-14, pitch=5)
    a.look = LOOK
    pics = [a.shot('Fly', i * 60 / FRAMES, (-.95, -.65, .95, .65), 460).convert('RGBA') for i in range(FRAMES)]
    boxes = [p.getbbox() for p in pics]
    box = (min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes))
    out = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'out', 'ep06_assets', 'bill')
    os.makedirs(out, exist_ok=True)
    for i, p in enumerate(pics):
        p.crop(box).save(os.path.join(out, f'{i:02d}.png'))
    print(len(pics), 'pictures', pics[0].crop(box).size)


if __name__ == '__main__':
    main()
