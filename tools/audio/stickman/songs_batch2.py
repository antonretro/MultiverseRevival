"""Stickman style, batch 2 music (SNES-style, original melodies). Same kit as batch 1.

  python songs_batch2.py [castle water star pswitch hurry post box orb castleclear gameover]

Castle        "Ink Fortress"     D minor, 125 bpm straight, intro 2 + 32-bar loop (A A' B C)
Underwater    "Margin Waltz"     G major 3/4, 150 bpm, intro 2 + 48-bar loop (A B A')
Starman       "Power Doodle"     A mixolydian, 160 bpm, intro 1 + 16-bar loop
PSwitch       "Eraser Panic"     E minor, 150 bpm, intro 1 + 8-bar loop, woodblock clock
HurryUp, HitGoalPost, HitGoalBox, HitGoalOrb, CastleComplete, GameOver: one-shot jingles
"""
import json, os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from snesmusic import Song, chord, pitch, make_loop, make_jingle
from songs_batch1 import (bass_root, voicing, halves, comp_offbeats, slap_bass, hits, BGM,
                          STEEL, TRUMPET, MUTED, BRASS, MARIMBA, XYLO, VIBES, GLOCK, PIZZ, SLAP, ABASS, TIMP, CLAR,
                          FLUTE, TUBA, BASSOON, KICK, RIM, SNARE, CLAP, HATC, HATO, CRASH, RIDE, TAMB, BONGO_H, BONGO_L,
                          CONGA_M, CONGA_O, CONGA_L, SHAKER, CLAVES)

HARPSI, ORGAN, CHURCH, STRINGS, CBASS, HARP, CELESTA, SYNBRASS, OCARINA, WOODBLK = 6, 17, 19, 48, 43, 46, 8, 62, 79, 115
WB_HI, WB_LO, TRIANGLE, CHIMES = 76, 77, 81, 84


