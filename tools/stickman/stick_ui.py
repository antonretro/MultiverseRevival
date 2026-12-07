"""UIElement sheet (ORIGINAL, ours): the legacy menu panels (rounded corners, fill, 9-slice boxes), white shapes the engine
tints, so the old-style menus draw with no other data folder. Frame numbers follow engine/ui/UiKit.cpp."""
from stick_draw import *

W = (255, 255, 255, 255)


def corner(r, which):
    """A white quarter circle of radius r in an r x r cell (which: 0 TL, 1 TR, 2 BL, 3 BR)."""
    im = new(r, r)
    for y in range(r):
        for x in range(r):
            dx = (r - 0.5 - x) if which in (0, 2) else (x + 0.5)
            dy = (r - 0.5 - y) if which in (0, 1) else (y + 0.5)
            if dx * dx + dy * dy <= r * r:
                put(im, x, y, W)
    return im


def nine(fill, rim):
    """24x24 box with a 1 px rim: returns 9 cells of 8x8 (row major)."""
    im = new(24, 24, fill)
    rect(im, 0, 0, 23, 23, rim, None)
    rect(im, 1, 1, 22, 22, rim, None)
    cells = []
    for r in range(3):
        for c in range(3):
            cells.append(im.crop((c * 8, r * 8, c * 8 + 8, r * 8 + 8)))
    return cells


def ui_element():
    fr = {}
    for k in range(4): fr[k] = (corner(8, k), (0, 0))
    fr[4] = (new(8, 8, W), (0, 0))
    for k in range(4): fr[5 + k] = (corner(7, k), (0, 0))
    fr[9] = (new(1, 1, W), (0, 0))
    styles = {11: ((196, 150, 110, 255), W), 20: ((250, 214, 80, 255), INK), 29: ((200, 192, 176, 255), (90, 84, 72, 255)),
              38: ((40, 44, 80, 255), W)}
    for base, (fill, rim) in styles.items():
        for i, c in enumerate(nine(fill, rim)):
            fr[base + i] = (c, (0, 0))
    return pack(fr, 47, width=128)
