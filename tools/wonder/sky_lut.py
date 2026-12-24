"""The game's own sky of a course: four colour ramps of its palette (Sky.LutTexTop / Left / LeftTop / RightTop) added together.

CONFIRMED: the ramps, their curves, strengths and angles (the course's EnvPaletteParam). GUESS: how far each ramp stretches over the
screen and the curve to screen brightness (FIT): one set for all worlds, fitted on two real skies (1-1 and the rock world, about 11 of
255 off on average); the other courses' own pictures then show the same colours."""
import numpy as np

FIT = dict(gain=2.16, top=(0.793, -0.189), left=(1.461, 0.709), diag=(1.921, 0.484))
W, H = 24, 12
# Under water the camera looks at one part of the top ramp, and the course's height haze (Fog.MainWorld, colour 2, 2, 2: twice the sky)
# brightens it upwards. FIT on course 310's own picture, 2.7 of 255 off on average: (ramp at the top, change downwards, gain at the bottom,
# extra gain at the top)
WATER = {"Underwater": (0.56, -0.1, 3.0, 3.0)}


def curve(lut, t):
    c = lut["Curve"]
    d, t = np.array(c["Data"], float), np.clip(t / c.get("MaxX", 1.0), 0, 1)
    if c["Type"] == "Linear":
        return np.interp(t, np.linspace(0, 1, len(d)), d)
    if "2D" in c["Type"]:                                 # x, value, slope
        x, v, s = d[0::3], d[1::3], d[2::3]
    else:                                                 # value, slope; evenly spaced
        v, s = d[0::2], d[1::2]
        x = np.linspace(0, 1, len(v))
        s = s * (len(v) - 1)
    i = np.clip(np.searchsorted(x, t, side="right") - 1, 0, len(v) - 2)
    w = x[i + 1] - x[i]
    f = (t - x[i]) / w
    return ((2 * f**3 - 3 * f**2 + 1) * v[i] + (f**3 - 2 * f**2 + f) * s[i] * w
            + (-2 * f**3 + 3 * f**2) * v[i + 1] + (f**3 - f**2) * s[i + 1] * w)


def ramp(lut, t):
    x = np.clip(curve(lut, np.clip(t, 0, 1)), 0, 1)[..., None]
    b, m, e = (np.array([lut["Color" + k][c] for c in "RGB"]) for k in ("Begin", "Middle", "End"))
    g = np.where(x < .5, b + (m - b) * x * 2, m + (e - m) * (x - .5) * 2) if lut["UseMiddleColor"] else b + (e - b) * x
    return g * lut["Intensity"]


def grid(sky, w=W, h=H, theme=""):
    """h x w x 3 colours as seen on screen (sRGB 0..1), top row first."""
    u, v = np.meshgrid(np.linspace(0, 1, w), np.linspace(0, 1, h))

    def diag(deg):
        r = np.radians(deg)
        return FIT["diag"][1] + ((u - .5) * 16 / 9 * np.cos(r) + (v - .5) * np.sin(r)) / FIT["diag"][0]
    c = (ramp(sky["LutTexTop"], v * FIT["top"][0] + FIT["top"][1]) + ramp(sky["LutTexLeft"], (u - .5) * FIT["left"][0] + FIT["left"][1])
         + ramp(sky["LutTexLeftTop"], diag(sky["RotDegLeftTop"])) + ramp(sky["LutTexRightTop"], diag(sky["RotDegRightTop"])))
    if theme in WATER:
        t0, t1, g0, g1 = WATER[theme]
        c = ramp(sky["LutTexTop"], t0 + t1 * v) * (g0 + g1 * (1 - v))[..., None]
    c = 1 - np.exp(-np.clip(c * FIT["gain"], 0, None))
    return np.where(c <= .0031308, 12.92 * c, 1.055 * np.clip(c, 1e-9, None) ** (1 / 2.4) - .055).astype("<f4")