# =============================================================== CASTLE
def castle():
    s = Song(125, swing=0.5)
    s.channel(0, BRASS, vol=104, pan=64)
    s.channel(1, CHURCH, vol=72, pan=70)
    s.channel(2, CBASS, vol=104, pan=64)
    s.channel(3, HARPSI, vol=120, pan=44)
    s.channel(4, BASSOON, vol=96, pan=82)
    s.channel(6, TIMP, vol=104, pan=60)
    s.channel(9, 0, vol=86, pan=64)
    A = ["Dm", "Bb", "Gm", "A7", "Dm", "F", "Gm A7", "Dm"]
    B = ["F", "C/E", "Dm", "A7", "Bb", "Gm", "Eb", "A7"]
    C = ["Dm", "Dm", "Gm", "Gm", "Bb", "A7", "Dm", "A7"]
    melA = ["D5:3 E5:1 F5:2 A5:2", "Bb5:3 A5:1 G5:2 F5:2", "G5:2 Bb5:2 D6:3 C6:1", "C#6:4 A5:2 E5:2",
            "D5:3 E5:1 F5:2 A5:2", "C6:3 Bb5:1 A5:2 F5:2", "G5:2 Bb5:2 A5:2 G5:1 E5:1", "D5:6 r:2"]
    melA2 = melA[:7] + ["D5:4 r:2 A4:1 C5:1"]
    melB = ["F4:1 r:1 A4:1 r:1 C5:1 r:1 A4:1 r:1", "G4:1 r:1 C5:1 r:1 E5:2 r:2",
            "F5:1 r:1 E5:1 r:1 D5:1 r:1 A4:1 r:1", "C#5:2 E5:2 A5:2 r:2",
            "D5:1 r:1 F5:1 r:1 Bb5:2 A5:1 G5:1", "F5:1 r:1 E5:1 r:1 D5:2 Bb4:2",
            "G4:2 Bb4:2 Eb5:2 G5:2", "A5:4 G5:1 F5:1 E5:1 C#5:1"]
    melC = ["A5:2 F5:2 D5:2 F5:2", "A5:4 Bb5:2 A5:2", "G5:2 D5:2 Bb4:2 D5:2", "G5:4 A5:2 Bb5:2",
            "F5:2 D5:2 Bb5:3 A5:1", "E5:2 C#5:2 A4:2 G5:2", "F5:2 E5:2 D5:2 F5:2", "E5:4 C#5:2 A4:2"]
    a, a2, b, c = 2, 10, 18, 26

    def ostinato(bar0, chart, vel=66):
        for i, cb in enumerate(chart):
            for h, sym in enumerate(halves(cb)):
                v = voicing(sym, 62, 3)
                seq = [v[0], v[2], v[1], v[2]] * 2
                for k, p in enumerate(seq):
                    s.note(3, (bar0 + i) * 4 + h * 2 + k * 0.25, 0.22, p, vel + (10 if k % 4 == 0 else 0))

    def low(bar0, chart, vel=96):
        for i, cb in enumerate(chart):
            for h, sym in enumerate(halves(cb)):
                r = bass_root(chord(sym)[2], 28, 40)
                s.note(2, (bar0 + i) * 4 + h * 2, 0.9, r, vel)
                s.note(2, (bar0 + i) * 4 + h * 2 + 1, 0.45, r + 7, vel - 16)

    def organ(bar0, chart, vel=70):
        for i, cb in enumerate(chart):
            for h, sym in enumerate(halves(cb)):
                for p in voicing(sym, 55):
                    s.note(1, (bar0 + i) * 4 + h * 2, 1.95, p, vel)

    # intro: organ chord + timpani roll + harpsichord pickup
    for p in voicing("Dm", 50) + [62]:
        s.note(1, 0, 3.9, p, 84)
    for k in range(16):
        s.note(6, k * 0.25, 0.25, 38, 50 + k * 3)
    s.note(6, 4, 0.8, 38, 112); s.note(6, 5, 0.5, 33, 100); s.note(6, 6, 0.5, 33, 100); s.note(6, 7, 0.5, 33, 108)
    ostinato(1, ["A7"], 60)
    s.line(0, a, melA, vel=100, legato=0.95)
    s.line(0, a2, melA2, vel=104, legato=0.95)
    s.line(4, b, melB, vel=100, legato=0.7)
    s.line(4, b, melB, vel=54, octave=-1, legato=0.7)
    s.program_at(0, c * 4, CHURCH)
    s.line(0, c, melC, vel=92, legato=0.98)
    s.program_at(0, (c + 8) * 4 - 0.02, BRASS)
    for bar0, chart in [(a, A), (a2, A), (b, B), (c, C)]:
        ostinato(bar0, chart, 58 if bar0 == b else 64)
        low(bar0, chart)
        if bar0 in (a2, b):
            organ(bar0, chart, 58 if bar0 == b else 66)
    for bar0 in (a, a2, b, c):
        for bo in range(8):
            s.note(6, (bar0 + bo) * 4, 0.5, bass_root(chord(halves((A if bar0 < b else B if bar0 == b else C)[bo])[0])[2], 33, 44), 88 if bo % 2 == 0 else 70)
    march = {SNARE: "o..o....o..o.o..", KICK: "x.......x.......", CRASH: "................"}
    for bar0 in (a, a2, b, c):
        s.drums(bar0, 7, march, vel={SNARE: 70, KICK: 80})
        s.drums(bar0 + 7, 1, {SNARE: "o.o.o.o.xoxoxxxx", KICK: "x.......x......."}, vel={SNARE: 78, KICK: 84})
        s.drums(bar0, 1, {CRASH: "x..............."}, vel={CRASH: 74})
    return s, 8, 128


