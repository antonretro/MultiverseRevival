from pyboy import PyBoy
rom = r"C:\Users\Anthony\Downloads\Anton Retro PicoDS\SD_ROOT\GBC\Super Mario Bros. Deluxe (USA, Europe) (Rev 1).gbc"
O = r"C:\mvr_tmp\smbdx"
pb = PyBoy(rom, window="null", sound_emulated=False)
def snap(st):
    pb.load_state(open(O + st, "rb")); pb.tick()
    return {a: pb.memory[a] for a in list(range(0xA000, 0xC000)) + list(range(0xC000, 0xE000))}
a = snap(r"\map1.state"); b = snap(r"\after11.state")
print([hex(k) for k in a if a[k] == 0 and b[k] == 1][:60])
