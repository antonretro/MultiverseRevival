"""Runtime proof for the sub-stage AbilityFlag compare rule: who touches Stage+0x300 in Demo 2.1?

Runs E:/mvr_audit/orig_demo21/Mario.exe -nosound -nobgm -t <map> on the hidden desktop under a minimal debugger
(DEBUG_ONLY_THIS_PROCESS, ctypes only) and:
  1. puts an int3 on Stage::LoadJsonMap (FUN_00578db0). The first call is the root stage; every nested call is a
     sub-stage (its +0x480 parent is set by the caller [C] _global.c:280548-280566). The sub-stage object already
     exists (its ctor FUN_00577620 zeroes +0x300 at 0x57783f) but none of its properties are loaded yet.
  2. on each sub-stage entry, arms a hardware data breakpoint (DR0..DR2, RW, 4 bytes) on <sub-stage>+0x300
     (AbilityFlag, [C] FUN_00575730 lea eax,[esi+0x300] in the property table) in every thread, present and future.
     `--watch root` arms DR3 on the root stage instead (control: proves the watch sees the per-tick readers).
  3. once TestPlay (state 25) has a Mario, installs an input replay at Player+0x04 (as orig_tracer.py) so the
     player walks into the sub-stage, plays there, and (with the default script) falls in a pit.
Every access is logged with the instruction after it (data breakpoints trap after the access), the function it is in
(functions.tsv), the game state id and which stage Game+0xC0 points at.

Usage:
  python -I ability_watch.py --map <file> --out <json> [--watch sub|root] [--seconds 25] [--script <json>]
Writes {"accesses": [...], "by_function": {...}, "trace": [...per polled tick...], "substages": [...]}.
"""
import argparse
import bisect
import collections
import ctypes
import ctypes.wintypes as wt
import hashlib
import json
import os
import struct
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import orig_dump as od  # noqa: E402

k32 = od.kernel32
IMAGE_BASE = od.IMAGE_BASE
VA_LOADJSONMAP = od.VA_LOADJSONMAP
RVA_GAME_PTR = 0x00CA7A54
G_STATE, G_PLAYER, G_STAGE, G_TICK = 0xAC, 0xBC, 0xC0, 0xEC
P_REPLAY, P_MARIO = 0x04, 0x48
O_X, O_Y, O_VX = 0x80, 0x84, 0x88
S_ABILITY, S_PARENT, S_IS_SUB, S_NAME = 0x300, 0x480, 0x408, 0x428
VA_LOADJSONMAP_RET = 0x005787F1  # return address of the top-level call in slot 7 FUN_00578750 [C]
VA_STAGE_LOAD = 0x005781B0  # Stage vtable slot 6, called by Game::GoToStage FUN_00545da0 for a stage not embedded [C]

DEBUG_ONLY_THIS_PROCESS = 0x2
INT3 = bytes([0xCC])
EXCEPTION_DEBUG_EVENT, CREATE_THREAD_DEBUG_EVENT, CREATE_PROCESS_DEBUG_EVENT = 1, 2, 3
EXIT_THREAD_DEBUG_EVENT, EXIT_PROCESS_DEBUG_EVENT, LOAD_DLL_DEBUG_EVENT = 4, 5, 6
DBG_CONTINUE, DBG_EXCEPTION_NOT_HANDLED = 0x00010002, 0x80010001
BP_CODES = (0x80000003, 0x4000001F)
SS_CODES = (0x80000004, 0x4000001E)
WOW64_CONTEXT_DEBUG_REGISTERS = 0x00010010
CTX_ALL = od.WOW64_CONTEXT_CONTROL | od.WOW64_CONTEXT_INTEGER | WOW64_CONTEXT_DEBUG_REGISTERS


class EXCEPTION_RECORD(ctypes.Structure):
    _fields_ = [("ExceptionCode", wt.DWORD), ("ExceptionFlags", wt.DWORD), ("ExceptionRecord", ctypes.c_void_p),
                ("ExceptionAddress", ctypes.c_void_p), ("NumberParameters", wt.DWORD),
                ("ExceptionInformation", ctypes.c_size_t * 15)]


