"""Contact sheet of a frame folder: python -I sheet.py <dir> [cols] [step] [crop y0] -> <dir>/sheet.png (frames scaled to 416 wide)."""
import sys, glob, os
from PIL import Image, ImageDraw
d = sys.argv[1]; cols = int(sys.argv[2]) if len(sys.argv) > 2 else 4; step = int(sys.argv[3]) if len(sys.argv) > 3 else 1
fs = sorted(glob.glob(os.path.join(d, 'f_*.png')))[::step]
ims = []
for f in fs:
    im = Image.open(f).convert('RGB'); w, h = im.size
    im = im.resize((416, int(h * 416 / w)))
    ImageDraw.Draw(im).text((2, 2), os.path.basename(f)[2:-4], fill=(255, 255, 0))
    ims.append(im)
h = ims[0].size[1]
sheet = Image.new('RGB', (416 * cols, h * ((len(ims) + cols - 1) // cols)))
for i, im in enumerate(ims): sheet.paste(im, ((i % cols) * 416, (i // cols) * h))
sheet.save(os.path.join(d, 'sheet.png'))
print(len(ims), 'frames')
