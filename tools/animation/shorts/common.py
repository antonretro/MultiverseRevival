"""Shared base for ORIGINAL Shorts: vertical 1080x1920, a fixed two-line hook banner at the top, the glitch check, and
the usual commands. Each Short is its own standalone mini-episode (not a cut-down of a main episode).

    python -I shorts/s01_coin_bigger.py contact | check | render
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, '..'))
from mvanim import core, world, render, check, text as X

OUT = os.path.join(HERE, '..', 'out', 'shorts')
VIEW, SIZE = (150, 266), (1080, 1920)


def make(title, banner, level, theme, hud_label=None, music='Overworld', z=1.0, cx=None):
    """A vertical episode with the hook banner on top. banner: list of two lines."""
    ep = core.Episode(title, view=VIEW, out=SIZE, level=level)
    ep.set_theme(0, theme)
    if music:
        ep.music(0, music, theme=theme, vol=0.5)
    if hud_label:
        ep.hud_label = hud_label
        ep.hud(0)
    ep.hud_style = False
    ep.cam_set(0, cx if cx is not None else VIEW[0] / 2, None, z)
    text = chr(10).join(banner)

    def top(img, t, e):
        W, H = img.size
        X.paste_center(img, X.label(text, int(W * 0.075), X.WHITE, 'impact', stroke=int(W * 0.007)), W / 2, H * 0.09)
    ep.overlay(0, 10 ** 6, top, z=70)
    return ep


def run(ep, name, argv):
    mode = argv[1] if len(argv) > 1 else 'contact'
    os.makedirs(OUT, exist_ok=True)
    print(f'{name}: {ep.length:.1f}s')
    if mode == 'check':
        check.report(ep)
    elif mode == 'contact':
        n = max(6, int(ep.length / 1.5))
        render.contact(ep, [ep.length * k / n for k in range(n)], os.path.join(OUT, f'{name}_contact.png'), cols=8, w=180)
        check.report(ep)
    elif mode == 'render':
        render.render(ep, os.path.join(OUT, f'{name}.mp4'))