class EXCEPTION_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("ExceptionRecord", EXCEPTION_RECORD), ("dwFirstChance", wt.DWORD)]


class CREATE_THREAD_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hThread", wt.HANDLE), ("lpThreadLocalBase", ctypes.c_void_p), ("lpStartAddress", ctypes.c_void_p)]


class CREATE_PROCESS_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hFile", wt.HANDLE), ("hProcess", wt.HANDLE), ("hThread", wt.HANDLE),
                ("lpBaseOfImage", ctypes.c_void_p), ("dwDebugInfoFileOffset", wt.DWORD), ("nDebugInfoSize", wt.DWORD),
                ("lpThreadLocalBase", ctypes.c_void_p), ("lpStartAddress", ctypes.c_void_p),
                ("lpImageName", ctypes.c_void_p), ("fUnicode", wt.WORD)]


class LOAD_DLL_DEBUG_INFO(ctypes.Structure):
    _fields_ = [("hFile", wt.HANDLE), ("lpBaseOfDll", ctypes.c_void_p), ("dwDebugInfoFileOffset", wt.DWORD),
                ("nDebugInfoSize", wt.DWORD), ("lpImageName", ctypes.c_void_p), ("fUnicode", wt.WORD)]


class _U(ctypes.Union):
    _fields_ = [("Exception", EXCEPTION_DEBUG_INFO), ("CreateThread", CREATE_THREAD_DEBUG_INFO),
                ("CreateProcessInfo", CREATE_PROCESS_DEBUG_INFO), ("LoadDll", LOAD_DLL_DEBUG_INFO),
                ("pad", ctypes.c_ubyte * 176)]


class DEBUG_EVENT(ctypes.Structure):
    _fields_ = [("dwDebugEventCode", wt.DWORD), ("dwProcessId", wt.DWORD), ("dwThreadId", wt.DWORD), ("u", _U)]


k32.WaitForDebugEvent.argtypes = [ctypes.POINTER(DEBUG_EVENT), wt.DWORD]
k32.ContinueDebugEvent.argtypes = [wt.DWORD, wt.DWORD, wt.DWORD]
k32.Wow64SetThreadContext.argtypes = [wt.HANDLE, ctypes.POINTER(od.WOW64_CONTEXT)]
k32.VirtualAllocEx.restype = ctypes.c_void_p
k32.VirtualAllocEx.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_size_t, wt.DWORD, wt.DWORD]

FUNCS_TSV = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "..", "recovery", "export",
                         "MarioDemo21", "functions.tsv")


def load_functions():
    starts, names = [], {}
    path = os.path.abspath(FUNCS_TSV)
    if not os.path.exists(path):  # worktrees have no recovery/ export: use the main checkout's copy
        path = r"C:\Users\Anthony\Documents\Projects\Game-Development\MultiverseRevival\recovery\export\MarioDemo21\functions.tsv"
    with open(path, encoding="utf-8") as f:
        for line in f:
            p = line.split("\t")
            if p[0] == "address":
                continue
            a = int(p[0], 16)
            starts.append(a)
            names[a] = (p[1], int(p[3]))
    starts.sort()
    return starts, names


def func_of(starts, names, va):
    i = bisect.bisect_right(starts, va) - 1
    if i < 0:
        return None
    a = starts[i]
    return f"{a:08x}" if va < a + names[a][1] + 1 else None


def expand_script(obj):
    btn = {"left": 1, "right": 2, "up": 4, "down": 8, "jump": 0x10, "run": 0x20, "spin": 0x100}
    n = int(obj.get("ticks", 600))
    arr = [0] * (n + 16)
    for r in obj.get("ranges", []):
        m = int(r.get("mask", 0))
        for b in r.get("buttons", []):
            m |= btn[b]
        for i in range(max(0, r["start"]), min(len(arr), r["end"])):
            arr[i] |= m
    return arr


DEFAULT_SCRIPT = {"ticks": 900, "ranges": [{"start": 5, "end": 90, "buttons": ["down"]},
                                           {"start": 200, "end": 900, "buttons": ["right"]},
                                           {"start": 260, "end": 275, "buttons": ["jump"]}]}


