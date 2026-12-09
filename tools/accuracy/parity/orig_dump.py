"""Phase 1 load check: dump the level exactly as Mario Multiverse Demo 2.1 parsed it.

Launches E:/mvr_audit/orig_demo21/Mario.exe -nosound -nobgm -t <map> SUSPENDED, patches the first two bytes of
Stage::LoadJsonMap (FUN_00578db0, Stage vtable slot 9 / +0x24) with `jmp $` (EB FE), resumes, and waits until a thread
spins there. It then records `this` (ECX = Stage*), restores the bytes, patches the caller's return address with
`jmp $`, and waits for the top-level call to return. At that moment the stage is fully parsed and not one game tick
has run. The script reads the stage from memory, writes JSON and kills the process (only the one it started).
No debugger and no code injection: only ReadProcessMemory / WriteProcessMemory of two 2-byte patches.

Offsets (Demo 2.1 r101, ImageBase 0x00400000, ASLR handled by reading PEB32.ImageBaseAddress).
[C] = read from code (decomp line or disassembly), [I] = inferred.
  Stage (NaPropertyObjectBase)
    +0x084 vector<shared_ptr<GameObjectBase>> enemies     [C] FUN_00598280: lea ecx,[esi+0x84]; call 0x4606b0
    +0x0B4 vector<shared_ptr> event objects               [C] FUN_0058d5d0: lea ecx,[edi+0xb4]
    +0x0C0 vector<shared_ptr> vehicles                    [C] FUN_0058d690: lea ecx,[edi+0xc0]
    +0x0CC vector<shared_ptr> helmets                     [C] FUN_0058d750: lea ecx,[edi+0xcc]
    +0x16C int MaxPage, +0x170 int MaxVerticalPage        [C] _global.c:279540 (W = [0x16C]*16), FUN_00599450
    +0x174 uint16* tiles, row-major, index = y*W + x       [C] _global.c:279566-279567, FUN_00599450
    +0x2A0 double Version (parsed "vX.Y")                 [C] _global.c:279486
    +0x384 std::map<int,int> items (block index -> type)  [C] FUN_00598100 (end node = this+900)
    +0x39C/+0x3A0 vector<MapObjectBase*>                  [C] FUN_00598170
    +0x3E8 int W tiles, +0x3EC int H tiles                [C] _global.c:279540-279541
    +0x40C/+0x410 vector<Stage*> sub-stages, each loaded by a nested LoadJsonMap (vtable+0x24) with +0x480 = parent
                                                          [C] _global.c:280548-280566
  MapObjectBase: +0x0C px x, +0x10 px y, +0x14 tile x, +0x18 tile y, +0x1C type  [C] FUN_00598170
  GameObjectBase: +0x34 type, +0x80 float x, +0x84 float y                      [C] FUN_00598280, FUN_0058d5d0
  NaPropertyObjectBase (every object and the Stage):
    +0x00 vtable; vtable slot 2 = `mov eax, &classPropertyMap; ret`                [C] FUN_0053b5b0, FUN_004634f0
    +0x04 std::map<NaString, void*> instance map (head, size at +0x08)            [C] FUN_0053af20
    class map node: +0x10 NaString name, +0x24 descriptor (+0x14 type, +0x18 default, +0x2C default tag)
                                                                                  [C] FUN_00465c30, FUN_0053b6d0
    instance map node: +0x10 NaString name, +0x24 storage pointer                 [C] FUN_0053af20
    types: 3 / 0x10000 int32, 4 float, 0xB bool (1 byte), 0x10001/0x10002/0x10004 NaString  [C] FUN_0053b040
  NaString: +0x04 wchar_t* buffer, +0x0C length in chars                          [C] _global.c:279412-279413
  Property loading = FUN_00533c30 (iterates the class map; keys outside it are ignored)  [C]

Usage:
  python -I orig_dump.py --map <file.sfmb_map> --out <dump.json> [--demo-dir E:\\mvr_audit\\orig_demo21] [--timeout 25]
Exit code 0 = dumped; 2 = refused/crashed/timeout (reason in the JSON "error").
"""
import argparse
import base64
import ctypes
import ctypes.wintypes as wt
import hashlib
import json
import os
import struct
import sys
import time

