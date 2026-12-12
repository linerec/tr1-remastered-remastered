"""Watch TR1R's 32 sound channels (tomb1_orig 0x12cb30: volume, pan, detail, pitch per 16 bytes) for a while.
usage: sndmon.py seconds [label]   prints, per detail index, how often it was playing and its volume range"""
import ctypes, ctypes.wintypes as W, struct, sys, time, subprocess

k32 = ctypes.WinDLL('kernel32', use_last_error=True)
psapi = ctypes.WinDLL('psapi', use_last_error=True)
NAMES = {69: 'surf_beach', 70: 'surf_rocks', 71: 'wind', 72: 'geese', 73: 'gulls', 74: 'surf_far'}


def pid_of(name):
    out = subprocess.run(['tasklist', '/fo', 'csv', '/nh', '/fi', f'imagename eq {name}'], capture_output=True, text=True).stdout
    for line in out.splitlines():
        f = line.replace('"', '').split(',')
        if len(f) > 1 and f[0].lower() == name.lower():
            return int(f[1])


class MODINFO(ctypes.Structure):
    _fields_ = [('base', ctypes.c_void_p), ('size', W.DWORD), ('entry', ctypes.c_void_p)]


secs = float(sys.argv[1]) if len(sys.argv) > 1 else 10
label = sys.argv[2] if len(sys.argv) > 2 else ''
pid = pid_of('tomb123.exe')
k32.OpenProcess.restype = W.HANDLE
h = k32.OpenProcess(0x0410, False, pid)
arr = (W.HMODULE * 1024)(); need = W.DWORD()
psapi.EnumProcessModulesEx(W.HANDLE(h), arr, ctypes.sizeof(arr), ctypes.byref(need), 3)
base = None
for i in range(need.value // ctypes.sizeof(W.HMODULE)):
    nm = ctypes.create_unicode_buffer(260)
    psapi.GetModuleBaseNameW(W.HANDLE(h), W.HMODULE(arr[i]), nm, 260)
    if nm.value.lower() == 'tomb1_orig.dll':
        mi = MODINFO(); psapi.GetModuleInformation(W.HANDLE(h), W.HMODULE(arr[i]), ctypes.byref(mi), ctypes.sizeof(mi))
        base = mi.base
buf = ctypes.create_string_buffer(32 * 16); r = ctypes.c_size_t()
seen = {}
last = {}                      # detail -> (channel, pitch): a new trigger rewrites the pitch (random pitch) or moves channel
starts = {}
n = 0
t0 = time.time()
t_end = time.time() + secs
while time.time() < t_end:
    k32.ReadProcessMemory(W.HANDLE(h), ctypes.c_void_p(base + 0x12cb30), buf, 32 * 16, ctypes.byref(r))
    n += 1
    for c in range(32):
        vol, pan, det, pitch = struct.unpack_from('<iiii', buf.raw, c * 16)
        if det >= 0:
            s = seen.setdefault(det, [0, 1 << 30, -1, set()])
            s[0] += 1; s[1] = min(s[1], vol); s[2] = max(s[2], vol); s[3].add(c)
            if last.get(det) != (c, pitch):
                last[det] = (c, pitch)
                starts.setdefault(det, []).append(round(time.time() - t0, 1))
    time.sleep(0.1)
print(f'{label}: {n} samples over {secs:.0f} s')
for det in sorted(seen):
    cnt, lo, hi, chans = seen[det]
    st = starts.get(det, [])
    print(f'  detail {det:3d} {NAMES.get(det, ""):10s} on {100 * cnt / n:5.1f}%  volume {lo}..{hi}  channels {sorted(chans)}'
          f'  starts {len(st)} at {st[:12]}')
