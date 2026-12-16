# Building releases

How to build and run the game day to day: see the top-level `README.md`. This page lists what `tools/make_release.ps1` needs that is not in git.

- **World-language fonts** (Noto Sans CJK / Arabic + Unifont, OFL, never in git): `make_release.ps1` copies them from `E:\mvr_fonts` (or `-FontsDir <folder>`) into `data\ours\Resources\Font` and stops (Windows, Android, -Base) if the CJK fonts are missing there; 3DS / Wii U / Wii carry Unifont only.
