import sys
from pyboy import PyBoy
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
out = r"C:\mvr_tmp\smbdx\frames"
pb = PyBoy(rom, window="null", sound_emulated=False)
pb.set_emulation_speed(0)
seq = sys.argv[1].split(",") if len(sys.argv) > 1 else []
t = 0
def run(n, tag=None):
    global t
    for _ in range(n):
        pb.tick(); t += 1
    if tag: pb.screen.image.save(f"{out}\{tag}.png")
run(600, "f000")
for i, step in enumerate(seq):
    btn, wait = step.split(":")
    if btn != "-":
        pb.button(btn, 3)
    run(int(wait), f"s{i:02d}_{btn}")
pb.save_state(open(r"C:\mvr_tmp\smbdx\last.state", "wb"))
pb.stop()