def run(map_path, out_path, demo_dir, watch, seconds, script):
    starts, names = load_functions()
    exe = os.path.join(demo_dir, "Mario.exe")
    with open(map_path, "rb") as f:
        blob = f.read()
    test_dir = os.path.join(demo_dir, "Resources", "Map", "ParityTest")
    os.makedirs(test_dir, exist_ok=True)
    run_map = os.path.join(test_dir, "w_" + hashlib.sha1(blob).hexdigest()[:8] + ".sfmb_map")
    with open(run_map, "wb") as f:
        f.write(blob)
    k32.SetErrorMode(0x0001 | 0x0002 | 0x8000)
    si = od.STARTUPINFOW()
    si.cb = ctypes.sizeof(si)
    si.lpDesktop = od.hidden_desktop()
    si.dwFlags = 0x1
    si.wShowWindow = 7
    pi = od.PROCESS_INFORMATION()
    cmd = ctypes.create_unicode_buffer(f'"{exe}" -nosound -nobgm -t "{run_map}"')
    if not k32.CreateProcessW(exe, cmd, None, None, False, DEBUG_ONLY_THIS_PROCESS, None, demo_dir,
                              ctypes.byref(si), ctypes.byref(pi)):
        raise OSError(f"CreateProcessW failed: {ctypes.get_last_error()}")
    h = pi.hProcess
    m = od.Mem(h)
    res = {"map": os.path.abspath(map_path), "watch": watch, "error": None, "accesses": [], "substages": [],
           "trace": [], "events": []}
    threads = {}  # tid -> handle
    delta = None
    entry = None
    root = None
    dr = [0, 0, 0, 0]  # armed linear addresses
    pending_reinsert = {}
    bps = {}
    known = {}  # stage ptr -> label
    order = []
    slot_next = [0]

    def label_of(p):
        return known.get(p, f"{p:#x}" if p else "none")

    def register(p, kind, how):
        nonlocal root
        if p in known:
            return
        n = sum(1 for v in known.values() if v.startswith(kind))
        lab = f"{kind}{n}"
        known[p] = lab
        info = {"label": lab, "ptr": f"{p:#x}", "how": how, "ability_now": m.u32(p + S_ABILITY),
                "t": round(time.perf_counter() - t0, 3)}
        if kind != "root" and kind != "load":
            info.update(parent=label_of(m.u32(p + S_PARENT)), is_sub=m.u8(p + S_IS_SUB), name=m.nastring(p + S_NAME))
        res["substages"].append(info)
        if kind == "root":
            root = p
            if watch == "root":
                dr[3] = p + S_ABILITY
        elif watch == "sub":
            dr[slot_next[0] % 3] = p + S_ABILITY
            slot_next[0] += 1
        for t in threads.values():
            k32.SuspendThread(t)
            arm(t)
            k32.ResumeThread(t)
    replay_installed = False
    game = 0
    last_tick = None
    t0 = time.perf_counter()

    def dr7():
        v = 0
        for i, a in enumerate(dr):
            if a:
                v |= (1 << (2 * i)) | (0b11 << (16 + 4 * i)) | (0b11 << (18 + 4 * i))
        return v

    def arm(th):
        c = od.WOW64_CONTEXT()
        c.ContextFlags = WOW64_CONTEXT_DEBUG_REGISTERS
        if not k32.Wow64GetThreadContext(th, ctypes.byref(c)):
            return False
        for i in range(4):
            c.Dr[i] = dr[i]
        c.Dr[5] = dr7()
        return bool(k32.Wow64SetThreadContext(th, ctypes.byref(c)))

    def where():
        g = game
        st = m.u32(g + G_STATE) if g else 0
        sid = m.i32(st + 8) if st else -1
        cur = m.u32(g + G_STAGE) if g else 0
        return sid, cur

    try:
        ev = DEBUG_EVENT()
        while time.perf_counter() - t0 < seconds:
            if delta is not None and od.visible_windows_of(pi.dwProcessId):
                raise RuntimeError("a Mario.exe window became visible on the user's desktop: aborted")
            got = k32.WaitForDebugEvent(ctypes.byref(ev), 5)
            if got:
                code = ev.dwDebugEventCode
                cont = DBG_CONTINUE
                if code == CREATE_PROCESS_DEBUG_EVENT:
                    info = ev.u.CreateProcessInfo
                    if info.hFile:
                        k32.CloseHandle(info.hFile)
                    threads[ev.dwThreadId] = info.hThread
                    base = info.lpBaseOfImage or IMAGE_BASE
                    delta = base - IMAGE_BASE
                    entry = VA_LOADJSONMAP + delta
                    if m.read(entry, 1) != b"\x55":
                        raise RuntimeError(f"unexpected byte at LoadJsonMap {m.read(entry, 2)!r}")
                    for va in (VA_LOADJSONMAP, VA_STAGE_LOAD):
                        bps[va + delta] = m.read(va + delta, 1)
                        m.write(va + delta, INT3)
                elif code == CREATE_THREAD_DEBUG_EVENT:
                    threads[ev.dwThreadId] = ev.u.CreateThread.hThread
                    if any(dr):
                        arm(ev.u.CreateThread.hThread)
                elif code == EXIT_THREAD_DEBUG_EVENT:
                    threads.pop(ev.dwThreadId, None)
                elif code == LOAD_DLL_DEBUG_EVENT:
                    if ev.u.LoadDll.hFile:
                        k32.CloseHandle(ev.u.LoadDll.hFile)
                elif code == EXIT_PROCESS_DEBUG_EVENT:
                    res["error"] = res["error"] or "process exited"
                    break
                elif code == EXCEPTION_DEBUG_EVENT:
                    rec = ev.u.Exception.ExceptionRecord
                    ecode = rec.ExceptionCode
                    addr = rec.ExceptionAddress or 0
                    th = threads.get(ev.dwThreadId)
                    if ecode in BP_CODES and addr in bps and th:
                        c = od.WOW64_CONTEXT()
                        c.ContextFlags = CTX_ALL
                        k32.Wow64GetThreadContext(th, ctypes.byref(c))
                        if addr == entry:
                            ret = m.u32(c.Esp) - delta
                            register(c.Ecx, "root" if ret == VA_LOADJSONMAP_RET else "sub", f"LoadJsonMap ret {ret:#x}")
                        else:
                            register(c.Ecx, "load", "Stage::Load (slot 6)")
                        m.write(addr, bps[addr])
                        c.Eip = addr
                        c.EFlags |= 0x100
                        c.ContextFlags = od.WOW64_CONTEXT_CONTROL
                        k32.Wow64SetThreadContext(th, ctypes.byref(c))
                        pending_reinsert[ev.dwThreadId] = addr
                    elif ecode in BP_CODES:
                        pass  # loader breakpoints (64-bit ntdll, then the WOW64 one)
                    elif ecode in SS_CODES and th:
                        c = od.WOW64_CONTEXT()
                        c.ContextFlags = CTX_ALL
                        k32.Wow64GetThreadContext(th, ctypes.byref(c))
                        dr6 = c.Dr[4]
                        stepped = ev.dwThreadId in pending_reinsert
                        if stepped:
                            m.write(pending_reinsert.pop(ev.dwThreadId), INT3)
                        hit = [i for i in range(4) if dr6 & (1 << i) and dr[i]]
                        for i in hit:
                            va = c.Eip - delta
                            sid, cur = where()
                            res["accesses"].append({
                                "dr": i, "target": label_of(dr[i] - S_ABILITY),
                                "eip_after": f"{va:#x}", "function": func_of(starts, names, va - 1),
                                "value": m.u32(dr[i]), "game_state": sid,
                                "current_stage": label_of(cur),
                                "t": round(time.perf_counter() - t0, 3)})
                        c.Dr[4] = 0
                        c.ContextFlags = WOW64_CONTEXT_DEBUG_REGISTERS
                        k32.Wow64SetThreadContext(th, ctypes.byref(c))
                        if not hit and not stepped and not (dr6 & 0x4000):
                            cont = DBG_EXCEPTION_NOT_HANDLED
                    else:
                        cont = DBG_EXCEPTION_NOT_HANDLED
                    if len(res["events"]) < 200 and not (ecode in SS_CODES and cont == DBG_CONTINUE):
                        res["events"].append({"t": round(time.perf_counter() - t0, 3), "exc": f"{ecode:#x}",
                                              "addr": f"{addr - (delta or 0):#x}", "first": ev.u.Exception.dwFirstChance,
                                              "handled": cont == DBG_CONTINUE})
                k32.ContinueDebugEvent(ev.dwProcessId, ev.dwThreadId, cont)
            if delta is None:
                continue
            # --- poll the game (process is running between events)
            if not game:
                game = m.u32(RVA_GAME_PTR + delta)
                continue
            sid, cur = where()
            player = m.u32(game + G_PLAYER)
            mario = m.u32(player + P_MARIO) if player else 0
            tick = m.i32(game + G_TICK)
            if not replay_installed and sid == 25 and mario:
                inputs = expand_script(script)
                n = len(inputs)
                remote = k32.VirtualAllocEx(h, None, 0x50 + n * 4, 0x3000, 0x04)
                vec = remote + 0x10
                ia = remote + 0x50
                m.write(remote, struct.pack("<IIII", 0, vec, tick, game) + struct.pack("<IIII", 0, ia, ia + n * 4, ia + n * 4)
                        + b"\x00" * 0x30 + struct.pack(f"<{n}I", *inputs))
                m.write(player + P_REPLAY, struct.pack("<I", remote))
                replay_installed = True
                res["replay_start_tick"] = tick
                res["events"].append({"t": round(time.perf_counter() - t0, 3), "what": "replay installed", "tick": tick})
            if tick != last_tick:
                last_tick = tick
                rel = tick - res.get("replay_start_tick", tick)
                if cur and cur not in known:
                    register(cur, "entered", "first seen at Game+0xC0 by polling")
                cs = label_of(cur)
                row = {"tick": rel, "state": sid, "stage": cs}
                if mario:
                    row.update(x=round(m.f32(mario + O_X) or 0, 3), y=round(m.f32(mario + O_Y) or 0, 3),
                               vx=round(m.f32(mario + O_VX) or 0, 3))
                res["trace"].append(row)
    except Exception as e:  # noqa: BLE001
        res["error"] = str(e)
    finally:
        res["ability_final"] = {lab: m.u32(p + S_ABILITY) for p, lab in known.items()}
        res["names_final"] = {lab: m.nastring(p + S_NAME) for p, lab in known.items()}
        res["root_ability_final"] = m.u32(root + S_ABILITY) if root else None
        k32.TerminateProcess(h, 1)
        k32.WaitForSingleObject(h, 5000)
        k32.CloseHandle(pi.hThread)
        k32.CloseHandle(h)
        try:
            os.remove(run_map)
        except OSError:
            pass
    by_fn = collections.Counter((a["target"], a["function"], a["eip_after"]) for a in res["accesses"])
    res["by_function"] = [{"target": t, "function": f, "eip_after": e, "count": n} for (t, f, e), n in by_fn.most_common()]
    stages_seen = collections.Counter(r["stage"] for r in res["trace"])
    res["stages_seen_ticks"] = dict(stages_seen)
    res["states_seen"] = sorted({r["state"] for r in res["trace"]})
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(res, f, indent=1)
    return res


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--map", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--demo-dir", default=r"E:\mvr_audit\orig_demo21")
    ap.add_argument("--watch", choices=("sub", "root", "none"), default="sub")
    ap.add_argument("--seconds", type=float, default=25.0)
    ap.add_argument("--script")
    a = ap.parse_args()
    script = DEFAULT_SCRIPT
    if a.script:
        with open(a.script, encoding="utf-8") as f:
            script = json.load(f)
    r = run(a.map, a.out, a.demo_dir, a.watch, a.seconds, script)
    print(json.dumps({"error": r["error"], "substages": r["substages"], "accesses": len(r["accesses"]),
                      "by_function": r["by_function"][:12], "stages_seen_ticks": r["stages_seen_ticks"],
                      "states_seen": r["states_seen"], "ability_final": r["ability_final"],
                      "names_final": r["names_final"], "root_ability_final": r["root_ability_final"]}, indent=1))


if __name__ == "__main__":
    main()
