"""Mix check: render each channel of a <name>_loop1x.mid alone and print its RMS (dB) and share of the mix."""
import os, sys
import numpy as np
import mido
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from snesmusic import render_midi

name = sys.argv[1]
src = os.path.join(HERE, name + "_loop1x.mid")
mf = mido.MidiFile(src)
chans = sorted({m.channel for t in mf.tracks for m in t if not m.is_meta and hasattr(m, "channel")})
rows = []
for c in chans:
    out = mido.MidiFile(ticks_per_beat=mf.ticks_per_beat, type=1)
    for t in mf.tracks:
        nt = mido.MidiTrack()
        acc = 0
        for m in t:
            acc += m.time
            if m.is_meta or getattr(m, "channel", c) == c:
                m2 = m.copy(time=acc); nt.append(m2); acc = 0
        out.tracks.append(nt)
    tmp = os.path.join(HERE, "_stem.mid")
    out.save(tmp)
    x = render_midi(tmp, out.length + 1)
    rms = 20 * np.log10(np.sqrt((x ** 2).mean()) + 1e-12)
    pk = 20 * np.log10(np.abs(x).max() + 1e-12)
    rows.append((c, rms, pk))
os.remove(tmp)
for c, r, p in rows:
    print(f"ch{c:2d} rms {r:6.1f} dB  peak {p:6.1f} dB")