IMAGE_BASE = 0x00400000
VA_LOADJSONMAP = 0x00578DB0
COPY_EXT = ".sfmb_map"  # Demo 2.1 Stage::Load looks for <pack>\<name>.sfmb_map
COPY_SUBDIR = ("ParityTest",)  # folder under Resources\Map for the copy

S_ENEMIES, S_EVENTS, S_VEHICLES, S_HELMETS = 0x84, 0xB4, 0xC0, 0xCC
S_MAXPAGE, S_MAXVPAGE, S_TILES = 0x16C, 0x170, 0x174
S_VERSION = 0x2A0
S_ITEMS = 0x384
S_MAPOBJ_BEGIN, S_MAPOBJ_END = 0x39C, 0x3A0
S_W, S_H = 0x3E8, 0x3EC
S_SUBSTAGES = 0x40C  # vector<Stage*> begin/end at +0x40C/+0x410 [C] _global.c:280548-280566

kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
ntdll = ctypes.WinDLL("ntdll")

CREATE_SUSPENDED = 0x4
BELOW_NORMAL_PRIORITY_CLASS = 0x4000
PROCESS_ALL_ACCESS = 0x1F0FFF
THREAD_ALL = 0x001F03FF
TH32CS_SNAPTHREAD = 0x4
WOW64_CONTEXT_CONTROL = 0x00010001
WOW64_CONTEXT_INTEGER = 0x00010002
PAGE_EXECUTE_READWRITE = 0x40


class STARTUPINFOW(ctypes.Structure):
    _fields_ = [("cb", wt.DWORD), ("lpReserved", wt.LPWSTR), ("lpDesktop", wt.LPWSTR), ("lpTitle", wt.LPWSTR),
                ("dwX", wt.DWORD), ("dwY", wt.DWORD), ("dwXSize", wt.DWORD), ("dwYSize", wt.DWORD),
                ("dwXCountChars", wt.DWORD), ("dwYCountChars", wt.DWORD), ("dwFillAttribute", wt.DWORD),
                ("dwFlags", wt.DWORD), ("wShowWindow", wt.WORD), ("cbReserved2", wt.WORD),
                ("lpReserved2", ctypes.c_void_p), ("hStdInput", wt.HANDLE), ("hStdOutput", wt.HANDLE),
                ("hStdError", wt.HANDLE)]


class PROCESS_INFORMATION(ctypes.Structure):
    _fields_ = [("hProcess", wt.HANDLE), ("hThread", wt.HANDLE), ("dwProcessId", wt.DWORD), ("dwThreadId", wt.DWORD)]


class THREADENTRY32(ctypes.Structure):
    _fields_ = [("dwSize", wt.DWORD), ("cntUsage", wt.DWORD), ("th32ThreadID", wt.DWORD),
                ("th32OwnerProcessID", wt.DWORD), ("tpBasePri", wt.LONG), ("tpDeltaPri", wt.LONG),
                ("dwFlags", wt.DWORD)]


class WOW64_CONTEXT(ctypes.Structure):
    _fields_ = [("ContextFlags", wt.DWORD), ("Dr", wt.DWORD * 6), ("FloatSave", ctypes.c_ubyte * 112),
                ("SegGs", wt.DWORD), ("SegFs", wt.DWORD), ("SegEs", wt.DWORD), ("SegDs", wt.DWORD),
                ("Edi", wt.DWORD), ("Esi", wt.DWORD), ("Ebx", wt.DWORD), ("Edx", wt.DWORD), ("Ecx", wt.DWORD),
                ("Eax", wt.DWORD), ("Ebp", wt.DWORD), ("Eip", wt.DWORD), ("SegCs", wt.DWORD), ("EFlags", wt.DWORD),
                ("Esp", wt.DWORD), ("SegSs", wt.DWORD), ("ExtendedRegisters", ctypes.c_ubyte * 512)]


