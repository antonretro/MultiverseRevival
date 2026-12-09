"""Phase 3 draw check, original side: every sprite Demo 2.1 queues for its first play frame.

Launches E:/mvr_audit/orig_demo21/Mario.exe -nosound -nobgm -t <copy of the map> on the hidden desktop (same guard as
orig_dump.py: aborts if a window of it ever shows on the user's desktop), BELOW_NORMAL priority. Once the game state is
TestPlay (25), the first two bytes of the draw-queue flush are patched with `jmp $`; when the render thread spins
there, the whole queue of that frame is read from memory and the process is killed. Nothing is drawn yet at that point.

[C] Demo 2.1 (ImageBase 0x00400000):
  FUN_005c7fa0  queue flush (ECX = queue): vector<record*> at +0x14/+0x18, stable-sorted ascending by record+0 (priority)
  FUN_005a6590 / FUN_005a6770  queue a sprite frame; record (0x44 bytes, FUN_005a6dc0 pool):
     +0x00 priority, +0x08 Sprite*, +0x0C float x, +0x10 float y, +0x14 frame index, +0x18 byte flip x, +0x19 byte flip y,
     +0x1C colour ARGB, +0x20 / +0x24 float scale x / y  (offsets of the stores in FUN_005a6590)
  Sprite: +0x14 NaString .sprite path, +0x2C NaString name, +0x40 NaString image name, +0x68 Image*,
          +0x70 / +0x74 vector<Frame> (0x38 bytes each)                                         [I: read at runtime]
  Frame:  +0x04 left, +0x08 top, +0x0C right, +0x10 bottom (pixels in the image), +0x14 / +0x18 float anchor x / y [I]
  Image:  +0x0C NaString PNG path                                                                  [I]
  Game (pointer at 0x00CA7A54): +0xAC state (+8 id), +0xC4 camera (+0x14..+0x20 float x0, y0, x1, y1 [C] FUN_0059f5c0),
          +0xEC tick
Usage: python -I orig_draw.py --map <file.sfmb_map> --out <draw.json> [--demo-dir E:\\mvr_audit\\orig_demo21] [--timeout 40]
"""
import argparse
import ctypes
import hashlib
import json
import os
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import orig_dump as od  # noqa: E402

k32 = od.kernel32
RVA_GAME = 0x00CA7A54
G_STATE, G_STAGE, G_CAMERA, G_TICK = 0xAC, 0xC0, 0xC4, 0xEC
VA_FLUSH = 0x005C7FA0


