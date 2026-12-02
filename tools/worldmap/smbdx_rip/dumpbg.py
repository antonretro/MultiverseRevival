# Boots to the World 1 map, saves a state, and renders the full 32x32-tile BG map (CGB: both VRAM banks, attributes, BG palettes).
import sys
from pyboy import PyBoy
from PIL import Image
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx"
pb = PyBoy(rom, window="null", sound_emulated=False)
pb.set_emulation_speed(0)
def run(n):
    for _ in range(n): pb.tick()
run(600)
for b, w in [("start", 120), ("a", 120), ("a", 120)]:
    pb.button(b, 3); run(w)
for i in range(400):
    run(2)
    im = pb.screen.image.convert("RGB")
    if im.getpixel((80, 5)) == (0, 0, 0) and im.getpixel((10, 140)) == (0, 0, 0) and im.getpixel((10, 70)) != (0, 0, 0):
        run(30); print("map at", i); break
pb.save_state(open(O + r"\map1.state", "wb"))
pb.screen.image.save(O + r"\map1_screen.png")
m = pb.memory
lcdc = m[0xFF40]
bgmap = 0x9C00 if lcdc & 0x08 else 0x9800
signed = not (lcdc & 0x10)
def vram(bank, a): return m[bank, a]
# BG palettes: 8 x 4 colours, 15-bit
pal = []
for i in range(64):
    m[0xFF68] = i
    pal.append(m[0xFF69])
cols = []
for p in range(8):
    row = []
    for c in range(4):
        v = pal[p*8+c*2] | (pal[p*8+c*2+1] << 8)
        row.append(((v & 31) * 255 // 31, ((v >> 5) & 31) * 255 // 31, ((v >> 10) & 31) * 255 // 31))
    cols.append(row)
img = Image.new("RGB", (256, 256))
px = img.load()
for ty in range(32):
    for tx in range(32):
        idx = vram(0, bgmap + ty*32 + tx); at = vram(1, bgmap + ty*32 + tx)
        base = 0x9000 + (idx if idx < 128 else idx - 256) * 16 if signed else 0x8000 + idx * 16
        bank = 1 if at & 0x08 else 0
        p = at & 7; xf = at & 0x20; yf = at & 0x40
        for y in range(8):
            sy = 7 - y if yf else y
            lo = vram(bank, base + sy*2); hi = vram(bank, base + sy*2 + 1)
            for x in range(8):
                bit = x if xf else 7 - x
                c = ((lo >> bit) & 1) | (((hi >> bit) & 1) << 1)
                px[tx*8+x, ty*8+y] = cols[p][c]
img.save(O + r"\map1_bg.png")
print("lcdc", hex(lcdc), "scx", m[0xFF43], "scy", m[0xFF42], "wx", m[0xFF4B], "wy", m[0xFF4A])
pb.stop()
