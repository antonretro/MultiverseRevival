# Builds the Yumetaro costume (ours, id 1002; was 166 before the 1000+ renumbering) from YOUR OWN copy of Sunsoft's Gimmick! (NES, Japan) ROM:
#   data/ours/Resources/Sprite/Costumes/Costume1002.png + .sprite
# The ROM and the PNG it makes are never committed (asset rule); only this tool is. Usage:
#   python tools/build_gimmick_costume.py "<path to Gimmick!.nes>" [--preview out.png]
#
# Read statically, nothing in the ROM is run. What the ROM holds (all confirmed by reading it):
#   iNES header: mapper 69 (Sunsoft FME-7), 16 x 16 KB PRG, 16 x 8 KB CHR; CRC32 of PRG+CHR = DACBD948.
#   Sprite drawer at CPU $F468 (fixed bank, file 0x3F478): ($00) = a frame-pointer table, $0300,X = frame number;
#     a frame = 4-byte entries {dy, tile, attr, dx} (dy/dx signed, from the object's feet), dy = 0 ends it;
#     attr is EORed with the object's attribute (bit 6 = facing).
#   Yumetaro's gameplay frame table: 22 pointers at file 0x3B4A8 (PRG bank at 0x3A000, mapped at $8000).
#   Sprites are 8x16; even tile numbers = pattern table $0000 = CHR register 0, chosen per frame (see CHR_BANK_TABLE).
#   Facing: the player code (bank 1E, CPU $8162 / $8178) sets $030A = 1 while Right is held and the drawer flips the
#     frame when $030A != 0, so the ROM art faces LEFT; Multiverse sheets face right, so every frame is mirrored here.
#   Sprite palettes, from every stage palette in the fixed bank (e.g. file 0x3ECE1): palette 0 = 0F 0B 2A 30 (body),
#     palette 1 = 0F 07 30 27 (horn star).
import argparse, hashlib, json, os, sys, zlib
from PIL import Image, ImageDraw

ID = 1002
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "data", "ours", "Resources", "Sprite", "Costumes")
CRC = 0xDACBD948
FRAME_TABLE, FRAME_BANK, FRAME_COUNT = 0x3B4A8, 0x3A000, 22
# The sprite CHR bank in pattern-table slot 0 is picked PER FRAME: the code at CPU $8DE1 (file 0x3ADE1) does
# LDA $8E18,Y / STA $E1 with Y = the frame number, and $E1 is CHR register 0 (written to the FME-7 in the NMI, file 0x3F06D).
# Table at file 0x3AE18: frames 0-9 and 21 use bank 0x0C, frames 10-20 bank 0x0D.
CHR_BANK_TABLE = 0x3AE18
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


def tile8x16(chr_, bank, tile):
    # Even tile number t -> tiles t, t+1 of pattern table $0000 (slot 0 = this frame's CHR bank; slots 1-3 are not his).
    base = bank * 1024 + (tile & 0xFE) * 16
    rows = []
    for half in range(2):
        t = chr_[base + half * 16: base + half * 16 + 16]
        for y in range(8):
            rows.append([((t[y] >> (7 - x)) & 1) | (((t[y + 8] >> (7 - x)) & 1) << 1) for x in range(8)])
    return rows


def rgb(c):
    v = NES_RGB[c]
    return (v >> 16 & 255, v >> 8 & 255, v & 255, 255)


# Work canvas: big enough for every entry (dx -16..+15, dy -48..+8), feet anchor at (CX, CY). Frames are cropped to one
# shared box afterwards (the union of the used frames' pixels), so nothing is cut off and the anchor never moves.
CW, CH, CX, CY = 64, 64, 32, 52


def draw(chr_, bank, ents):
    img = Image.new("RGBA", (CW, CH), (0, 0, 0, 0))
    px = img.load()
    # OAM order: earlier entries are in front, so draw back to front.
    for dy, tile, attr, dx in reversed(ents):
        if tile >= 0x40:
            continue
        pal = PALETTES[attr & 1]
        t = tile8x16(chr_, bank, tile)
        if attr & 0x80:
            t = t[::-1]
        for y in range(16):
            for x in range(8):
                v = t[y][7 - x if attr & 0x40 else x]
                if not v:  # colour 0 = transparent
                    continue
                # Mirrored about the feet (see "Facing" above): pixel x = CX + dx + x becomes 2*CX - (CX + dx + x).
                X, Y = CX - dx - x, CY + dy + 1 + y  # the PPU draws a sprite one line below its OAM y
                if 0 <= X < CW and 0 <= Y < CH:
                    px[X, Y] = rgb(pal[v])
    return img


