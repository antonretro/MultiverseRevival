"""write_credits.py - credits.json + quality.txt for one rip output folder (uses _tmp/report.json).

No AMK #title/#author text, song file names or music credits exist in either ROM (AMK does not insert
them; the staff roll is vanilla SMW's), so authors/porters are "unknown" unless given on the command line.
"""
import argparse, json, os

ap = argparse.ArgumentParser()
ap.add_argument("--out", required=True)
ap.add_argument("--game", required=True)
ap.add_argument("--authors", default="unknown")
ap.add_argument("--porters", default="unknown")
ap.add_argument("--orig", default="", help="per-song originals, e.g. 20=Deltarune (Toby Fox);32=...")
a = ap.parse_args()
orig = dict(x.split("=", 1) for x in a.orig.split(";") if "=" in x)
rep = json.load(open(os.path.join(a.out, "_tmp", "report.json")))
tracks = []
lines = ["file | kind | length s | loop start s | loop len s | seam RMS (rel) | seam dB (band) | continuation dB | longest silence s | note",
         "---|---|---|---|---|---|---|---|---|---"]
for r in rep:
    if r.get("error"):
        lines.append(f"{r['num']} | FAILED: {r['error']}")
        continue
    tracks.append({"file": r["file"], "title": r["title"], "song_number": "$" + r["num"],
                   "original_game_or_composer": orig.get(r["num"], "unknown"), "porter": "unknown"})
    f = lambda v, d=2: "-" if v is None else f"{v:.{d}f}"
    lines.append(" | ".join([r["file"], r["kind"], f(r["length"], 1), f(r["loop_start"], 2), f(r["loop_len"], 2),
                             f(r.get("seam")), f(r.get("seam_db")), f(r.get("cont_db")), f(r["longest_silence"], 1),
                             r.get("note", "")]))
json.dump({"game": a.game, "hack_authors": [s.strip() for s in a.authors.split(",")],
           "music_porters": [s.strip() for s in a.porters.split(",")], "tracks": tracks},
          open(os.path.join(a.out, "credits.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
open(os.path.join(a.out, "quality.txt"), "w", encoding="utf-8").write(
    "Seam RMS = RMS(last 50 ms of loop body - 50 ms before loop start) / loop RMS (waveform; noise drums and\n"
    "AMK tempo jitter keep this high even for good loops). Seam/continuation dB = mean band-spectrum distance\n"
    "(< ~2 dB sounds seamless).\n\n" + "\n".join(lines) + "\n")
print(len(tracks), "tracks")