# =============================================================== UNDERWATER (3/4)
def underwater():
    s = Song(150, swing=0.5, beats_per_bar=3)
    s.channel(0, FLUTE, vol=86, pan=64)
    s.channel(1, STRINGS, vol=76, pan=56)
    s.channel(2, ABASS, vol=100, pan=64)
    s.channel(3, HARP, vol=90, pan=40)
    s.channel(4, VIBES, vol=80, pan=86)
    s.channel(5, CELESTA, vol=108, pan=80)
    s.channel(9, 0, vol=70, pan=64)
    A = ["G", "Em", "C", "D7", "G", "Bm", "C", "D7", "G", "Em", "C", "Am", "G", "D7", "G", "D7"]
    B = ["Em", "Em", "Am", "Am", "D7", "D7", "G", "G", "C", "C", "Bm", "Bm", "Am", "D7", "G", "D7"]
    melA = ["D5:4 B4:2", "G5:4 E5:2", "E5:3 D5:1 C5:2", "A4:6", "B4:2 D5:2 G5:2", "F#5:4 D5:2", "E5:2 G5:2 C6:2",
            "B5:4 A5:2", "G5:4 D5:2", "E5:2 G5:2 B5:2", "C6:4 G5:2", "E5:4 C5:2", "B4:2 D5:2 G5:2", "A5:4 F#5:2",
            "G5:6", "r:2 A4:2 C5:2"]
    melB = ["B5:4 A5:2", "G5:2 F#5:2 E5:2", "C6:4 B5:2", "A5:6", "F#5:2 A5:2 C6:2", "B5:2 A5:2 F#5:2", "G5:6",
            "D5:2 E5:2 F#5:2", "G5:4 E5:2", "C5:2 E5:2 G5:2", "F#5:4 D5:2", "B4:2 D5:2 F#5:2", "E5:4 C5:2",
            "A4:2 C5:2 F#5:2", "G5:6", "r:2 A4:2 C5:2"]
    a, b, a2 = 2, 18, 34

    def harp(bar0, chart, vel=64):
        for i, cb in enumerate(chart):
            v = voicing(cb, 55, 3)
            seq = [v[0], v[1], v[2], v[0] + 12, v[2], v[1]]
            for k, p in enumerate(seq):
                s.note(3, (bar0 + i) * 3 + k * 0.5, 0.9, p, vel + (8 if k == 0 else 0))

    def waltz_bass(bar0, chart, vel=96):
        for i, cb in enumerate(chart):
            r = bass_root(chord(cb)[2], 31, 42)
            s.note(2, (bar0 + i) * 3, 0.9, r, vel)
            s.note(2, (bar0 + i) * 3 + 2, 0.5, r + 7, vel - 20)

    def pads(bar0, chart, vel=56):
        for i, cb in enumerate(chart):
            for p in voicing(cb, 60):
                s.note(1, (bar0 + i) * 3, 2.95, p, vel)

    def vibe_beats(bar0, chart, vel=54):
        for i, cb in enumerate(chart):
            for beat in (1, 2):
                for p in voicing(cb, 64, 3):
                    s.note(4, (bar0 + i) * 3 + beat, 0.6, p, vel)

    # intro: harp + celesta shimmer
    harp(0, ["G", "D7"], 70)
    s.line(5, 0, ["r:6", "D6:2 F#6:2 A6:2"], vel=70, legato=1.0)
    s.line(0, a, melA, vel=96, legato=0.95)
    s.program_at(0, b * 3, OCARINA)
    s.line(0, b, melB, vel=96, legato=0.95)
    s.line(1, b, melB, vel=58, octave=-1, legato=1.0)
    s.program_at(0, a2 * 3, FLUTE)
    s.line(0, a2, melA, vel=100, legato=0.95)
    s.line(5, a2, melA, vel=64, octave=1, legato=0.6)
    s.program_at(0, (a2 + 16) * 3 - 0.02, FLUTE)
    for bar0, chart in [(a, A), (b, B), (a2, A)]:
        harp(bar0, chart)
        waltz_bass(bar0, chart)
        vibe_beats(bar0, chart, 46 if bar0 == b else 52)
        if bar0 != b:
            pads(bar0, chart, 48)
        s.drums(bar0, 16, {SHAKER: "o.o.o.o.o.o.", TRIANGLE: "x...........", KICK: "x..........."},
                vel={SHAKER: 52, TRIANGLE: 60, KICK: 56})
        s.drums(bar0, 1, {CHIMES: "x..........."}, vel={CHIMES: 70})
    return s, 6, 144


