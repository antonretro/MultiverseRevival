from pyboy import PyBoy
from PIL import Image
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx"
pb = PyBoy(rom, window="null", sound_emulated=False); pb.set_emulation_speed(0)
m = pb.memory
pb.load_state(open(O + r"\lvl11.state", "rb"))
pb.button_press("right")
for _ in range(40): pb.tick()
m[0xC1EE] = 11
sheet = Image.new("RGB", (160 * 10, 144))
for k in range(10):
    for f in range(120):
        if k < 4 and f % 24 == 0: pb.button("a", 16)
        pb.tick()
    sheet.paste(pb.screen.image.convert("RGB"), (160 * k, 0))
pb.button_release("right")
sheet.save(O + r"\clear11.png")
pb.save_state(open(O + r"\after11.state", "wb"))
