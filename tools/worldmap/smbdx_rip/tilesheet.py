# The World 1 map's tile sets: both CGB VRAM banks (384 tiles each, 0x8000-0x97FF), each tile in the BG palette the map uses it
# with (unused tiles: palette 0), plus the 8 BG palettes as swatches. From the saved map state.
from pyboy import PyBoy
from PIL import Image, ImageDraw
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx"
pb = PyBoy(rom, window="null", sound_emulated=False)
pb.load_state(open(O + r"\map1.state", "rb"))
pb.tick()
m = pb.memory
pal = []
for i in range(64):
    m[0xFF68] = i; pal.append(m[0xFF69])
def rgb(v): return ((v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31)
cols = [[rgb(pal[p*8+c*2] | pal[p*8+c*2+1] << 8) for c in range(4)] for p in range(8)]
lcdc = m[0xFF40]; signed = not (lcdc & 0x10)
used = {}
for bgmap in (0x9800, 0x9C00):
    for i in range(1024):
        idx = m[0, bgmap + i]; at = m[1, bgmap + i]
        addr = 0x9000 + (idx if idx < 128 else idx - 256) * 16 if signed else 0x8000 + idx * 16
        used.setdefault(((at >> 3) & 1, (addr - 0x8000) // 16), at & 7)
S = 3
sheet = Image.new("RGB", (2 * 16 * 9 * S + 10 * S, 24 * 9 * S + 30 * S), (30, 30, 36))
px = sheet.load()
for bank in (0, 1):
    for t in range(384):
        p = used.get((bank, t), 0)
        ox = bank * (16 * 9 + 10) + (t % 16) * 9; oy = (t // 16) * 9
        for y in range(8):
            lo = m[bank, 0x8000 + t*16 + y*2]; hi = m[bank, 0x8000 + t*16 + y*2 + 1]
            for x in range(8):
                c = cols[p][((lo >> (7 - x)) & 1) | (((hi >> (7 - x)) & 1) << 1)]
                for dy in range(S):
                    for dx in range(S): px[(ox + x) * S + dx, (oy + y) * S + dy] = c
d = ImageDraw.Draw(sheet)
for p in range(8):
    for c in range(4):
        d.rectangle([(p * 36 + c * 8) * S, (24 * 9 + 4) * S, (p * 36 + c * 8 + 7) * S, (24 * 9 + 11) * S], fill=cols[p][c])
sheet.save(O + r"\tiles_world1.png")
print(sheet.size, len(used), "tiles used by the map")
pb.stop()