# =============================================================== STARMAN
def starman():
    s = Song(160, swing=0.5)
    s.channel(0, SYNBRASS, vol=118, pan=64)
    s.channel(1, STEEL, vol=86, pan=74)
    s.channel(2, SLAP, vol=106, pan=64)
    s.channel(3, PIZZ, vol=76, pan=46)
    s.channel(5, GLOCK, vol=88, pan=84)
    s.channel(9, 0, vol=86, pan=64)
    ch = ["A", "G", "D", "E", "A", "G", "D", "E"]
    mel = ["E5:1 A5:1 r:1 A5:1 B5:1 C#6:1 r:1 A5:1", "D6:2 B5:1 G5:1 r:1 D5:1 G5:2",
           "F#5:1 A5:1 r:1 A5:1 D6:2 C#6:1 B5:1", "B5:2 G#5:1 E5:1 r:1 E5:1 F#5:1 G#5:1",
           "E5:1 A5:1 r:1 A5:1 B5:1 C#6:1 r:1 A5:1", "D6:2 E6:1 D6:1 B5:1 G5:1 A5:2",
           "F#6:2 E6:1 D6:1 A5:2 F#5:2", "E6:1 D6:1 B5:1 G#5:1 r:1 B5:1 C#6:1 D6:1"]
    a, a2 = 1, 9
    s.drums(0, 1, {SNARE: "x.x.x.x.xxxxxxxx", KICK: "x.......x......."}, vel={SNARE: 84, KICK: 96})
    for p in voicing("E", 64):
        s.note(0, 3.5, 0.4, p, 96)
    s.line(0, a, mel, vel=100, legato=0.8)
    s.line(1, a, mel, vel=70, legato=0.8)
    s.line(0, a2, mel, vel=106, legato=0.8)
    s.line(1, a2, mel, vel=84, octave=1, legato=0.8)
    s.line(5, a2, ["r:4 A6:1 C#7:1 E7:2", "r:4 G6:1 B6:1 D7:2", "r:4 F#6:1 A6:1 D7:2", "r:4 G#6:1 B6:1 E7:2"] * 2,
           vel=80, octave=-1)
    for bar0 in (a, a2):
        slap_bass(s, 2, bar0, ch, "A", vel=102, style="funk")
        comp_offbeats(s, 3, bar0, ch, vel=64)
        s.drums(bar0, 8, {KICK: "x...x...x...x...", SNARE: "....x.......x...", HATC: "xoxoxoxoxoxoxoxo",
                          BONGO_H: "..x...x...x..xx.", TAMB: "o.o.o.o.o.o.o.o."},
                vel={KICK: 98, SNARE: 92, HATC: 66, BONGO_H: 80, TAMB: 60})
        s.drums(bar0, 1, {CRASH: "x..............."}, vel={CRASH: 84})
    return s, 4, 64


