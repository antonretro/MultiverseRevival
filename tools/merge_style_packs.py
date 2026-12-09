#!/usr/bin/env python3
"""Rows 89 and 108: fold fan packs into the official styles they copy.

  "SMB2 DEMO2"        -> SMB2         (v7.8's built-in SMB2 is newer: Yellow Toad, JSON frames)
  "CandyArcade DEMO2" -> CandyArcade  (v7.8 has all 154 of the pack's shared files byte for byte, plus 51 more)

StyleCatalog reads "mergedInto" from a pack's pack.json: the pack is hidden from the style picker, the official style always wins
(art, sounds, gameplay), and a stage saved with the pack's name loads as the official style. Nothing is deleted.

This script writes two files in the installed Data folder (creating the first, adding one key to the second):
    <Data>/Styles/SMB2 DEMO2/pack.json          (new file)
    <Data>/Styles/CandyArcade DEMO2/pack.json   (adds "mergedInto": "CandyArcade")
    python -I tools/merge_style_packs.py ["C:/Users/Anthony/Downloads/Multiverse Revival/Data"]
"""
import json
import sys
from pathlib import Path

data = Path(sys.argv[1] if len(sys.argv) > 1 else r"C:\Users\Anthony\Downloads\Multiverse Revival\Data")
MERGES = {"SMB2 DEMO2": "SMB2", "CandyArcade DEMO2": "CandyArcade"}   # fan pack folder -> the official style it folds into

for folder, official in MERGES.items():
    pack = data / "Styles" / folder
    if not (pack / "Sprite").is_dir():
        print("skipped (not installed):", pack)
        continue
    f = pack / "pack.json"
    j = json.loads(f.read_text(encoding="utf-8-sig")) if f.exists() else {
        "id": folder, "style": folder, "name": folder, "version": "Demo 2.1",
        "description": "Merged into the official " + official + "; only files the official copy lacks are extra.",
    }
    j["mergedInto"] = official
    f.write_text(json.dumps(j, indent=2) + "\n", encoding="utf-8")
    print("wrote", f, "-> mergedInto =", official)