kernel32.CreateProcessW.argtypes = [wt.LPCWSTR, wt.LPWSTR, ctypes.c_void_p, ctypes.c_void_p, wt.BOOL, wt.DWORD,
                                    ctypes.c_void_p, wt.LPCWSTR, ctypes.POINTER(STARTUPINFOW),
                                    ctypes.POINTER(PROCESS_INFORMATION)]
kernel32.ReadProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                       ctypes.POINTER(ctypes.c_size_t)]
kernel32.WriteProcessMemory.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_void_p, ctypes.c_size_t,
                                        ctypes.POINTER(ctypes.c_size_t)]
kernel32.VirtualProtectEx.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_size_t, wt.DWORD, ctypes.POINTER(wt.DWORD)]
kernel32.FlushInstructionCache.argtypes = [wt.HANDLE, ctypes.c_void_p, ctypes.c_size_t]
kernel32.OpenThread.restype = wt.HANDLE
kernel32.CreateToolhelp32Snapshot.restype = wt.HANDLE
kernel32.Wow64GetThreadContext.argtypes = [wt.HANDLE, ctypes.POINTER(WOW64_CONTEXT)]
kernel32.SuspendThread.argtypes = [wt.HANDLE]
kernel32.ResumeThread.argtypes = [wt.HANDLE]
kernel32.TerminateProcess.argtypes = [wt.HANDLE, wt.UINT]
kernel32.CloseHandle.argtypes = [wt.HANDLE]
ntdll.NtQueryInformationProcess.argtypes = [wt.HANDLE, ctypes.c_int, ctypes.c_void_p, wt.ULONG, ctypes.POINTER(wt.ULONG)]


class Mem:
    def __init__(self, h):
        self.h = h

    def read(self, addr, n):
        if not addr or n <= 0:
            return None
        buf = ctypes.create_string_buffer(n)
        got = ctypes.c_size_t(0)
        if not kernel32.ReadProcessMemory(self.h, ctypes.c_void_p(addr), buf, n, ctypes.byref(got)) or got.value != n:
            return None
        return buf.raw

    def u32(self, a):
        b = self.read(a, 4)
        return struct.unpack("<I", b)[0] if b else 0

    def i32(self, a):
        b = self.read(a, 4)
        return struct.unpack("<i", b)[0] if b else 0

    def f32(self, a):
        b = self.read(a, 4)
        return struct.unpack("<f", b)[0] if b else None

    def f64(self, a):
        b = self.read(a, 8)
        return struct.unpack("<d", b)[0] if b else None

    def u8(self, a):
        b = self.read(a, 1)
        return b[0] if b else 0

    def write(self, addr, data):
        old = wt.DWORD(0)
        kernel32.VirtualProtectEx(self.h, ctypes.c_void_p(addr), len(data), PAGE_EXECUTE_READWRITE, ctypes.byref(old))
        n = ctypes.c_size_t(0)
        ok = kernel32.WriteProcessMemory(self.h, ctypes.c_void_p(addr), data, len(data), ctypes.byref(n))
        kernel32.VirtualProtectEx(self.h, ctypes.c_void_p(addr), len(data), old.value, ctypes.byref(old))
        kernel32.FlushInstructionCache(self.h, ctypes.c_void_p(addr), len(data))
        if not ok:
            raise OSError(f"WriteProcessMemory {addr:#x} failed: {ctypes.get_last_error()}")

    def nastring(self, a):
        buf = self.u32(a + 4)
        n = self.i32(a + 0xC)
        if not buf or n <= 0 or n > 100000:
            return ""
        raw = self.read(buf, n * 2)
        return raw.decode("utf-16le", errors="replace") if raw else ""

    def tree_nodes(self, head, limit=200000):
        """In-order walk of an MSVC std::map/_Tree: node {left, parent, right, color, isnil @+0xD}."""
        out = []
        if not head:
            return out
        root = self.u32(head + 4)
        stack, node = [], root
        while (stack or (node and node != head)) and len(out) < limit:
            while node and node != head and not self.u8(node + 0xD):
                stack.append(node)
                node = self.u32(node)
            if not stack:
                break
            node = stack.pop()
            out.append(node)
            node = self.u32(node + 8)
        return out