# =============================================================== P-SWITCH
def pswitch():
    s = Song(150, swing=0.5)
    s.channel(0, XYLO, vol=104, pan=60)
    s.channel(1, MUTED, vol=122, pan=76)
    s.channel(2, PIZZ, vol=100, pan=64)
    s.channel(6, TIMP, vol=96, pan=60)
    s.channel(9, 0, vol=100, pan=64)
    ch = ["Em", "C", "Em", "B7", "Em", "C", "Am B7", "B7"]
    riff = ["E5:1 B4:1 E5:1 G5:1 F#5:1 E5:1 B4:1 E5:1", "C5:1 G4:1 C5:1 E5:1 D5:1 C5:1 G4:1 C5:1",
            "E5:1 B4:1 E5:1 G5:1 A5:1 G5:1 F#5:1 E5:1", "D#5:1 F#5:1 A5:1 B5:1 r:2 B4:2"]
    riff2 = riff[:2] + ["C5:1 E5:1 A5:1 C6:1 B5:1 A5:1 F#5:1 D#5:1", "B4:2 r:2 B5:1 A5:1 F#5:1 D#5:1"]
    stabs = ["r:2 E5:1 r:5", "r:2 E5:1 r:5", "r:2 G5:1 r:5", "r:2 F#5:1 r:1 F#5:1 r:3"] * 2
    a = 1
    s.drums(0, 1, {WB_HI: "x.x.x.x.x.x.x.x.", WB_LO: "x.......x......."}, vel={WB_HI: 96, WB_LO: 100})
    s.note(6, 3, 1, 40, 100)
    s.line(0, a, riff + riff2, vel=96, legato=0.6)
    s.line(1, a, stabs, vel=92, legato=0.5)
    for i, cb in enumerate(ch):
        for h, sym in enumerate(halves(cb)):
            r = bass_root(chord(sym)[2], 40, 51)
            for k in range(4):
                s.note(2, (a + i) * 4 + h * 2 + k * 0.5, 0.2, r if k % 2 == 0 else r + 7, 92 if k == 0 else 72)
        s.note(6, (a + i) * 4, 0.5, bass_root(chord(halves(cb)[0])[2], 33, 44), 96)
    s.drums(a, 8, {WB_HI: "x.o.x.o.x.o.x.o.", WB_LO: "x.......x.......", KICK: "x.......x.......",
                   SNARE: "....o.......o..."}, vel={WB_HI: 80, WB_LO: 88, KICK: 84, SNARE: 70})
    return s, 4, 32


# =============================================================== JINGLES
def hurry_up():
    s = Song(160)
    s.channel(0, BRASS, vol=110); s.channel(1, XYLO, vol=100, pan=80); s.channel(2, TUBA, vol=100)
    s.channel(6, TIMP, vol=104); s.channel(9, 0, vol=100)
    s.line(1, 0, ["A5:0.5 G#5:0.5 A5:0.5 G#5:0.5 A5:0.5 G#5:0.5 A5:0.5 G#5:0.5 r:4", "r:8"], vel=96, legato=0.9)
    s.line(0, 0, ["r:4 A5:1 r:1 A5:1 r:1", "C6:1 r:1 B5:1 r:1 E6:4"], vel=104, legato=0.6)
    s.line(2, 0, ["r:4 A2:1 r:1 A2:1 r:1", "F2:1 r:1 G#2:1 r:1 A2:4"], vel=100, legato=0.6)
    for k in range(8):
        s.note(6, k * 0.25, 0.25, 40, 60 + k * 6)
    s.note(6, 6, 1, 45, 112)
    s.drums(0, 2, {WB_HI: ["x.x.x.x.x.x.x.x.", "x.x.x.x........."], CRASH: ["................", "........x......."]},
            vel={WB_HI: 90, CRASH: 88})
    return s, 8


def goal_post():
    s = Song(150, swing=0.62)
    s.channel(0, TRUMPET, vol=108); s.channel(1, STEEL, vol=90, pan=74); s.channel(2, SLAP, vol=104)
    s.channel(4, BRASS, vol=90, pan=80); s.channel(5, GLOCK, vol=90, pan=86); s.channel(6, TIMP, vol=100)
    s.channel(9, 0, vol=100)
    mel = ["C6:2 A5:1 F5:1 G5:1 A5:1 C6:2", "D6:1 C6:1 Bb5:1 D6:1 C6:2 G5:2", "A5:1 C6:1 F6:6"]
    s.line(0, 0, mel, vel=106); s.line(1, 0, mel, vel=80)
    hits(s, 4, 0, ["F", "Bb C7", "F"], [(0, 0, 0.5), (0, 3, 0.5), (1, 0, 0.8), (1, 2, 0.8), (2, 1, 3.0)], vel=90)
    s.line(5, 2, ["r:2 F6:1 A6:1 C7:4"], vel=80, octave=-1)
    s.line(2, 0, ["F2:2 r:1 F2:1 C2:2 F2:2", "Bb1:2 D2:2 C2:2 E2:2", "F2:1 r:1 F2:6"], vel=102, legato=0.6)
    for k in range(8):
        s.note(6, 6 + k * 0.25, 0.25, 36, 64 + k * 5)
    s.note(6, 8, 1.5, 41, 112)
    s.drums(0, 3, {KICK: ["x.....x.x.......", "x.......x.......", "x..............."],
                   SNARE: ["....x.......x...", "....x...x.xxxxxx", "x..............."],
                   CRASH: ["x...............", "................", "x..............."],
                   HATC: ["x.o.x.o.x.o.x.o.", "x.o.x.o.........", "................"]},
            vel={KICK: 100, SNARE: 88, CRASH: 88, HATC: 62})
    return s, 12


