"""Index existing optional theme packs for browser range reads. No game assets in the index."""
import json, struct, sys
from pathlib import Path
from urllib.parse import unquote

def index(path):
    with path.open("rb") as f:
        f.seek(-32, 2)
        start, offset, size, magic = struct.unpack("<QQQ8s", f.read(32))
        if magic != b"MVRPACK1" or size > 16*1024*1024:
            raise ValueError(path)
        f.seek(offset)
        for _ in range(int.from_bytes(f.read(4),"little")):
            name = f.read(int.from_bytes(f.read(2),"little")).decode("utf8")
            pos, length, raw, method = struct.unpack("<QQQB", f.read(25))
            if not name.startswith("Data/") or ".." in name.split("/") or "\\" in name:
                continue
            if method not in (0,1,2) or start+pos+length>offset:
                raise ValueError(name)
            if method == 2:
                resume = f.tell()
                f.seek(start+pos)
                target = f.read(length).decode("utf8")
                f.seek(resume)
                yield name, target
                continue
            yield name, start+pos, length, raw, method

def build(root, out):
    out.mkdir(parents=True, exist_ok=True)
    catalog = {}
    for pack in json.loads((root/"packs.json").read_text(encoding="utf8"))["packs"]:
        if pack["kind"] not in ("core","style"):
            continue
        name = Path(unquote(pack["urls"][0])).name
        path = root/"packs"/name
        if not path.is_file() or path.stat().st_size != pack["size"]:
            raise ValueError(name)
        entries = list(index(path))
        key = pack["sha256"][:20]
        (out/(key+".json")).write_text(json.dumps(entries,separators=(",",":")))
        catalog[pack["id"]] = dict(styles=pack["styles"], url=name, index=key, requires=pack["requires"])
    (out/"catalog.json").write_text(json.dumps(catalog,separators=(",",":")))
    print(len(catalog),"packs indexed")

if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]))