def wow64_image_base(h):
    peb32 = ctypes.c_void_p(0)
    rl = wt.ULONG(0)
    st = ntdll.NtQueryInformationProcess(h, 26, ctypes.byref(peb32), ctypes.sizeof(peb32), ctypes.byref(rl))
    if st != 0 or not peb32.value:
        raise OSError(f"NtQueryInformationProcess(ProcessWow64Information) status {st:#x}")
    return Mem(h).u32(peb32.value + 8)


def threads_of(pid):
    snap = kernel32.CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0)
    te = THREADENTRY32()
    te.dwSize = ctypes.sizeof(te)
    tids = []
    if kernel32.Thread32First(snap, ctypes.byref(te)):
        while True:
            if te.th32OwnerProcessID == pid:
                tids.append(te.th32ThreadID)
            if not kernel32.Thread32Next(snap, ctypes.byref(te)):
                break
    kernel32.CloseHandle(snap)
    return tids


def find_spinning(pid, eip):
    """Returns (thread handle [suspended], context) of a thread whose EIP == eip, else (None, None)."""
    for tid in threads_of(pid):
        th = kernel32.OpenThread(THREAD_ALL, False, tid)
        if not th:
            continue
        kernel32.SuspendThread(th)
        ctx = WOW64_CONTEXT()
        ctx.ContextFlags = WOW64_CONTEXT_CONTROL | WOW64_CONTEXT_INTEGER
        if kernel32.Wow64GetThreadContext(th, ctypes.byref(ctx)) and ctx.Eip == eip:
            return th, ctx
        kernel32.ResumeThread(th)
        kernel32.CloseHandle(th)
    return None, None


HIDDEN_DESKTOP = "mvr_parity_hidden"
_desktop_handle = None


def hidden_desktop():
    """Creates (once per process) a separate desktop in the current window station; windows there are never shown."""
    global _desktop_handle
    if _desktop_handle is None:
        user32 = ctypes.WinDLL("user32", use_last_error=True)
        user32.CreateDesktopW.restype = wt.HANDLE
        user32.CreateDesktopW.argtypes = [wt.LPCWSTR, wt.LPCWSTR, ctypes.c_void_p, wt.DWORD, wt.DWORD, ctypes.c_void_p]
        _desktop_handle = user32.CreateDesktopW(HIDDEN_DESKTOP, None, None, 0, 0x10000000, None)  # GENERIC_ALL
        if not _desktop_handle:
            raise OSError(f"CreateDesktopW failed: {ctypes.get_last_error()} (refusing to run on the visible desktop)")
    return HIDDEN_DESKTOP


def visible_windows_of(pid):
    """Windows of `pid` that are visible on the user's (input) desktop: must stay empty."""
    user32 = ctypes.WinDLL("user32")
    found = []

    @ctypes.WINFUNCTYPE(wt.BOOL, wt.HWND, wt.LPARAM)
    def cb(hwnd, _):
        p = wt.DWORD()
        user32.GetWindowThreadProcessId(hwnd, ctypes.byref(p))
        if p.value == pid and user32.IsWindowVisible(hwnd):
            found.append(hwnd)
        return True

    user32.EnumWindows(cb, 0)
    return found


def thread_eips(pid, delta):
    """Diagnostic for timeouts: every thread's EIP (image-relative VA when inside Mario.exe)."""
    out = []
    for tid in threads_of(pid):
        th = kernel32.OpenThread(THREAD_ALL, False, tid)
        if not th:
            continue
        kernel32.SuspendThread(th)
        ctx = WOW64_CONTEXT()
        ctx.ContextFlags = WOW64_CONTEXT_CONTROL | WOW64_CONTEXT_INTEGER
        ok = kernel32.Wow64GetThreadContext(th, ctypes.byref(ctx))
        kernel32.ResumeThread(th)
        kernel32.CloseHandle(th)
        if ok:
            va = ctx.Eip - delta
            out.append(f"{va:#x}" if IMAGE_BASE <= va < 0x01000000 else f"ext:{ctx.Eip:#x}")
    return ",".join(out)