def goal_box():
    s = Song(150, swing=0.62)
    s.channel(0, STEEL, vol=110); s.channel(1, MARIMBA, vol=90, pan=50); s.channel(2, SLAP, vol=100)
    s.channel(5, GLOCK, vol=90, pan=86); s.channel(9, 0, vol=96)
    mel = ["F5:1 G5:1 A5:1 F5:1 C6:2 A5:2", "Bb5:1 G5:1 E5:1 G5:1 F5:4"]
    s.line(0, 0, mel, vel=106); s.line(1, 0, mel, vel=76, octave=-1)
    s.line(5, 1, ["r:4 C7:1 A6:1 F6:2"], vel=84, octave=-1)
    s.line(2, 0, ["F2:2 C2:2 F2:2 A2:2", "Bb1:2 C2:2 F2:4"], vel=100, legato=0.6)
    s.drums(0, 2, {KICK: ["x.......x.......", "x.......x......."], SNARE: ["....x.......x...", "....x...x......."],
                   BONGO_H: ["..x...x...x...x.", "..x...x........."], CRASH: ["................", "........x......."]},
            vel={KICK: 96, SNARE: 86, BONGO_H: 80, CRASH: 86})
    return s, 8


def goal_orb():
    s = Song(120, swing=0.5)
    s.channel(0, FLUTE, vol=106); s.channel(1, VIBES, vol=92, pan=74); s.channel(3, HARP, vol=96, pan=44)
    s.channel(1, VIBES, vol=92, pan=74); s.channel(2, STRINGS, vol=80); s.channel(5, CELESTA, vol=90, pan=84)
    s.channel(9, 0, vol=80)
    mel = ["C6:3 F6:1 E6:2 C6:2", "D6:2 Bb5:2 G5:2 E5:2", "F5:8"]
    s.line(0, 0, mel, vel=100, legato=0.95); s.line(1, 0, mel, vel=70, legato=0.8)
    for i, sym in enumerate(["F", "Bb C7", "F"]):
        for h, sy in enumerate(halves(sym)):
            v = voicing(sy, 53, 3)
            for k, p in enumerate([v[0], v[1], v[2], v[0] + 12]):
                s.note(3, i * 4 + h * 2 + k * 0.5, 1.2, p, 70)
            for p in voicing(sy, 60):
                s.note(2, i * 4 + h * 2, 1.95 if i < 2 else 4, p, 58)
    s.line(5, 2, ["A6:1 C7:1 F6:1 A6:1 C7:4"], vel=80, octave=-1)
    s.drums(0, 3, {CHIMES: ["x...............", "................", "x..............."],
                   TRIANGLE: ["x.......x.......", "x.......x.......", "x..............."]}, vel={CHIMES: 80, TRIANGLE: 70})
    return s, 12


