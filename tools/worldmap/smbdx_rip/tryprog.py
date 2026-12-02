import sys, io
from pyboy import PyBoy
from PIL import Image
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx"
cands = [int(a, 16) for a in sys.argv[1].split(",")]
pb = PyBoy(rom, window="null", sound_emulated=False); pb.set_emulation_speed(0)
m = pb.memory
st = open(O + r"\after11.state", "rb").read()
sheet = Image.new("RGB", (160 * len(cands), 144))
for i, a in enumerate(cands):
    pb.load_state(io.BytesIO(st))
    for _ in range(240): pb.tick()
    m[a] = 5
    pb.button("a", 3)
    for _ in range(11000): pb.tick()
    sheet.paste(pb.screen.image.convert("RGB"), (160 * i, 0))
sheet.save(O + r"\tryprog.png")