def read_queue(m, q):
    b, e = m.u32(q + 0x14), m.u32(q + 0x18)
    if not b or e <= b or e - b > 4 * 200000:
        return [], {}
    ptrs = struct.unpack(f"<{(e - b) // 4}I", m.read(b, e - b))
    sprites, out = {}, []
    for p in ptrs:
        raw = m.read(p, 0x44)
        if not raw:
            continue
        pri, _, sp, x, y, fr = struct.unpack_from("<IIIffI", raw, 0)
        flx, fly = raw[0x18], raw[0x19]
        color, sx, sy = struct.unpack_from("<Iff", raw, 0x1C)
        if sp not in sprites:
            fb, fe = m.u32(sp + 0x70), m.u32(sp + 0x74)
            img = m.u32(sp + 0x68)
            sprites[sp] = {"sprite": m.nastring(sp + 0x14), "name": m.nastring(sp + 0x2C),
                           "image_name": m.nastring(sp + 0x40), "png": m.nastring(img + 0x0C) if img else None,
                           "fb": fb, "n": (fe - fb) // 0x38 if fe >= fb else 0, "frames": {}}
        S = sprites[sp]
        if fr not in S["frames"]:
            if fr < S["n"]:
                l, t, r, bt = struct.unpack("<4i", m.read(S["fb"] + fr * 0x38 + 4, 16))
                ax, ay = struct.unpack("<2f", m.read(S["fb"] + fr * 0x38 + 0x14, 8))
                S["frames"][fr] = (l, t, r - l, bt - t, ax, ay)
            else:
                S["frames"][fr] = None
        f = S["frames"][fr]
        out.append({"pri": pri, "sprite": f"{sp:#x}", "frame": fr, "x": x, "y": y, "flip": flx | (fly << 1),
                    "color": color, "scale": [sx, sy], "src": list(f[:4]) if f else None,
                    "anchor": list(f[4:]) if f else None})
    sprites_out = {f"{k:#x}": {kk: vv for kk, vv in v.items() if kk not in ("fb", "frames")} for k, v in sprites.items()}
    return out, sprites_out


def run(map_path, out_path, demo_dir, timeout):
    with open(map_path, "rb") as f:
        blob = f.read()
    td = os.path.join(demo_dir, "Resources", "Map", "ParityTest")
    os.makedirs(td, exist_ok=True)
    run_map = os.path.join(td, f"d_{hashlib.sha1(blob).hexdigest()[:8]}_{os.getpid()}.sfmb_map")
    with open(run_map, "wb") as f:
        f.write(blob)
    k32.SetErrorMode(0x0001 | 0x0002 | 0x8000)
    si = od.STARTUPINFOW()
    si.cb = ctypes.sizeof(si)
    si.lpDesktop = od.hidden_desktop()
    si.dwFlags = 0x1
    si.wShowWindow = 7
    pi = od.PROCESS_INFORMATION()
    exe = os.path.join(demo_dir, "Mario.exe")
    cmd = ctypes.create_unicode_buffer(f'"{exe}" -nosound -nobgm -t "{run_map}"')
    res = {"map": os.path.abspath(map_path), "error": None}
    if not k32.CreateProcessW(exe, cmd, None, None, False, od.CREATE_SUSPENDED | od.BELOW_NORMAL_PRIORITY_CLASS, None,
                              demo_dir, ctypes.byref(si), ctypes.byref(pi)):
        raise OSError(f"CreateProcessW failed: {ctypes.get_last_error()}")
    h = pi.hProcess
    m = od.Mem(h)
    t0 = time.time()
    try:
        k32.ResumeThread(pi.hThread)
        base = None
        while not base and time.time() - t0 < 10:
            base = od.wow64_image_base(h)
        if not base:
            raise RuntimeError("no image base")
        delta = base - od.IMAGE_BASE
        fl = VA_FLUSH + delta
        # Test play picks rand() % n of the stage's PlayableCharacters (FUN_0058e700, `call _rand` @0058e988). Patched to
        # xor eax,eax so the first listed character always starts; draw_dump.cpp does the same. MVR_CAP_CHAR=off keeps rand.
        if os.environ.get("MVR_CAP_CHAR", "first") == "first":
            pa = 0x58E988 + delta
            if m.read(pa, 5) != bytes.fromhex("e863d13f00"):
                raise RuntimeError("unexpected bytes at the test-play character pick")
            m.write(pa, bytes.fromhex("31c0909090"))
        game, patched, states = 0, False, []
        while True:
            if time.time() - t0 > timeout:
                raise RuntimeError(f"timeout (states seen {states})")
            code = ctypes.c_ulong()
            k32.GetExitCodeProcess(h, ctypes.byref(code))
            if code.value != 259:
                raise RuntimeError(f"Mario.exe exited (states seen {states})")
            if od.visible_windows_of(pi.dwProcessId):
                raise RuntimeError("a Mario.exe window became visible on the user's desktop: aborted")
            if not game:
                game = m.u32(RVA_GAME + delta)
                time.sleep(0.005)
                continue
            st = m.u32(game + G_STATE)
            sid = m.i32(st + 8) if st else -1
            if not states or states[-1] != sid:
                states.append(sid)
            if not patched and sid == 25:
                if m.read(fl, 1) != b"\x55":
                    raise RuntimeError("unexpected bytes at the queue flush")
                m.write(fl, b"\xEB\xFE")
                patched = True
            if patched:
                th, ctx = od.find_spinning(pi.dwProcessId, fl)
                if th:
                    res["tick"] = m.i32(game + G_TICK)
                    res["state"] = sid
                    cam = m.u32(game + G_CAMERA)
                    res["cam"] = [m.f32(cam + o) for o in (0x14, 0x18, 0x1C, 0x20)] if cam else None
                    res["draws"], res["sprites"] = read_queue(m, ctx.Ecx)
                    res["seconds"] = round(time.time() - t0, 2)
                    break
            time.sleep(0.002)
    except Exception as e:  # noqa: BLE001
        res["error"] = str(e)
    finally:
        k32.TerminateProcess(h, 1)
        k32.WaitForSingleObject(h, 5000)
        k32.CloseHandle(pi.hThread)
        k32.CloseHandle(h)
        try:
            os.remove(run_map)
        except OSError:
            pass
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(res, f)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--map", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--demo-dir", default=r"E:\mvr_audit\orig_demo21")
    ap.add_argument("--timeout", type=float, default=40)
    a = ap.parse_args()
    r = run(a.map, a.out, a.demo_dir, a.timeout)
    print(r["error"] or f"{len(r['draws'])} draws, tick {r.get('tick')}, {r.get('seconds')} s")
    sys.exit(0 if not r["error"] else 2)


if __name__ == "__main__":
    main()