# What the game itself shows (player code in PRG bank 1E = file 0x3C000, CPU $8000) [C]:
#   standing: frame 0; frame 1 (blink) on the ticks where (frame counter $ED & $DC) == 0, i.e. 4 ticks at 0 and 32 of
#     every 256 (CPU $80EC)
#   walking: a phase $0382 += 1 + |speed $CC| / 16 per tick, wrapping at 61, frame = table $83A1[phase] (file 0x3C3A1):
#     frames 2,3,4,5,6,7 for 7,16,7,7,16,7 phase steps (CPU $82D1)
#   in the air ($036E >= 0): frame 8 for rising and falling alike (CPU $83FE); its feet hang 1 px below the anchor
#   frames 9 (= 8), 10-20 (hit / death sequence $85EE, dizzy stars, star charge sparkles), 21 (turned to the screen) are
#     other states
# Ours (Multiverse has moves Gimmick! doesn't) [I]: Run = the walk; Skid and Crouch = the stand (no such poses); Climb =
# the walk, Swim = the air frame; Victory = the star-charge frames 18-20.
# Walk slots: frames 3 and 6 last 16 / 7 ~ 2x as long, so they appear twice; Multiverse steps one slot per walk step.
# Idle slots at the Idle delay (5 ticks): 25 x stand, blink, 5 x stand, blink ~ the game's double blink.
ANIMS = {
    "Idle": [0] * 25 + [1] + [0] * 5 + [1],
    "Walk": [2, 3, 3, 4, 5, 6, 6, 7],
    "Air": [8],
    "Stand": [0],
    "Victory": [18, 19, 20],
}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("rom")
    ap.add_argument("--preview", help="also write every ROM frame, numbered, to this PNG")
    a = ap.parse_args()
    prg, chr_ = load_rom(a.rom)
    fr = frames(prg)
    banks = [prg[CHR_BANK_TABLE + i] for i in range(FRAME_COUNT)]
    imgs = [draw(chr_, banks[i], e) for i, e in enumerate(fr)]
    if a.preview:
        S = 4
        pv = Image.new("RGBA", (len(imgs) * (CW + 2) * S, (CH + 10) * S), (90, 90, 140, 255))
        d = ImageDraw.Draw(pv)
        for i, im in enumerate(imgs):
            pv.alpha_composite(im.resize((CW * S, CH * S), Image.NEAREST), (i * (CW + 2) * S, 10 * S))
            d.text((i * (CW + 2) * S + 4, 4), f"{i} bank {banks[i]:02X}", fill=(255, 255, 0, 255))
            for k in range(CW * S):  # the anchor row (feet)
                pv.putpixel((i * (CW + 2) * S + k, 10 * S + CY * S), (255, 80, 80, 255))
        pv.save(a.preview)
        print("preview:", a.preview)
    used = sorted({f for v in ANIMS.values() for f in v})
    boxes = [imgs[f].getchannel("A").getbbox() for f in used]
    l, t = min(b[0] for b in boxes), min(b[1] for b in boxes)
    r, b_ = max(b[2] for b in boxes), max(b[3] for b in boxes)
    # Symmetric about the anchor column so the costume flips in place (the game mirrors with ox = w - ox).
    half = max(CX - l, r - CX)
    l, r = CX - half, CX + half
    W, H, AX, AY = r - l, b_ - t, CX - l, CY - t
    slot = {f: i for i, f in enumerate(used)}
    cols = 6
    rows = -(-len(used) // cols)
    sheet = Image.new("RGBA", (cols * (W + 1) - 1, rows * (H + 1) - 1), (0, 0, 0, 0))
    out_frames = []
    for i, f in enumerate(used):
        x, y = (i % cols) * (W + 1), (i // cols) * (H + 1)
        sheet.paste(imgs[f].crop((l, t, r, b_)), (x, y))
        out_frames.append({"Offset": f"{AX}.0 {AY}.0", "Rect": f"{x} {y} {x + W} {y + H}"})
    na = []

    def anim(name, key):
        na.append({"Frames": ",".join(str(slot[f]) for f in ANIMS[key]), "Name": name})
    anim("Idle", "Idle"); anim("Crouch", "Stand"); anim("Walk", "Walk"); anim("Run", "Walk")
    anim("Skid", "Stand"); anim("Jump", "Air"); anim("JumpDown", "Air")
    anim("Climb", "Walk"); anim("ClimbIdle", "Stand"); anim("Swim", "Air"); anim("SwimIdle", "Air")
    anim("Victory", "Victory"); anim("Head", "Stand")
    os.makedirs(OUT, exist_ok=True)
    sheet.save(os.path.join(OUT, f"Costume{ID:03d}.png"))
    json.dump({"Frames": out_frames, "NamedAnimations": na, "SubPositions": "", "Version": "Neoarc's Sprite v2.0"},
              open(os.path.join(OUT, f"Costume{ID:03d}.sprite"), "w", newline="\n"), indent="\t")
    print(f"wrote Costume{ID:03d}.png/.sprite: {len(used)} frames {W}x{H}, feet at ({AX},{AY}) (ROM frames {used})")


if __name__ == "__main__":
    main()
