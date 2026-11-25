# Builds the Yumetaro costume (ours, id 166) from YOUR OWN copy of Sunsoft's Gimmick! (NES, Japan) ROM:
#   data/ours/Resources/Sprite/Costumes/Costume166.png + .sprite
# The ROM and the PNG it makes are never committed (asset rule); only this tool is. Usage:
#   python tools/build_gimmick_costume.py "<path to Gimmick!.nes>" [--preview out.png]
#
# Read statically, nothing in the ROM is run. What the ROM holds (all confirmed by reading it):
#   iNES header: mapper 69 (Sunsoft FME-7), 16 x 16 KB PRG, 16 x 8 KB CHR; CRC32 of PRG+CHR = DACBD948.
#   Sprite drawer at CPU $F468 (fixed bank, file 0x3F478): ($00) = a frame-pointer table, $0300,X = frame number;
#     a frame = 4-byte entries {dy, tile, attr, dx} (dy/dx signed, from the object's feet), dy = 0 ends it;
#     attr is EORed with the object's attribute (bit 6 = facing).
#   Yumetaro's gameplay frame table: 22 pointers at file 0x3B4A8 (PRG bank at 0x3A000, mapped at $8000).
#   Sprites are 8x16; even tile numbers = pattern table $0000, whose first 1 KB is CHR bank 0x0C (Yumetaro's tiles).
#   Sprite palettes, from every stage palette in the fixed bank (e.g. file 0x3ECE1): palette 0 = 0F 0B 2A 30 (body),
#     palette 1 = 0F 07 30 27 (horn star).
import argparse, hashlib, json, os, sys, zlib
from PIL import Image, ImageDraw

ID = 166
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ours", "Resources", "Sprite", "Costumes")
CRC = 0xDACBD948
FRAME_TABLE, FRAME_BANK, FRAME_COUNT = 0x3B4A8, 0x3A000, 22
CHR_BANK = 0x0C  # 1 KB bank in pattern-table slot 0
PALETTES = [(0x0F, 0x0B, 0x2A, 0x30), (0x0F, 0x07, 0x30, 0x27)]

# 2C02 colours (the common "NES classic" RGB table; the NES has no exact RGB, this is a display choice).
NES_RGB = [
    0x666666, 0x002A88, 0x1412A7, 0x3B00A4, 0x5C007E, 0x6E0040, 0x6C0600, 0x561D00, 0x333500, 0x0B4800, 0x005200,
    0x004F08, 0x00404D, 0x000000, 0x000000, 0x000000, 0xADADAD, 0x155FD9, 0x4240FF, 0x7527FE, 0xA01ACC, 0xB71E7B,
    0xB53120, 0x994E00, 0x6B6D00, 0x388700, 0x0C9300, 0x008F32, 0x007C8D, 0x000000, 0x000000, 0x000000, 0xFFFEFF,
    0x64B0FF, 0x9290FF, 0xC676FF, 0xF36AFF, 0xFE6ECC, 0xFE8170, 0xEA9E22, 0xBCBE00, 0x88D800, 0x5CE430, 0x45E082,
    0x48CDDE, 0x4F4F4F, 0x000000, 0x000000, 0xFFFEFF, 0xC0DFFF, 0xD3D2FF, 0xE8C8FF, 0xFBC2FF, 0xFEC4EA, 0xFECCC5,
    0xF7D8A5, 0xE4E594, 0xCFEF96, 0xBDF4AB, 0xB3F3CC, 0xB5EBF2, 0xB8B8B8, 0x000000, 0x000000]


def s8(b):
    return b - 256 if b > 127 else b


def load_rom(path):
    rom = open(path, "rb").read()
    if rom[:4] != b"NES\x1a":
        sys.exit("not an iNES file")
    body = rom[16:]
    if zlib.crc32(body) != CRC:
        sys.exit(f"CRC {zlib.crc32(body):08X} is not Gimmick! (Japan) {CRC:08X}; this tool knows only that ROM")
    mapper = (rom[6] >> 4) | (rom[7] & 0xF0)
    prg = body[:rom[4] * 16384]
    chr_ = body[rom[4] * 16384:]
    print(f"Gimmick! ok: mapper {mapper}, PRG {len(prg) // 1024} KB, CHR {len(chr_) // 1024} KB, "
          f"SHA1 {hashlib.sha1(rom).hexdigest()}")
    return prg, chr_


def frames(prg):
    out = []
    for i in range(FRAME_COUNT):
        p = prg[FRAME_TABLE + 2 * i] | prg[FRAME_TABLE + 2 * i + 1] << 8
        q = FRAME_BANK + (p - 0x8000)
        ents = []
        while prg[q] != 0:
            ents.append((s8(prg[q]), prg[q + 1], prg[q + 2], s8(prg[q + 3])))
            q += 4
        out.append(ents)
    return out