# ---------------------------------------------------------------- property reading
_EXE_CACHE = {}


def class_map_addr(m, vtable, delta, exe_bytes_reader):
    """vtable slot 2 is `mov eax, imm32; ret` returning the class property map (static, relocated by ASLR)."""
    if vtable in _EXE_CACHE:
        return _EXE_CACHE[vtable]
    fn = m.u32(vtable + 8)
    code = m.read(fn, 6) or b""
    addr = 0
    if len(code) == 6 and code[0] == 0xB8 and code[5] == 0xC3:
        addr = struct.unpack_from("<I", code, 1)[0]  # already relocated in memory
    else:  # v7.8 (unoptimised build): push ebp; mov ebp,esp; push ecx; mov [ebp-4],ecx; mov eax, imm32 ... [C] 0x55bec0
        code = m.read(fn, 16) or b""
        if code[:8] == bytes.fromhex("558bec51894dfcb8"):
            addr = struct.unpack_from("<I", code, 8)[0]
    _EXE_CACHE[vtable] = addr
    return addr


def read_props(m, obj, delta, want_offsets=False):
    """All NaProperty values of one object: {name: value}. Values come from the instance map storage; a property the
    instance map does not know (never registered) gets the class descriptor's default, flagged in '_defaults_only'."""
    vt = m.u32(obj)
    cmap = class_map_addr(m, vt, delta, None)
    if not cmap:
        return {"_error": f"no class map (vtable {vt - delta:#x})"}, vt - delta
    inst = {}
    for node in m.tree_nodes(m.u32(obj + 4)):
        inst[m.nastring(node + 0x10)] = m.u32(node + 0x24)
    props, fallback, offsets = {}, [], {}
    for node in m.tree_nodes(m.u32(cmap)):
        name = m.nastring(node + 0x10)
        typ = m.i32(node + 0x24 + 0x14)
        store = inst.get(name)
        src = store
        if not store:
            src = node + 0x24 + 0x18  # descriptor default (same encoding, strings are NaString objects)
            fallback.append(name)
        if typ in (3, 0x10000):
            v = m.i32(src)
        elif typ == 4:
            f = m.f32(src)
            v = None if f is None else float(struct.unpack("<f", struct.pack("<f", f))[0])
        elif typ == 0xB:
            v = bool(m.u8(src))
        elif typ in (0x10001, 0x10002, 0x10004):
            v = m.nastring(src)
        else:
            v = {"_unknown_type": typ}
        props[name] = v
        if store:
            offsets[name] = store - obj  # field offset inside the object (documents the layout)
    if fallback:
        props["_defaults_only"] = sorted(fallback)
    if want_offsets:
        props["_offsets"] = {k: (f"{v:#x}" if 0 <= v < 0x10000 else "external") for k, v in offsets.items()}
    return props, vt - delta


def read_sp_vector(m, begin_addr, stride):
    b, e = m.u32(begin_addr), m.u32(begin_addr + 4)
    if not b or e < b or (e - b) > stride * 100000:
        return []
    raw = m.read(b, e - b) or b""
    return [struct.unpack_from("<I", raw, i)[0] for i in range(0, len(raw), stride)]


