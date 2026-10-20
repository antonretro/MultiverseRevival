"""Read/write Mario Multiverse level files.

Formats:
  2019 (.map)       : JSON text (jsoncpp StyledWriter layout).
  2025 (.sfmb_map)  : b"Neoarc's bJson v0.1|" + MessagePack payload.

Usage:
  python -I sfmb_map.py dump <file>            -> pretty JSON to stdout
  python -I sfmb_map.py tojson <in> <out.json>
  python -I sfmb_map.py tobjson <in.json> <out.sfmb_map>
"""
import sys, json
import msgpack

BJSON_MAGIC = b"Neoarc's bJson v0.1|"

def load(path):
    data = open(path, "rb").read()
    if data.startswith(BJSON_MAGIC):
        return msgpack.unpackb(data[len(BJSON_MAGIC):], raw=False, strict_map_key=False)
    return json.loads(data.decode("utf-8-sig"))

def save_bjson(obj, path):
    # use_single_float=False: the originals store coordinates as float64 (0xcb)
    open(path, "wb").write(BJSON_MAGIC + msgpack.packb(obj, use_bin_type=True, use_single_float=False))

if __name__ == "__main__":
    cmd = sys.argv[1]
    if cmd == "dump":
        print(json.dumps(load(sys.argv[2]), indent=1, ensure_ascii=False))
    elif cmd == "tojson":
        json.dump(load(sys.argv[2]), open(sys.argv[3], "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    elif cmd == "tobjson":
        save_bjson(json.load(open(sys.argv[2], encoding="utf-8")), sys.argv[3])
