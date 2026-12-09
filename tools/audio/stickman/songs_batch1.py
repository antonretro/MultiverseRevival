"""Stickman style, batch 1 music (SNES-style, original melodies).

  python songs_batch1.py            -> out/GameThemes/Stickman/BGM/{Overworld,Underground,LevelComplete}.ogg (+ .bgm)
                                       out/GameThemes/Stickman/Sound/Die.wav

Overworld  "Sketchbook Sprint"  F major, 150 bpm swing, intro 2 bars + 40-bar loop (A A' B C A'')
Underground "Pencil Shavings"   E minor, 128 bpm swing, intro 2 bars + 32-bar loop (A A2 B A3)
"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from snesmusic import Song, chord, pitch, make_loop, make_jingle

OUT = os.path.join(os.path.dirname(HERE), "out", "GameThemes", "Stickman")
BGM, SND = os.path.join(OUT, "BGM"), os.path.join(OUT, "Sound")
os.makedirs(BGM, exist_ok=True); os.makedirs(SND, exist_ok=True)

# GM programs (0-based)
STEEL, TRUMPET, MUTED, BRASS, MARIMBA, XYLO, VIBES, GLOCK = 114, 56, 59, 61, 12, 13, 11, 9
PIZZ, SLAP, ABASS, TIMP, CLAR, FLUTE, TUBA, BASSOON = 45, 36, 32, 47, 71, 73, 58, 70
KICK, RIM, SNARE, CLAP, HATC, HATO, CRASH, RIDE, TAMB = 36, 37, 38, 39, 42, 46, 49, 51, 54
BONGO_H, BONGO_L, CONGA_M, CONGA_O, CONGA_L, SHAKER, CLAVES = 60, 61, 62, 63, 64, 70, 75


def bass_root(pc, lo=33, hi=44):
    p = 36 + pc
    while p > hi: p -= 12
    while p < lo: p += 12
    return p


def voicing(sym, lo=58, n=4):
    root, ints, _ = chord(sym)
    pcs = [(root + i) % 12 for i in ints][:n]
    out = []
    for pc in pcs:
        p = lo + ((pc - lo) % 12)
        out.append(p)
    return sorted(out)


def halves(chart_bar):
    parts = chart_bar.split()
    return parts if len(parts) == 2 else [parts[0], parts[0]]


def comp_offbeats(s, ch, bar0, chart, vel=62, lo=58, dur=0.22):
    for i, cb in enumerate(chart):
        for h, sym in enumerate(halves(cb)):
            for k in range(2):
                beat = (bar0 + i) * 4 + h * 2 + k + 0.5
                for p in voicing(sym, lo):
                    s.note(ch, beat, dur, p, vel + (6 if k == 1 else 0))


def slap_bass(s, ch, bar0, chart, next_sym, vel=100, style="bounce"):
    syms = [halves(c) for c in chart]
    for i, (h1, h2) in enumerate(syms):
        nxt = syms[i + 1][0] if i + 1 < len(syms) else next_sym
        nroot = chord(nxt)[2]
        b = (bar0 + i) * 4
        for h, sym in enumerate((h1, h2)):
            r = bass_root(chord(sym)[2])
            fifth = r + 7
            base = b + 2 * h
            if style == "bounce":
                s.note(ch, base, 0.45, r, vel)
                s.note(ch, base + 1, 0.3, fifth, vel - 14)
                s.note(ch, base + 1.5, 0.3, r + 12, vel - 6)
            elif style == "funk":
                s.note(ch, base, 0.3, r, vel)
                s.note(ch, base + 0.5, 0.2, r + 12, vel - 12)
                s.note(ch, base + 1.5, 0.3, r + 10 if h else r + 7, vel - 8)
        # last 8th of the bar: chromatic approach into the next root (from below)
        tgt = bass_root(nroot)
        s.note(ch, b + 3.5, 0.3, tgt - 1 if (tgt - 1) != bass_root(chord(h2)[2]) else tgt + 2, vel - 16)


def hits(s, ch, bar0, chart, spots, vel=84, lo=65):
    """spots: list of (bar offset, beat, dur)"""
    for bo, beat, dur in spots:
        cb = halves(chart[bo])
        sym = cb[0] if beat < 2 else cb[1]
        for p in voicing(sym, lo):
            s.note(ch, (bar0 + bo) * 4 + beat, dur, p, vel)


# =============================================================== OVERWORLD
def overworld():
    s = Song(150, swing=0.62)
    s.channel(0, STEEL, vol=112, pan=64)
    s.channel(1, FLUTE, vol=70, pan=70)
    s.channel(2, SLAP, vol=108, pan=64)
    s.channel(3, PIZZ, vol=84, pan=46)
    s.channel(4, BRASS, vol=86, pan=80)
    s.channel(5, GLOCK, vol=100, pan=86)
    s.channel(6, TIMP, vol=96, pan=60)
    s.channel(9, 0, vol=94, pan=64)

    A = ["F", "Dm7", "Bbmaj7", "C7", "F", "Am7 D7", "Gm7", "C7sus C7"]
    A2 = ["F", "Dm7", "Bbmaj7", "C7", "F", "Am7 D7", "Gm7 C7", "F"]
    B = ["Bb", "Am7", "Gm7", "F/A", "Bb", "C", "Dm7", "C7"]
    C = ["Dm", "Dm", "Bb", "C", "Dm", "Dm", "Bbmaj7", "C7sus C7"]
    head = ["C5:1 F5:1 A5:2 G5:1 F5:1 r:1 C5:1",
            "D5:1 F5:1 A5:2 C6:3 r:1",
            "Bb5:2 A5:1 G5:1 F5:2 D5:1 F5:1",
            "G5:3 E5:1 C5:3 r:1",
            "C5:1 F5:1 A5:2 G5:1 F5:1 r:1 C5:1",
            "E5:1 G5:1 C6:2 B5:1 A5:1 F#5:2"]
    melA = head + ["G5:2 Bb5:1 A5:1 G5:1 F5:1 D5:2",
                   "F5:1 G5:1 Bb5:1 C6:1 r:1 Bb5:1 A5:1 G5:1"]
    melA2 = head + ["G5:2 Bb5:1 A5:1 G5:1 E5:1 C5:2",
                    "F5:3 A5:1 C6:2 r:2"]
    melB = ["D5:3 C5:1 D5:2 F5:2", "E5:6 C5:2", "D5:3 C5:1 Bb4:2 D5:2", "C5:6 r:2",
            "D5:3 C5:1 D5:2 G5:2", "G5:2 A5:2 Bb5:2 G5:2", "A5:6 F5:2", "G5:2 r:2 C5:1 E5:1 G5:1 Bb5:1"]
    melC = ["A5:1 r:1 A5:1 G5:1 F5:1 G5:1 A5:2", "r:2 D6:1 C6:1 A5:2 r:2",
            "Bb5:1 r:1 Bb5:1 A5:1 G5:1 A5:1 Bb5:2", "r:2 E6:1 D6:1 C6:2 r:2",
            "A5:1 C6:1 A5:1 G5:1 F5:1 G5:1 A5:1 D6:1", "C6:1 A5:1 G5:1 F5:1 E5:1 F5:1 D5:2",
            "F6:1 D6:1 Bb5:1 C6:1 D6:2 C6:1 Bb5:1", "C6:2 r:1 G5:1 Bb5:1 G5:1 r:2"]
    counter = ["r:4 A5:1 C6:1 F6:2", "r:4 A5:1 D6:1 F6:2", "r:4 D6:1 F6:1 A6:2", "r:4 E6:1 G6:1 Bb6:2",
               "r:4 A5:1 C6:1 F6:2", "r:4 F#6:1 A6:1 C7:2", "r:4 Bb5:1 E6:1 G6:2", "r:4 F6:2 C6:2"]
    brassC = ["r:8", "r:4 D5:1 F5:1 A5:2", "r:8", "r:4 E5:1 G5:1 C6:2",
              "r:8", "r:4 D5:1 F5:1 A5:2", "r:8", "r:8"]

    a, a2, b, c, a3 = 2, 10, 18, 26, 34          # section start bars (intro = bars 0-1)
    # ---- intro: brass punches + timpani, bass walk-up
    hits(s, 4, 0, ["F", "C7"], [(0, 0, 0.6), (0, 1.5, 0.4), (0, 3, 0.4), (1, 0, 0.6), (1, 1.5, 0.4)], vel=96)
    for beat, p in [(0, 41), (1.5, 41), (3, 41), (4, 36), (5.5, 36)]:
        s.note(6, beat, 0.5, p, 104)
    for k in range(8):                              # timpani roll swell into the loop
        s.note(6, 6 + k * 0.25, 0.25, 36, 60 + k * 6)
    s.line(2, 0, ["F2:2 r:4 F2:2", "C2:2 r:2 C2:1 D2:1 E2:2"], vel=104, legato=0.6)
    s.drums(0, 2, {CRASH: ["x...............", "................"],
                   SNARE: ["......x.....x...", "........xoxoxxxx"], KICK: ["x.....x.....x...", "x.....x........."]})
    # ---- lead line + program changes per section
    s.line(0, a, melA, vel=100); s.line(0, a2, melA2, vel=100)
    s.program_at(0, b * 4, TRUMPET); s.line(0, b, melB, vel=98, legato=0.97)
    s.program_at(0, c * 4, XYLO); s.line(0, c, melC, vel=104, legato=0.8)
    s.program_at(0, a3 * 4, STEEL); s.line(0, a3, melA, vel=104)
    s.program_at(0, (a3 + 8) * 4 - 0.01, STEEL)
    # doubles: flute in A/A', trumpet unison in the last A
    s.line(1, a, melA, vel=58); s.line(1, a2, melA2, vel=62)
    s.program_at(1, b * 4, FLUTE)
    s.line(1, b, melB, vel=50, octave=1, legato=0.97)
    s.program_at(1, a3 * 4, TRUMPET); s.line(1, a3, melA, vel=74)
    s.program_at(1, (a3 + 8) * 4 - 0.02, FLUTE)
    s.program_at(1, a * 4 - 0.02, FLUTE)
    # counter melody (glock) in A' and the last A, brass answers in C
    s.line(5, a2, counter, vel=92, octave=-1); s.line(5, a3, counter, vel=84, octave=-1)
    s.line(4, c, brassC, vel=84, legato=0.7)
    # ---- rhythm section
    for bar0, chart, nxt in [(a, A, "F"), (a2, A2, "Bb"), (b, B, "Dm"), (c, C, "F"), (a3, A, "F")]:
        slap_bass(s, 2, bar0, chart, nxt, style="funk" if bar0 == c else "bounce")
        comp_offbeats(s, 3, bar0, chart, vel=60 if bar0 != b else 54)
    hits(s, 4, a, A, [(3, 2.5, 0.3), (3, 3.5, 0.5), (7, 2.5, 0.3), (7, 3.5, 0.5)])
    hits(s, 4, a2, A2, [(3, 2.5, 0.3), (3, 3.5, 0.5), (7, 0, 0.8)])
    hits(s, 4, b, B, [(i, 0, 1.6) for i in range(8)], vel=58, lo=60)       # brass pads under the trumpet
    hits(s, 4, a3, A, [(3, 2.5, 0.3), (3, 3.5, 0.5), (5, 0, 0.4), (7, 2.5, 0.3), (7, 3.5, 0.5)], vel=92)
    for bar0 in (a, a2, b, c, a3):                  # timpani on section downbeats
        s.note(6, bar0 * 4, 0.6, 41 if bar0 != c else 38, 100)
    groove = {KICK: "x.....o.x.o.....", SNARE: "....x.......x...", HATC: "x.o.x.o.x.o.x.o.",
              BONGO_H: "..o...o...o...oo", TAMB: "....o.......o..."}
    grooveB = {KICK: "x.....o.x.......", SNARE: "....x.......x...", RIDE: "x.o.x.o.x.o.x.o.",
               CONGA_M: "..o.....o.o....."}
    grooveC = {KICK: "x.....x...x.....", CLAP: "....x.......x...", BONGO_H: "x.ox..o.x.ox..o.",
               BONGO_L: "..x...x...x.x.x.", TAMB: "o.o.o.o.o.o.o.o.", CONGA_O: "......x.......x."}
    fill = {KICK: "x.....x.........", SNARE: "....x...x.x.xxxx", HATC: "x.o.x.o.........",
            CONGA_M: "........x.x....."}
    for bar0, g in [(a, groove), (a2, groove), (b, grooveB), (c, grooveC), (a3, groove)]:
        s.drums(bar0, 7, g, vel={KICK: 96, SNARE: 92, HATC: 70, BONGO_H: 78, TAMB: 64, RIDE: 72, CLAP: 90,
                                 BONGO_L: 82, CONGA_M: 74, CONGA_O: 80})
        s.drums(bar0 + 7, 1, fill, vel={KICK: 96, SNARE: 88, HATC: 70, CONGA_M: 80})
        s.drums(bar0, 1, {CRASH: "x..............."}, vel={CRASH: 84})
    return s, 8, 160


# =============================================================== UNDERGROUND
def underground():
    s = Song(128, swing=0.6)
    s.channel(0, MARIMBA, vol=116, pan=58)
    s.channel(1, MUTED, vol=84, pan=74)
    s.channel(2, ABASS, vol=106, pan=64)
    s.channel(3, VIBES, vol=74, pan=44)
    s.channel(4, BASSOON, vol=86, pan=70)
    s.channel(5, MARIMBA, vol=70, pan=40)
    s.channel(9, 0, vol=108, pan=64)
    A = ["Em", "Em", "C7", "B7", "Em", "Em", "Am6", "B7"]
    B = ["Am", "Em", "F7", "B7", "Am", "Em", "F7", "B7"]
    melA = ["E5:1 r:1 B4:1 r:1 D5:1 E5:1 r:2", "G5:1 F#5:1 E5:1 D5:1 B4:2 r:2",
            "E5:1 r:1 Bb4:1 r:1 C5:1 E5:1 r:1 G5:1", "F#5:2 D#5:1 B4:1 A4:2 r:2",
            "E5:1 r:1 B4:1 r:1 D5:1 E5:1 r:1 G5:1", "B5:2 A5:1 G5:1 F#5:1 E5:1 r:2",
            "C6:1 A5:1 F#5:1 E5:1 C5:1 A4:1 r:1 B4:1", "D#5:2 F#5:1 A5:1 B5:2 r:2"]
    melB = ["A4:3 C5:1 E5:2 A5:2", "G5:4 E5:2 B4:2", "A4:3 C5:1 Eb5:2 F5:2", "F#5:4 D#5:2 B4:2",
            "A4:1 C5:1 E5:1 A5:1 C6:2 B5:1 A5:1", "G5:2 E5:2 B4:2 G4:2", "F4:1 A4:1 C5:1 Eb5:1 F5:2 Eb5:1 C5:1",
            "B4:2 r:2 D#5:1 F#5:1 A5:2"]
    # muted-trumpet answers in the gaps of A2
    answers = ["r:6 B4:1 D5:1", "r:6 E5:1 r:1", "r:6 G4:1 Bb4:1", "r:6 B4:1 r:1",
               "r:6 D5:1 E5:1", "r:6 G5:1 r:1", "r:6 A4:1 r:1", "r:6 F#4:1 A4:1"]
    a, a2, b, a3 = 2, 10, 18, 26

    def sneaky_bass(bar0, chart, nxt):
        for i, cb in enumerate(chart):
            r = bass_root(chord(cb)[2], 28, 39)
            q = chord(cb)[1]
            third = r + q[1]
            n = chart[i + 1] if i + 1 < len(chart) else nxt
            tgt = bass_root(chord(n)[2], 28, 39)
            bb = (bar0 + i) * 4
            for beat, p, v in [(0, r, 112), (1, r + 12, 88), (1.5, r + 7, 96), (2.5, third + 12 if q[1] == 3 else r + 10, 90),
                               (3, r + 7, 96), (3.5, tgt - 1 if tgt - 1 != r else tgt + 1, 86)]:
                s.note(2, bb + beat, 0.22, p, v)
                if bar0 in (a2, a3):
                    s.note(4, bb + beat, 0.2, p + 12, v - 30)

    def vibe_stabs(bar0, chart, vel=58):
        for i, cb in enumerate(chart):
            for beat in (0.5, 2.5, 3.5):
                for p in voicing(cb, 60):
                    s.note(3, (bar0 + i) * 4 + beat, 0.3, p, vel)

    def marimba_arps(bar0, chart):
        for i, cb in enumerate(chart):
            vs = voicing(cb, 55, 3)
            seq = [vs[0], vs[1], vs[2], vs[0] + 12, vs[2], vs[1], vs[0] + 12, vs[1]]
            for k, p in enumerate(seq):
                s.note(5, (bar0 + i) * 4 + k * 0.5, 0.3, p, 56 + (8 if k % 2 == 0 else 0))

    # intro: bass + hand drums, vibes sting
    sneaky_bass(0, ["Em", "B7"], "Em")
    for p in voicing("B7", 60):
        s.note(3, 7.5, 0.4, p, 70)
    s.line(0, a, melA, vel=104, legato=0.7)
    s.line(0, a2, melA, vel=100, legato=0.7)
    s.line(1, a2, answers, vel=86, legato=0.7)
    s.program_at(1, b * 4, CLAR)
    s.line(1, b, melB, vel=96, legato=0.95)
    s.program_at(1, a3 * 4, MUTED)
    s.line(0, a3, melA, vel=106, legato=0.7)
    s.line(1, a3, answers, vel=90, legato=0.7)
    s.program_at(1, (a3 + 8) * 4 - 0.02, MUTED)
    s.line(5, a3, melA, vel=58, octave=-1, legato=0.6)
    for bar0, chart, nxt in [(a, A, "Em"), (a2, A, "Am"), (b, B, "Em"), (a3, A, "Em")]:
        sneaky_bass(bar0, chart, nxt)
        vibe_stabs(bar0, chart, 50 if bar0 == a else 58)
    marimba_arps(b, B)
    hand = {KICK: "x.......x.......", RIM: "....o.......o...", BONGO_H: "x.ox..o.x.ox..o.", BONGO_L: "..x...x...x...x.",
            SHAKER: "oooooooooooooooo"}
    hand2 = {**hand, CLAVES: "x..x..x...x.x...", CONGA_O: "......x.......x."}
    handB = {KICK: "x.......x.......", CLAP: "....o.......o...", CONGA_M: "x.o.x.o.x.o.x.o.", CONGA_L: "..x.....o.x.....",
             SHAKER: "oooooooooooooooo", CLAVES: "x..x..x...x.x..."}
    fill = {KICK: "x.......x.......", BONGO_H: "x.ox..o.xxxxxxxx", BONGO_L: "..x...x.....o.o.", SHAKER: "oooooooo........"}
    vel = {KICK: 74, RIM: 80, BONGO_H: 92, BONGO_L: 96, SHAKER: 66, CLAVES: 70, CONGA_O: 90, CLAP: 76, CONGA_M: 84,
           CONGA_L: 92}
    s.drums(0, 2, {BONGO_H: ["x.ox..o.x.ox..o.", "x.ox..o.xxxxxxxx"], BONGO_L: "..x...x...x...x.", SHAKER: "oooooooooooooooo"}, vel)
    for bar0, g in [(a, hand), (a2, hand2), (b, handB), (a3, hand2)]:
        s.drums(bar0, 7, g, vel)
        s.drums(bar0 + 7, 1, fill, vel)
    return s, 8, 128


# =============================================================== JINGLES
def course_clear():
    s = Song(150, swing=0.62)
    s.channel(0, STEEL, vol=112); s.channel(1, TRUMPET, vol=86, pan=72); s.channel(2, SLAP, vol=104)
    s.channel(4, BRASS, vol=92, pan=80); s.channel(5, GLOCK, vol=74, pan=88); s.channel(6, TIMP, vol=100)
    s.channel(9, 0, vol=104)
    mel = ["A5:1 G5:1 A5:1 C6:3 F5:2", "D6:1 C6:1 Bb5:1 A5:1 G5:2 E5:1 G5:1", "F5:8"]
    s.line(0, 0, mel, vel=108); s.line(1, 0, mel, vel=80)
    hits(s, 4, 0, ["F", "Bb C7", "F"], [(0, 0, 0.5), (0, 2.5, 0.5), (1, 0, 0.8), (1, 2, 0.8), (2, 0, 3.5)], vel=92)
    s.line(5, 2, ["A6:1 F6:1 C7:1 A6:1 F7:4"], vel=72, legato=1.0)
    s.line(2, 0, ["F2:2 r:1 C2:1 F2:2 A2:2", "Bb1:2 r:2 C2:2 E2:2", "F2:4 r:4"], vel=104, legato=0.6)
    for k in range(12):
        s.note(6, 6.0 + k * 1 / 6, 0.2, 36, 60 + k * 4)
    s.note(6, 8, 1.5, 41, 112)
    s.drums(0, 3, {KICK: ["x.....x.x.......", "x.......x.......", "x..............."],
                   SNARE: ["....x.......x.x.", "....x...xxxxxxxx", "x..............."],
                   CRASH: ["x...............", "................", "x..............."],
                   HATC: ["x.o.x.o.x.o.x.o.", "x.o.x.o.........", "................"]},
            vel={KICK: 100, SNARE: 90, CRASH: 90, HATC: 64})
    return s, 12


def death():
    s = Song(160, swing=0.5)
    s.channel(0, MUTED, vol=112, pan=60); s.channel(2, TUBA, vol=104); s.channel(5, XYLO, vol=96, pan=80)
    s.channel(6, TIMP, vol=104)
    s.line(5, 0, ["C6:0.5 B5:0.5 F#5:0.5 r:6.5"], vel=104, legato=0.9)
    s.line(0, 0, ["r:2 G4:1.5 Bb4:0.5 A4:1.5 F4:2.5", "~:3 r:5"], vel=104, legato=0.98)
    s.line(2, 0, ["r:2 C3:3 Db3:1 C3:2", "F2:3 r:5"], vel=96, legato=0.95)
    s.note(6, 4, 0.8, 41, 110)
    s.note(6, 4.5, 0.5, 36, 84)
    return s, 6


if __name__ == "__main__":
    src = HERE
    report = []
    which = sys.argv[1:] or ["ow", "ug", "clear", "die"]
    if "ow" in which:
        s, ib, bb = overworld()
        report.append(make_loop(s, "Overworld", ib, bb, BGM, src, "Sketchbook Sprint"))
    if "ug" in which:
        s, ib, bb = underground()
        report.append(make_loop(s, "Underground", ib, bb, BGM, src, "Pencil Shavings"))
    if "clear" in which:
        s, beats = course_clear()
        report.append(make_jingle(s, "LevelComplete", beats, 2.0, BGM, src, "Page Complete"))
    if "die" in which:
        s, beats = death()
        report.append(make_jingle(s, "Die", beats, 0.75, SND, src, "Erased", as_sound=True))
    for r in report:
        print(json.dumps(r))
