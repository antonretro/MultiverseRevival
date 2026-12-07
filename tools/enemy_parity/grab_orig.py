"""Run the ORIGINAL Mario.exe (a COPY of Demo 2.1, never Downloads) on a test level and grab timed frames of its window.

  python -I tools/enemy_parity/grab_orig.py <demo copy dir> <map under Resources/Map> <out dir> [--secs 12] [--fps 20]
        [--keys "t:VK:down|up,..."] [--skip 4]
Writes <out>/f_<n>_<ms>.png (client area) and times.txt. Kills only the process it started.
"""
import sys, os, time, ctypes, subprocess, argparse
from ctypes import wintypes
from PIL import Image, ImageGrab

u = ctypes.windll.user32
ap = argparse.ArgumentParser()
ap.add_argument('demo'); ap.add_argument('map'); ap.add_argument('out')
ap.add_argument('--secs', type=float, default=12); ap.add_argument('--fps', type=float, default=20)
ap.add_argument('--skip', type=float, default=4.0, help='seconds to wait for the level to load before grabbing')
ap.add_argument('--topmost', action='store_true', help='screen-copy a topmost window instead of PrintWindow')
ap.add_argument('--keys', default='', help='sec:HEXVK:d|u,...  post key down/up at that many seconds after the grab starts')
a = ap.parse_args()
os.makedirs(a.out, exist_ok=True)
exe = os.path.join(a.demo, 'Mario.exe')
p = subprocess.Popen([exe, '-t', os.path.join('Resources', 'Map', a.map)], cwd=a.demo)

def find_hwnd(pid):
    res = []
    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def cb(h, l):
        q = wintypes.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(q))
        if q.value == pid and u.IsWindowVisible(h):
            res.append(h)
        return True
    u.EnumWindows(cb, 0)
    return res[0] if res else None

t0 = time.time(); h = None
while time.time() - t0 < 30 and not h:
    h = find_hwnd(p.pid); time.sleep(0.2)
if not h:
    p.kill(); sys.exit('no window')
time.sleep(a.skip)
u.ShowWindow(h, 4)
if a.topmost: u.SetWindowPos(h, -1, 0, 0, 0, 0, 0x53)
if a.keys:
    u.keybd_event(0x12, 0, 0, 0); u.keybd_event(0x12, 0, 2, 0); u.SetForegroundWindow(h)
time.sleep(0.5)
gdi = ctypes.windll.gdi32
class PT(ctypes.Structure): _fields_ = [('x', ctypes.c_long), ('y', ctypes.c_long)]
rc = wintypes.RECT(); u.GetClientRect(h, ctypes.byref(rc)); pt = PT(0, 0); u.ClientToScreen(h, ctypes.byref(pt))
box = (pt.x, pt.y, pt.x + rc.right, pt.y + rc.bottom)
print('client box', box)
keys = []
for k in filter(None, a.keys.split(',')):
    s, vk, d = k.split(':'); keys.append((float(s), int(vk, 16), d))
keys.sort()
times = open(os.path.join(a.out, 'times.txt'), 'w')
class KI(ctypes.Structure): _fields_ = [('vk', ctypes.c_ushort), ('sc', ctypes.c_ushort), ('fl', ctypes.c_uint32), ('t', ctypes.c_uint32), ('ex', ctypes.c_size_t)]
class INP(ctypes.Structure):
    class U(ctypes.Union): _fields_ = [('ki', KI), ('pad', ctypes.c_byte * 32)]
    _anonymous_ = ('u',); _fields_ = [('type', ctypes.c_uint32), ('u', U)]
def post(vk, down):
    # real input (DirectInput reads the keyboard device, not window messages): scancode SendInput to the foreground window
    sc = u.MapVirtualKeyW(vk, 0)
    fl = 8 | (0 if down else 2) | (1 if vk in (0x25, 0x26, 0x27, 0x28) else 0)
    i = INP(1); i.ki = KI(0, sc, fl, 0, 0)
    u.SendInput(1, ctypes.byref(i), ctypes.sizeof(INP))
def print_window(hwnd, w, hh):
    hdc = u.GetDC(hwnd); mdc = gdi.CreateCompatibleDC(hdc); bmp = gdi.CreateCompatibleBitmap(hdc, w, hh)
    gdi.SelectObject(mdc, bmp)
    u.PrintWindow(hwnd, mdc, 3)  # PW_CLIENTONLY | PW_RENDERFULLCONTENT
    class BIH(ctypes.Structure): _fields_ = [('sz', ctypes.c_uint32), ('w', ctypes.c_int32), ('h', ctypes.c_int32), ('pl', ctypes.c_uint16), ('bc', ctypes.c_uint16), ('c', ctypes.c_uint32), ('si', ctypes.c_uint32), ('x', ctypes.c_int32), ('y', ctypes.c_int32), ('cu', ctypes.c_uint32), ('ci', ctypes.c_uint32)]
    bi = BIH(ctypes.sizeof(BIH), w, -hh, 1, 32, 0, 0, 0, 0, 0, 0)
    buf = ctypes.create_string_buffer(w * hh * 4)
    gdi.GetDIBits(mdc, bmp, 0, hh, buf, ctypes.byref(bi), 0)
    gdi.DeleteObject(bmp); gdi.DeleteDC(mdc); u.ReleaseDC(hwnd, hdc)
    return Image.frombuffer('RGBA', (w, hh), buf, 'raw', 'BGRA', 0, 1).convert('RGB')

frames = []
start = time.time(); n = 0; ki = 0
while time.time() - start < a.secs:
    now = time.time() - start
    while ki < len(keys) and keys[ki][0] <= now:
        post(keys[ki][1], keys[ki][2] == 'd'); ki += 1
    if a.topmost:
        pt = PT(0, 0); u.ClientToScreen(h, ctypes.byref(pt)); box = (pt.x, pt.y, pt.x + rc.right, pt.y + rc.bottom)
        img = ImageGrab.grab(box, all_screens=True)
    else:
        img = print_window(h, rc.right, rc.bottom)
    ms = int((time.time() - start) * 1000)
    img.save(os.path.join(a.out, 'f_%03d_%05d.png' % (n, ms)))
    times.write('%d %d\n' % (n, ms)); n += 1
    d = 1.0 / a.fps - (time.time() - start - now)
    if d > 0: time.sleep(d)
p.kill()
for n, ms, img in frames:
    img.save(os.path.join(a.out, 'f_%03d_%05d.png' % (n, ms))); times.write('%d %d\n' % (n, ms))
times.close()
print('frames', n)
