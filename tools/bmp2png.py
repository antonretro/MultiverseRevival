#!/usr/bin/env python3
"""bmp2png.py <dir> <scale> [name...]: convert snapshot BMPs in <dir> to PNGs (scaled, nearest) next to them."""
import sys
from pathlib import Path

from PIL import Image

d, k = Path(sys.argv[1]), int(sys.argv[2])
names = sys.argv[3:] or [p.stem for p in d.glob("*.bmp")]
for n in names:
    im = Image.open(d / f"{n}.bmp").convert("RGB")
    im.resize((im.width * k, im.height * k), Image.NEAREST).save(d / f"{n}.png")
