# For node index v (RAM 0xC168) 0..N: the map's BG strip (VRAM, no sprites, 160 x 64 from SCX), SCX, and Mario's OAM spot.
import io, json
from pyboy import PyBoy
from PIL import Image
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx\rip"
import os; os.makedirs(O, exist_ok=True)
pb = PyBoy(rom, window="null", sound_emulated=False); pb.set_emulation_speed(0)
m = pb.memory
def run(n):
    for _ in range(n): pb.tick()
run(600)
for b in ["start", "a"]:
    pb.button(b, 3); run(120)
st = io.BytesIO(); pb.save_state(st)
def bgstrip():
    lcdc = m[0xFF40]; bgmap = 0x9C00 if lcdc & 8 else 0x9800; signed = not (lcdc & 0x10)
    pal = []
    for i in range(64):
        m[0xFF68] = i; pal.append(m[0xFF69])
    def rgb(v): return ((v & 31) * 255 // 31, (v >> 5 & 31) * 255 // 31, (v >> 10 & 31) * 255 // 31)
    cols = [[rgb(pal[p*8+c*2] | pal[p*8+c*2+1] << 8) for c in range(4)] for p in range(8)]
    img = Image.new("RGB", (256, 256)); px = img.load()
    for ty in range(32):
        for tx in range(32):
            idx = m[0, bgmap + ty*32 + tx]; at = m[1, bgmap + ty*32 + tx]
            base = 0x9000 + (idx if idx < 128 else idx - 256) * 16 if signed else 0x8000 + idx * 16
            bank = 1 if at & 8 else 0; p = at & 7
            for y in range(8):
                sy = 7 - y if at & 0x40 else y
                lo = m[bank, base + sy*2]; hi = m[bank, base + sy*2 + 1]
                for x in range(8):
                    bit = x if at & 0x20 else 7 - x
                    px[tx*8+x, ty*8+y] = cols[p][((lo >> bit) & 1) | (((hi >> bit) & 1) << 1)]
    return img
info = []
st2 = open(r"C:/mvr_tmp/smbdx/after11.state", "rb").read()
for v in range(32):
    pb.load_state(io.BytesIO(st2))
    run(240)
    m[0xC163] = v
    pb.button("a", 3); run(11000)
    scx, scy = m[0xFF43], m[0xFF42]
    full = bgstrip(); full.save(rf"{O}/bg_{v:02d}.png")
    pb.screen.image.convert("RGB").save(rf"{O}\screen_{v:02d}.png")
    spr = [(m[0xFE00 + i*4 + 1] - 8, m[0xFE00 + i*4] - 16, m[0xFE00 + i*4 + 2]) for i in range(40) if 0 < m[0xFE00 + i*4] < 160]
    info.append({"v": v, "scx": scx, "scy": scy, "sprites": spr})
    print(v, scx, scy, flush=True)
json.dump(info, open(rf"{O}\info.json", "w"), indent=0)
print("done")
