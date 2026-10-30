# SML1 asset labeler

A tiny local web app that shows the loose SML1 pack sprites and sounds and asks
what each one is. The answers are saved to `labels.json`; the style builder reads
that file instead of guessing from filenames.

## Run it

Double-click `start.cmd`, or:

```powershell
py -3 tools/asset_labeler/server.py
```

Then open <http://127.0.0.1:8765/>.

The default paths point at the extracted pack in `%LOCALAPPDATA%\Temp\sml-pack`.
If it has been cleaned up, point the server at the extracted folders:

```powershell
py -3 tools/asset_labeler/server.py `
  --textures "C:\path\to\SML1 Style\Textures" `
  --sounds   "C:\path\to\SML1 Style\Sounds"
```

## What to do

1. Open **Guided questions**.
2. Press **Confirm all suggestions** if the guesses look right, then fix only the
   ones that are wrong. Or answer each card one by one.
3. Press **Save labels** when done. It also autosaves.

The labels are written next to this README as `labels.json`. That file is plain
JSON and safe to commit; the pack itself is not copied or committed.

## Notes

- `All sprites` lets you label anything the guided questions do not cover.
- `All sounds` has a player for every OGG.
- `Export JSON` shows exactly what the builder will read.
- Contact sheets are generated on the fly by Pillow and cached in `.thumbs/`.