def castle_clear():
    s = Song(125, swing=0.5)
    s.channel(0, BRASS, vol=110); s.channel(1, CHURCH, vol=80, pan=70); s.channel(2, CBASS, vol=100)
    s.channel(3, HARPSI, vol=90, pan=44); s.channel(6, TIMP, vol=104); s.channel(9, 0, vol=90)
    s.line(0, 0, ["A5:2 F5:1 D5:1 E5:2 F5:2", "G5:2 Bb5:2 A5:2 C#6:2", "D6:8"], vel=106, legato=0.95)
    for i, sym in enumerate(["Dm", "Gm A7", "D"]):
        for h, sy in enumerate(halves(sym)):
            for p in voicing(sy, 55):
                s.note(1, i * 4 + h * 2, 1.95 if i < 2 else 4, p, 70)
            v = voicing(sy, 62, 3)
            for k, p in enumerate([v[0], v[2], v[1], v[2]] * 2):
                if i < 2:
                    s.note(3, i * 4 + h * 2 + k * 0.25, 0.22, p, 64)
            s.note(2, i * 4 + h * 2, 1.9, bass_root(chord(sy)[2], 28, 40), 96)
    for k in range(16):
        s.note(6, 4 + k * 0.25, 0.25, 33, 54 + k * 3)
    s.note(6, 8, 1.5, 38, 116)
    s.drums(0, 3, {CRASH: ["x...............", "................", "x..............."],
                   SNARE: ["o..o....o..o....", "o.o.o.o.xoxoxxxx", "x..............."]}, vel={CRASH: 86, SNARE: 76})
    return s, 12


def game_over():
    s = Song(120, swing=0.5)
    s.channel(0, CLAR, vol=104, pan=60); s.channel(1, CELESTA, vol=84, pan=78); s.channel(2, TUBA, vol=92)
    s.channel(3, HARP, vol=84, pan=44)
    mel = ["Ab4:3 G4:1 F4:2 C5:2", "Db5:3 C5:1 Bb4:2 G4:2", "F4:8"]
    s.line(0, 0, mel, vel=96, legato=0.95); s.line(1, 0, mel, vel=60, octave=1, legato=0.7)
    for i, sym in enumerate(["Fm", "Db C7", "Fm"]):
        for h, sy in enumerate(halves(sym)):
            if i == 1:
                sy = ["Db", "C7"][h]
            v = voicing(sy, 53, 3)
            for k, p in enumerate([v[0], v[1], v[2], v[1]]):
                if i < 2 or (h == 0 and k == 0):
                    s.note(3, i * 4 + h * 2 + k * 0.5, 1.0, p, 62)
            s.note(2, i * 4 + h * 2, 1.8 if i < 2 else 3.5, bass_root(chord(sy)[2], 29, 41), 84)
    return s, 12


if __name__ == "__main__":
    want = sys.argv[1:] or ["castle", "water", "star", "pswitch", "hurry", "post", "box", "orb", "castleclear", "gameover"]
    rep = []
    loops = {"castle": (castle, "Castle", "Ink Fortress"), "water": (underwater, "Underwater", "Margin Waltz"),
             "star": (starman, "Starman", "Power Doodle"), "pswitch": (pswitch, "PSwitch", "Eraser Panic")}
    jingles = {"hurry": (hurry_up, "HurryUp", "Hurry!", 1.2), "post": (goal_post, "HitGoalPost", "Finish Line", 2.0),
               "box": (goal_box, "HitGoalBox", "Boxed In", 1.6), "orb": (goal_orb, "HitGoalOrb", "Inkwell Orb", 2.2),
               "castleclear": (castle_clear, "CastleComplete", "Fortress Folded", 2.2),
               "gameover": (game_over, "GameOver", "Closed Notebook", 1.6)}
    for k in want:
        if k in loops:
            fn, name, title = loops[k]
            s, ib, bb = fn()
            rep.append(make_loop(s, name, ib, bb, BGM, HERE, title))
        else:
            fn, name, title, tail = jingles[k]
            s, beats = fn()
            rep.append(make_jingle(s, name, beats, tail, BGM, HERE, title))
        print(json.dumps(rep[-1]), flush=True)
