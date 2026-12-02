# In 1-1, run right; list WRAM bytes that look like Mario's x page (small, non-decreasing, steps up) and x low byte.
import io
from pyboy import PyBoy
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx"
pb = PyBoy(rom, window="null", sound_emulated=False); pb.set_emulation_speed(0)
m = pb.memory
def run(n):
    for _ in range(n): pb.tick()
run(600)
for b in ["start", "a", "a", "a"]:
    pb.button(b, 3); run(120)
run(200)
pb.save_state(open(O + r"\lvl11.state", "wb"))
snaps = []
pb.button_press("right"); pb.button_press("b")
for i in range(8):
    snaps.append([m[a] for a in range(0xC000, 0xE000)])
    for _ in range(30):
        if _ % 15 == 0: pb.button("a", 10)  # hop
        pb.tick()
pb.screen.image.save(O + r"\findx_end.png")
c = []
for k in range(0x2000):
    v = [s[k] for s in snaps]
    if v[0] == 0 and all(v[i] <= v[i+1] for i in range(7)) and 1 <= v[-1] <= 3: c.append((hex(0xC000 + k), v))
print(c[:20])