def dump_stage(m, s, delta, depth=0):
    W, H = m.i32(s + S_W), m.i32(s + S_H)
    out = {
        "stage": {
            "W": W, "H": H,
            "MaxPage": m.i32(s + S_MAXPAGE), "MaxVerticalPage": m.i32(s + S_MAXVPAGE),
            "VersionNumber": m.f64(s + S_VERSION),
        }
    }
    sp, svt = read_props(m, s, delta, want_offsets=True)
    out["stage"]["GameThemeAt0x230"] = m.nastring(s + 0x230)  # [C] _global.c LoadJsonMap: param_1[0x8c] NaString
    out["stage"]["props"] = sp
    out["stage"]["vtable"] = f"{svt:#x}"
    tp = m.u32(s + S_TILES)
    tiles = m.read(tp, W * H * 2) if (tp and 0 < W * H < 50_000_000) else None
    out["tiles_b64"] = base64.b64encode(tiles).decode() if tiles else None

    mobjs = []
    for p in read_sp_vector(m, s + S_MAPOBJ_BEGIN, 4):
        props, vt = read_props(m, p, delta)
        mobjs.append({"type": m.i32(p + 0x1C), "x": m.i32(p + 0x14), "y": m.i32(p + 0x18), "vtable": f"{vt:#x}",
                      "props": props})
    out["MapObject"] = mobjs

    items = []
    for node in m.tree_nodes(m.u32(s + S_ITEMS)):
        items.append({"index": m.i32(node + 0x10), "type": m.i32(node + 0x14)})
    out["Item"] = items

    for key, off in (("Enemy", S_ENEMIES), ("EventObject", S_EVENTS), ("Vehicle", S_VEHICLES), ("Helmet", S_HELMETS)):
        lst = []
        for p in read_sp_vector(m, s + off, 8):
            if not p:
                continue
            props, vt = read_props(m, p, delta)
            lst.append({"type": m.i32(p + 0x34), "x": m.f32(p + 0x80), "y": m.f32(p + 0x84), "vtable": f"{vt:#x}",
                        "props": props})
        out[key] = lst

    if depth == 0:
        out["substages"] = [dump_stage(m, sub, delta, depth + 1) for sub in read_sp_vector(m, s + S_SUBSTAGES, 4)
                            if sub][:16]
    return out


