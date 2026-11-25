"""Write names.json for both hacks: SMW/AddmusicK standard song-slot roles (01-28 are requested by the
SMW game code for these situations; confirmed: title screen plays $15, intro $1E in both ROMs),
Snowfall's own .msc list for $29, user-confirmed names (Snowfall $20 Rude Buster = Deltarune cover, Orbs $32 Pastel Winds), everything else "Song XX"."""
import json
ROLES = {
 0x01: "Miss", 0x02: "Game Over", 0x03: "Boss Clear", 0x04: "Stage Clear", 0x05: "Starman", 0x06: "P-Switch",
 0x07: "Keyhole", 0x08: "Iris Out", 0x09: "Bonus Game Clear", 0x0A: "Piano", 0x0B: "Here We Go", 0x0C: "Water",
 0x0D: "Bowser", 0x0E: "Boss", 0x0F: "Cave", 0x10: "Ghost House", 0x11: "Castle", 0x12: "Switch Palace",
 0x13: "Welcome", 0x14: "Egg Is Rescued", 0x15: "Title", 0x16: "Valley of Bowser Appears", 0x17: "Overworld",
 0x18: "Yoshi's Island (map)", 0x19: "Vanilla Dome (map)", 0x1A: "Star Road (map)", 0x1B: "Forest of Illusion (map)",
 0x1C: "Valley of Bowser (map)", 0x1D: "Special World (map)", 0x1E: "Intro Screen", 0x1F: "Bowser Scene 2",
 0x20: "Bowser Scene 3", 0x21: "Bowser Defeated", 0x22: "Bowser Interlude", 0x23: "Bowser Zoom In",
 0x24: "Bowser Zoom Out", 0x25: "Princess Rescued", 0x26: "Staff Roll", 0x27: "Yoshis' Home", 0x28: "Cast List"}
def names(extra):
    out = {}
    for n in range(1, 0x100):
        t = extra.get(n) or ROLES.get(n)
        if t:
            out["%02X" % n] = {"title": t, "file": "%02X %s" % (n, t.replace("'", "'"))}
    return out
json.dump(names({0x29: "skysora", 0x20: "Rude Buster"}), open("E:/mvr_music/tools/names_snowfall.json", "w"), indent=1)
json.dump(names({0x32: "Pastel Winds"}), open("E:/mvr_music/tools/names_orbs.json", "w"), indent=1)
