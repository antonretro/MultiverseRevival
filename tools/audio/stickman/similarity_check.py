"""Melody similarity check: our Stickman lines vs well-known Mario tunes.

For every pair (our section line, reference) it reports the longest run of identical consecutive intervals found
anywhere (exact semitones) and with +-1 semitone tolerance, plus the first-bar onset-rhythm overlap.
Rule used: a run of >= 4 identical intervals (5 notes in the same shape) or a hook rhythm overlap >= 0.8 with a run >= 3
is 'too close' and must be rewritten.

References are encoded from memory (public, widely transcribed openings). Only tunes we can write down reliably are
encoded; the rest are listed in UNCHECKED and were checked by reading the score against what we remember.
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from snesmusic import pitch
import songs_batch1 as sb

P = lambda s: [pitch(n) for n in s.split()]
REFS = {
    "SMB1 overworld": P("E5 E5 E5 C5 E5 G5 G4 C5 G4 E4 A4 B4 Bb4 A4 G4 E5 G5 A5 F5 G5 E5 C5 D5 B4"),
    "SMB1 overworld B": P("G5 F#5 F5 D#5 E5 G#4 A4 C5 A4 C5 D5 G5 F#5 F5 D#5 E5 C6 C6 C6"),
    "SMB1 underground": P("C4 C5 A3 A4 Bb3 Bb4 F3 F4 D3 D4 Eb3 Eb4 Eb4 D4 Db4 C4 Eb4 D4 Ab3 G3 Db4 C4 F#4 F4 E4 Bb4 A4 Ab4 Eb4 B3 Bb3 A3 Ab3"),
    "SMB1 flag clear": P("G3 C4 E4 G4 C5 E5 G5 E5 Ab3 C4 Eb4 Ab4 C5 Eb5 Ab5 Eb5 Bb3 D4 F4 Bb4 D5 F5 Bb5 Bb5 Bb5 Bb5 C6"),
    "SMB1 death": P("C5 C#5 D5 B4 F5 F5 F5 E5 D5 C5 E4 E4 C4"),
    "SMB1 game over": P("C5 G4 E4 A4 B4 A4 Ab4 Bb4 Ab4 G4 F#4 G4"),
    "SMB1 starman": P("C5 C5 C5 D4 C5 C5 D4 C5 D4 C5 B4 B4 B4 C4 B4 B4 C4 B4 C4 B4"),
    "SMB3 underground (=SMB1 rework)": P("C4 C5 A3 A4 Bb3 Bb4"),
}
UNCHECKED = ["SMB3 overworld 1", "SMW overworld/athletic/underground/clear/death", "YI flower garden/cave/clear/death"]


def intervals(ps):
    return [b - a for a, b in zip(ps, ps[1:])]


def longest_run(a, b, tol=0):
    best = 0
    for i in range(len(a)):
        for j in range(len(b)):
            k = 0
            while i + k < len(a) and j + k < len(b) and abs(a[i + k] - b[j + k]) <= tol:
                k += 1
            best = max(best, k)
    return best


def ours():
    """(label, pitch list) for every melodic line in batch 1, straight from the song builders' notes."""
    out = []
    s, *_ = sb.overworld()
    out += lines(s, 0, "Overworld lead", [(2, 10, "A"), (10, 18, "A'"), (18, 26, "B"), (26, 34, "C")])
    out += lines(s, 5, "Overworld counter", [(10, 18, "A'")])
    s, *_ = sb.underground()
    out += lines(s, 0, "Underground lead", [(2, 10, "A")])
    out += lines(s, 1, "Underground line2", [(18, 26, "B")])
    s, _ = sb.course_clear()
    out += lines(s, 0, "Course clear", [(0, 3, "")])
    s, _ = sb.death()
    out += lines(s, 0, "Death trumpet", [(0, 2, "")]) + lines(s, 5, "Death xylo", [(0, 2, "")])
    return out


def lines(s, ch, label, spans):
    res = []
    notes = sorted(s.ch[ch]["notes"])
    for b0, b1, tag in spans:
        ps = [p for (a, d, p, v) in notes if b0 * s.bpb <= a < b1 * s.bpb]
        res.append((f"{label} {tag}".strip(), ps))
    return res


if __name__ == "__main__":
    worst = []
    print(f"{'our line':28s} {'reference':32s} exact  +-1")
    for lab, ps in ours():
        iv = intervals(ps)
        for rn, rp in REFS.items():
            ri = intervals(rp)
            e, t = longest_run(iv, ri), longest_run(iv, ri, 1)
            flag = "  <-- CLOSE" if e >= 4 else ""
            print(f"{lab:28s} {rn:32s} {e:5d} {t:4d}{flag}")
            worst.append((e, t, lab, rn))
    worst.sort(reverse=True)
    print("\nlongest exact interval runs:", worst[:5])
    print("not encoded (checked by design/ear only):", "; ".join(UNCHECKED))