def tile8x16(chr_, tile):
    # Even tile number t -> tiles t, t+1 of pattern table $0000 (slot 0 = CHR_BANK; slots 1-3 are not Yumetaro's).
    base = CHR_BANK * 1024 + (tile & 0xFE) * 16
    rows = []
    for half in range(2):
        t = chr_[base + half * 16: base + half * 16 + 16]
        for y in range(8):
            rows.append([((t[y] >> (7 - x)) & 1) | (((t[y + 8] >> (7 - x)) & 1) << 1) for x in range(8)])
    return rows


def rgb(c):
    v = NES_RGB[c]
    return (v >> 16 & 255, v >> 8 & 255, v & 255, 255)


# The frame box: feet anchor at (AX, AY); covers every entry of the frames we use.
W, H, AX, AY = 32, 40, 16, 40


def draw(chr_, ents):
    img = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    px = img.load()
    # OAM order: earlier entries are in front, so draw back to front.
    for dy, tile, attr, dx in reversed(ents):
        if tile >= 0x40:
            continue
        pal = PALETTES[attr & 1]
        t = tile8x16(chr_, tile)
        if attr & 0x80:
            t = t[::-1]
        for y in range(16):
            for x in range(8):
                v = t[y][7 - x if attr & 0x40 else x]
                if not v:
                    continue
                # Mirrored about the feet: Gimmick!'s frames face left (unflipped), Multiverse costume sheets face right
                # (the game flips them for left). Pixel x = AX + dx + x becomes 2*AX - (AX + dx + x).
                X, Y = AX - dx - x, AY + dy + 1 + y  # the PPU draws a sprite one line below its OAM y
                if 0 <= X < W and 0 <= Y < H:
                    px[X, Y] = rgb(pal[v])
    return img


# Our costume animations -> Yumetaro's frame numbers. What each ROM frame shows (by eye, --preview): 0 stand, 1 blink,
# 2-7 walk cycle, 8/9 mouth open (hurt), 10 arm up, 11 low pose, 12 not his tiles (another CHR bank), 13-17 dizzy stars,
# 18-20 raising the star with sparkles, 21 turned. The game's own animation scripts are not decoded, so which frame
# plays for which of OUR animations is our choice (inferred).
ANIMS = {
    "Idle": [0],
    "Walk": [2, 3, 4, 5, 6, 7],
    "Jump": [10],
    "Fall": [8],
    "Skid": [21],
    "Crouch": [11],
    "Victory": [18, 19, 20],
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--preview", help="also write every ROM frame, numbered, to this PNG")
    a = ap.parse_args()
    prg, chr_ = load_rom(a.rom)
    fr = frames(prg)
    imgs = [draw(chr_, e) for e in fr]
    if a.preview:
        S = 4
        pv = Image.new("RGBA", (len(imgs) * (W + 2) * S, (H + 10) * S), (90, 90, 140, 255))
        d = ImageDraw.Draw(pv)
        for i, im in enumerate(imgs):
            pv.alpha_composite(im.resize((W * S, H * S), Image.NEAREST), (i * (W + 2) * S, 10 * S))
            d.text((i * (W + 2) * S + 4, 4), str(i), fill=(255, 255, 0, 255))
        pv.save(a.preview)
        print("preview:", a.preview)
    used = sorted({f for v in ANIMS.values() for f in v})
    slot = {f: i for i, f in enumerate(used)}
    cols = 6
    rows = -(-len(used) // cols)
    sheet = Image.new("RGBA", (cols * (W + 1) - 1, rows * (H + 1) - 1), (0, 0, 0, 0))
    out_frames = []
    for i, f in enumerate(used):
        x, y = (i % cols) * (W + 1), (i // cols) * (H + 1)
        sheet.paste(imgs[f], (x, y))
        out_frames.append({"Offset": f"{AX}.0 {AY}.0", "Rect": f"{x} {y} {x + W} {y + H}"})
    na = []

    def anim(name, key):
        na.append({"Frames": ",".join(str(slot[f]) for f in ANIMS[key]), "Name": name})
    anim("Idle", "Idle"); anim("Crouch", "Crouch"); anim("Walk", "Walk"); anim("Run", "Walk")
    anim("Skid", "Skid"); anim("Jump", "Jump"); anim("JumpDown", "Fall")
    # Stand-ins (Yumetaro has no climb / swim art): walk frames for climbing, the fall frame for swimming.
    anim("Climb", "Walk"); anim("ClimbIdle", "Idle"); anim("Swim", "Fall"); anim("SwimIdle", "Fall")
    anim("Victory", "Victory"); anim("Head", "Idle")
    os.makedirs(OUT, exist_ok=True)
    sheet.save(os.path.join(OUT, f"Costume{ID:03d}.png"))
    json.dump({"Frames": out_frames, "NamedAnimations": na, "SubPositions": "", "Version": "Neoarc's Sprite v2.0"},
              open(os.path.join(OUT, f"Costume{ID:03d}.sprite"), "w", newline="\n"), indent="\t")
    print(f"wrote Costume{ID:03d}.png/.sprite: {len(used)} frames {W}x{H}, feet at ({AX},{AY})")


if __name__ == "__main__":
    main()
