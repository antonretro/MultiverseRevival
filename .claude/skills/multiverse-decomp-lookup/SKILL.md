---
name: multiverse-decomp-lookup
description: Fastest way to find a function, class, constant or string in the Mario Multiverse decompiles (recovery/export). Use before reading any decomp file.
---

# Decomp lookup

Folders (git-ignored): `recovery/export/MarioDemo21/` (Demo 2.1 v8.3, base engine) and `recovery/export/Mario2019/` (v5.22).
Each: `functions.tsv` (address, name, size, callers, callees), `classes.tsv`, `decomp/<Class>.c` (one per RTTI class;
`_global.c` = every FUN_ — huge, ~340k lines). Exes: `recovery/bin/demo2.1/Mario.exe`, `recovery/bin/v5.22/Mario.exe`.

**Demo 2.1 game classes** (Goomba, PixelArtWall...) have no namespace file: their methods are FUN_ in `_global.c`.
Use `decomp/_vtables/<Class>.c` (slot table + own bodies) or `vtable_methods.tsv` (class, vtable, slot, target, sharing).
`decomp/_missing_vtables.c` = slot functions Ghidra never defined. Rebuild: `recovery/tools/run_missing_vtables.ps1`,
then `python recovery/tools/vtable_classes.py`.

**Never read a whole .c file.** Grep, then `sed -n A,Bp` a window.
- Function body: `grep -n "^// @0049fae0" recovery/export/Mario2019/decomp/_global.c` -> start line; read ~150 lines.
- Which function holds line N: `awk 'NR<N && /^\/\/ @/ {l=$0} NR==N {print l}' _global.c`.
- Class methods: `ls decomp | grep -i goomba`; `grep -n "^// @" decomp/Goomba.c`.
- Strings are wide literals: `grep -n 'L"PhysicsMode"' -r decomp`. Settings loaders pair a key with `param_1 + 0xNN` (field offset);
  then grep `+ 0xNN)` near users. Demo ThemeSettings loader `FUN_005c3e80`; v5.22 `decomp/ThemeSetting.c`.
- XOR-hidden strings (demo): `recovery/tools/xor_strings.py`.
- Callers: `functions.tsv` callers column; `grep -n "FUN_xxxxxxxx(" _global.c`.
- Factories (2019): enemy `FUN_0049fae0`, item `FUN_004a23c0`, map object `FUN_00541af0`, event `FUN_004a0e30`
  (demo: `00461130`, `004b8b60`, `00511360`, `004cdfc0`). Sibling note `factories.md` has id -> class for both.

**Constants:** `python recovery/tools/read_consts.py <demo|2019|exe> <f|d|i|u|h|b> DAT_00c326b8 ...`
(f float32, d double, i int32, b 16 raw bytes). Immediate floats: `0x3f000000` = 0.5 (`struct.unpack('<f', bytes.fromhex('0000003f'))`).
Label what you take: [C] read from code/data, [I] inferred.