def run(map_path, out_path, demo_dir, timeout):
    exe = os.path.join(demo_dir, "Mario.exe")
    abs_map = os.path.abspath(map_path)
    result = {"map": abs_map, "error": None}
    kernel32.SetErrorMode(0x0001 | 0x0002 | 0x8000)  # no crash / critical-error dialogs (inherited)
    si = STARTUPINFOW()
    si.cb = ctypes.sizeof(si)
    # Never on the user's screen: the game runs on its own hidden Win32 desktop (no window, focus or taskbar flash),
    # and is started minimised without activation as a second guard.
    si.lpDesktop = hidden_desktop()
    si.dwFlags = 0x1  # STARTF_USESHOWWINDOW
    si.wShowWindow = 7  # SW_SHOWMINNOACTIVE
    pi = PROCESS_INFORMATION()
    # -t resolves the stage by <pack folder>\<name> under the game's own Resources\Map (Stage::Load, FUN_005781b0
    # builds "%s\%s\%s.sfmb_map"): a file anywhere else is NOT read (a same-named shipped stage may load instead).
    # So the level is copied into the original's copy as Resources\Map\ParityTest\p_<sha1-8>.sfmb_map and removed after.
    with open(abs_map, "rb") as f:
        blob = f.read()
    test_dir = os.path.join(demo_dir, "Resources", "Map", *COPY_SUBDIR)
    os.makedirs(test_dir, exist_ok=True)
    # unique per run (sha + pid): several instances may run side by side, each with its own copy
    run_map = os.path.join(test_dir, f"p_{hashlib.sha1(blob).hexdigest()[:8]}_{os.getpid()}{COPY_EXT}")
    with open(run_map, "wb") as f:
        f.write(blob)
    result["run_copy"] = run_map
    cmd = ctypes.create_unicode_buffer(f'"{exe}" -nosound -nobgm -t "{run_map}"')
    # BELOW_NORMAL priority: Anthony plays while batches run
    if not kernel32.CreateProcessW(exe, cmd, None, None, False, CREATE_SUSPENDED | BELOW_NORMAL_PRIORITY_CLASS, None, demo_dir,
                                   ctypes.byref(si), ctypes.byref(pi)):
        raise OSError(f"CreateProcessW failed: {ctypes.get_last_error()}")
    h = pi.hProcess
    m = Mem(h)
    try:
        base = wow64_image_base(h)
        delta = base - IMAGE_BASE
        entry = VA_LOADJSONMAP + delta
        orig_entry = m.read(entry, 2)
        if orig_entry != b"\x55\x8b":
            raise RuntimeError(f"unexpected bytes at LoadJsonMap: {orig_entry!r}")
        m.write(entry, b"\xEB\xFE")
        kernel32.ResumeThread(pi.hThread)
        t0 = time.perf_counter()
        th = ctx = None
        while time.perf_counter() - t0 < timeout:
            if kernel32.WaitForSingleObject(h, 0) == 0:
                raise RuntimeError("Mario.exe exited before Stage::LoadJsonMap ran")
            if visible_windows_of(pi.dwProcessId):
                raise RuntimeError("a Mario.exe window became visible on the user's desktop: aborted")
            th, ctx = find_spinning(pi.dwProcessId, entry)
            if th:
                break
            time.sleep(0.005)
        if not th:
            raise RuntimeError("timeout waiting for Stage::LoadJsonMap; thread EIPs " + thread_eips(pi.dwProcessId, delta))
        stage = ctx.Ecx
        esp0 = ctx.Esp
        ret = m.u32(esp0)
        result["stage_ptr"] = f"{stage:#x}"
        result["caller_ret"] = f"{ret - delta:#x}"
        m.write(entry, orig_entry)
        orig_ret = m.read(ret, 2)
        m.write(ret, b"\xEB\xFE")
        kernel32.ResumeThread(th)
        kernel32.CloseHandle(th)
        th = None
        while time.perf_counter() - t0 < timeout:
            if kernel32.WaitForSingleObject(h, 0) == 0:
                code = wt.DWORD(0)
                kernel32.GetExitCodeProcess(h, ctypes.byref(code))
                raise RuntimeError(f"Mario.exe exited during Stage::LoadJsonMap (code {code.value:#x}): refused or crashed")
            if visible_windows_of(pi.dwProcessId):
                raise RuntimeError("a Mario.exe window became visible on the user's desktop: aborted")
            th, ctx = find_spinning(pi.dwProcessId, ret)
            if th:
                if ctx.Esp <= esp0:
                    raise RuntimeError("nested return hit the same site (unsupported)")
                break
            time.sleep(0.005)
        if not th:
            raise RuntimeError("timeout inside Stage::LoadJsonMap (refused, crashed or dialog)")
        result["load_seconds"] = round(time.perf_counter() - t0, 3)
        result["visible_windows_on_user_desktop"] = len(visible_windows_of(pi.dwProcessId))
        result.update(dump_stage(m, stage, delta))
        result["file_sha1"] = hashlib.sha1(blob).hexdigest()  # the copy -t actually loaded
        _ = orig_ret
    except Exception as e:  # noqa: BLE001
        result["error"] = str(e)
    finally:
        kernel32.TerminateProcess(h, 1)
        kernel32.WaitForSingleObject(h, 5000)
        kernel32.CloseHandle(pi.hThread)
        kernel32.CloseHandle(h)
        try:
            os.remove(run_map)
        except OSError:
            pass
    os.makedirs(os.path.dirname(os.path.abspath(out_path)), exist_ok=True)
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(result, f, ensure_ascii=False)
    return result


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--map", required=True)
    ap.add_argument("--out", required=True)
    ap.add_argument("--demo-dir", default=r"E:\mvr_audit\orig_demo21")
    ap.add_argument("--timeout", type=float, default=25.0)
    a = ap.parse_args()
    r = run(a.map, a.out, a.demo_dir, a.timeout)
    print(json.dumps({k: r.get(k) for k in ("map", "error", "load_seconds", "stage_ptr", "caller_ret")}))
    sys.exit(2 if r.get("error") else 0)


if __name__ == "__main__":
    main()
