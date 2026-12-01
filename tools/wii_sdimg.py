"""Put files into a FAT32 SD card image for Dolphin (ours, for tools/dolphin_hidden.ps1).

Dolphin's "SD sync folder" is not applied when a DOL is booted from the command line (-e boot.dol), so the
virtual SD card stayed empty and the Wii build found no MultiverseRevival.pak. This writes the files straight into a
copy of a blank FAT32 image that Dolphin made (no partition table, the BPB at sector 0), with long file names:

    python -I tools/wii_sdimg.py --blank build/wii/sdimg/blank.raw --out <Dolphin User>/Load/WiiSD.raw --put build/wii/sd

Every file under --put lands at the same path from the card's root (apps/MultiverseRevival/boot.dol ...). Reading the
card back after a run: 7-Zip opens FAT images (7z x WiiSD.raw).
Only what this needs: a fresh copy of the blank image each time, files appended in cluster order, no deletes.
"""
import argparse
import os
import shutil
import struct


class Fat32:
    def __init__(self, path):
        self.f = open(path, "r+b")
        bpb = self.f.read(512)
        if bpb[82:90] != b"FAT32   ":
            raise SystemExit("not a FAT32 image without a partition table: " + path)
        self.bps = struct.unpack_from("<H", bpb, 11)[0]
        self.spc = bpb[13]
        reserved = struct.unpack_from("<H", bpb, 14)[0]
        self.nfats = bpb[16]
        self.fatsz = struct.unpack_from("<I", bpb, 36)[0]
        self.root = struct.unpack_from("<I", bpb, 44)[0]
        self.fsinfo = struct.unpack_from("<H", bpb, 48)[0]
        total = struct.unpack_from("<I", bpb, 32)[0]
        self.cs = self.bps * self.spc
        self.fat_off = reserved * self.bps
        self.data_off = (reserved + self.nfats * self.fatsz) * self.bps
        self.nclusters = (total - reserved - self.nfats * self.fatsz) // self.spc + 2
        self.f.seek(self.fat_off)
        raw = self.f.read(self.fatsz * self.bps)
        self.fat = list(struct.unpack_from("<%dI" % (len(raw) // 4), raw))
        self.next_free = 3

    def close(self):
        raw = struct.pack("<%dI" % len(self.fat), *self.fat)
        for i in range(self.nfats):
            self.f.seek(self.fat_off + i * self.fatsz * self.bps)
            self.f.write(raw)
        # FSInfo: free count / next free unknown, so libfat and Windows recount.
        self.f.seek(self.fsinfo * self.bps + 488)
        self.f.write(struct.pack("<II", 0xFFFFFFFF, 0xFFFFFFFF))
        self.f.close()

    def coff(self, c):
        return self.data_off + (c - 2) * self.cs

    def alloc(self, n):
        out = []
        c = self.next_free
        while len(out) < n:
            if c >= min(self.nclusters, len(self.fat)):
                raise SystemExit("SD image full")
            if self.fat[c] & 0x0FFFFFFF == 0:
                out.append(c)
            c += 1
        self.next_free = c
        for a, b in zip(out, out[1:]):
            self.fat[a] = b
        self.fat[out[-1]] = 0x0FFFFFFF
        return out

    def chain(self, c):
        out = []
        while 2 <= c < 0x0FFFFFF8:
            out.append(c)
            c = self.fat[c] & 0x0FFFFFFF
        return out

    def write_clusters(self, clusters, data):
        for i, c in enumerate(clusters):
            part = data[i * self.cs:(i + 1) * self.cs]
            self.f.seek(self.coff(c))
            self.f.write(part.ljust(self.cs, b"\0"))

    # --- directories ---
    def dir_entries(self, dclus):
        """(cluster list, bytes) of a directory."""
        cl = self.chain(dclus)
        buf = bytearray()
        for c in cl:
            self.f.seek(self.coff(c))
            buf += self.f.read(self.cs)
        return cl, buf

    def find(self, dclus, name):
        _, buf = self.dir_entries(dclus)
        lfn = ""
        for i in range(0, len(buf), 32):
            e = buf[i:i + 32]
            if e[0] == 0:
                break
            if e[0] == 0xE5:
                lfn = ""
                continue
            if e[11] == 0x0F:
                part = (e[1:11] + e[14:26] + e[28:32]).decode("utf-16-le", "replace").split("\0")[0].rstrip("￿")
                lfn = part + lfn if not (e[0] & 0x40) else part
                continue
            short = e[0:8].decode("ascii", "replace").rstrip() + ("." + e[8:11].decode("ascii", "replace").rstrip() if e[8:11].strip() else "")
            n = lfn or short
            lfn = ""
            if n.lower() == name.lower():
                return (struct.unpack_from("<H", e, 20)[0] << 16) | struct.unpack_from("<H", e, 26)[0]
        return None

    def add_entries(self, dclus, raw_entries):
        cl, buf = self.dir_entries(dclus)
        need = len(raw_entries)
        # first run of `need` free slots at the end (we never delete, so free space is at the end)
        start = None
        for i in range(0, len(buf), 32):
            if buf[i] == 0:
                start = i
                break
        if start is None or len(buf) - start < need * 32:
            extra = (need * 32 - (len(buf) - (start if start is not None else len(buf))) + self.cs - 1) // self.cs
            new = self.alloc(extra)
            self.fat[cl[-1]] = new[0]
            self.write_clusters(new, b"")
            cl += new
            if start is None:
                start = len(buf)
            buf += bytes(len(new) * self.cs)
        for k, e in enumerate(raw_entries):
            buf[start + k * 32:start + (k + 1) * 32] = e
        self.write_clusters(cl, bytes(buf))

    def short_name(self, dclus, name, n):
        base, ext = os.path.splitext(name)
        keep = "".join(ch for ch in base.upper() if ch.isalnum())[:6] or "FILE"
        ext = "".join(ch for ch in ext[1:].upper() if ch.isalnum())[:3]
        return ("%s~%d" % (keep, n)).ljust(8)[:8].encode() + ext.ljust(3).encode()

    def make_entries(self, dclus, name, attr, first, size):
        n = 1
        sn = self.short_name(dclus, name, n)
        _, buf = self.dir_entries(dclus)
        existing = {bytes(buf[i:i + 11]) for i in range(0, len(buf), 32)}
        while sn in existing:
            n += 1
            sn = self.short_name(dclus, name, n)
        csum = 0
        for b in sn:
            csum = (((csum & 1) << 7) + (csum >> 1) + b) & 0xFF
        u = name.encode("utf-16-le") + b"\0\0"
        chunks = [u[i:i + 26] for i in range(0, len(u), 26)]
        chunks = [c.ljust(26, b"\xff") for c in chunks]
        lfns = []
        for seq, c in enumerate(chunks, 1):
            e = bytearray(32)
            e[0] = seq | (0x40 if seq == len(chunks) else 0)
            e[1:11] = c[0:10]
            e[11] = 0x0F
            e[13] = csum
            e[14:26] = c[10:22]
            e[28:32] = c[22:26]
            lfns.append(bytes(e))
        e = bytearray(32)
        e[0:11] = sn
        e[11] = attr
        # 2026-01-01 00:00 (date only matters to people)
        struct.pack_into("<HH", e, 22, 0, ((2026 - 1980) << 9) | (1 << 5) | 1)
        struct.pack_into("<HH", e, 14, 0, ((2026 - 1980) << 9) | (1 << 5) | 1)
        struct.pack_into("<H", e, 20, first >> 16)
        struct.pack_into("<H", e, 26, first & 0xFFFF)
        struct.pack_into("<I", e, 28, size)
        return list(reversed(lfns)) + [bytes(e)]

    def mkdir(self, dclus, name):
        found = self.find(dclus, name)
        if found:
            return found
        (c,) = self.alloc(1)
        dot = bytearray(32)
        dot[0:11] = b".          "
        dot[11] = 0x10
        struct.pack_into("<H", dot, 20, c >> 16)
        struct.pack_into("<H", dot, 26, c & 0xFFFF)
        dotdot = bytearray(32)
        dotdot[0:11] = b"..         "
        dotdot[11] = 0x10
        parent = 0 if dclus == self.root else dclus
        struct.pack_into("<H", dotdot, 20, parent >> 16)
        struct.pack_into("<H", dotdot, 26, parent & 0xFFFF)
        self.write_clusters([c], bytes(dot) + bytes(dotdot))
        self.add_entries(dclus, self.make_entries(dclus, name, 0x10, c, 0))
        return c

    def put_file(self, dclus, name, path):
        data = open(path, "rb").read()
        first = 0
        if data:
            cl = self.alloc((len(data) + self.cs - 1) // self.cs)
            self.write_clusters(cl, data)
            first = cl[0]
        self.add_entries(dclus, self.make_entries(dclus, name, 0x20, first, len(data)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--blank", required=True, help="a blank FAT32 image (Dolphin makes one when WiiSD.raw is missing)")
    ap.add_argument("--out", required=True)
    ap.add_argument("--put", required=True, help="folder whose contents go to the card's root")
    a = ap.parse_args()
    shutil.copyfile(a.blank, a.out)
    fs = Fat32(a.out)
    count = 0
    for top, dirs, files in os.walk(a.put):
        rel = os.path.relpath(top, a.put)
        d = fs.root
        if rel != ".":
            for part in rel.replace("\\", "/").split("/"):
                d = fs.mkdir(d, part)
        for name in sorted(files):
            fs.put_file(d, name, os.path.join(top, name))
            count += 1
        dirs.sort()
    fs.close()
    print("SD image %s: %d files from %s" % (a.out, count, a.put))


if __name__ == "__main__":
    main()
