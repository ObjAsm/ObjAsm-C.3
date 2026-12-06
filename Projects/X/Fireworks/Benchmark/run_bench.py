"""Fireworks speed comparison: GDI, SSE2, AVX2 and GPU.

Usage: python run_bench.py [work folder]       (default: %TEMP%\\FireworksBench)

1. bench_patch.py makes timing copies of the four versions in the work folder.
2. Each copy is built with Make.cmd NOPAUSE (cmd.exe, not Git Bash).
3. Each copy runs at 1280 x 720 and maximized. The caption is read once per second; the first
   WARMUP seconds are dropped, then the median of SAMPLES one second averages is taken.
4. The results go to results.csv and the machine to machine.txt in this folder (replacing the
   previous ones); each result row keeps the date of the run in its date column.

CPU copies (GDI, SSE2, AVX2): no frame pacing, flash forced at full strength (radius 1600 px at
the center); blur, flash, screen copy and the whole frame are timed with QueryPerformanceCounter.
GPU copy: no vsync, one simulation step per frame; only the whole frame (1000 / fps) is known.
"""
import csv, ctypes, datetime, os, re, statistics, subprocess, sys, time
from ctypes import wintypes as W

HERE = os.path.dirname(os.path.abspath(__file__))
WORK = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.environ['TEMP'], 'FireworksBench')
VERSIONS = [('GDI', 'FireworksGDI'), ('SSE2', 'FireworksSSE2'), ('AVX2', 'FireworksAVX2'),
            ('GPU', 'FireworksGPU')]
WARMUP = 3
SAMPLES = 5

u = ctypes.windll.user32
u.GetWindowTextW.argtypes = [W.HWND, W.LPWSTR, ctypes.c_int]
u.PostMessageW.argtypes = [W.HWND, W.UINT, W.WPARAM, W.LPARAM]
u.ShowWindow.argtypes = [W.HWND, ctypes.c_int]
u.IsWindowVisible.argtypes = [W.HWND]
u.GetWindowThreadProcessId.argtypes = [W.HWND, ctypes.POINTER(W.DWORD)]

RE_CPU = re.compile(r'BENCH (\d+) x (\d+) fps=(\d+) blur=(\d+) flash=(\d+) dib=(\d+) frame=(\d+)')
RE_GPU = re.compile(r'(\d+) x (\d+)\s+-\s+(\d+) fps')


def build():
    subprocess.run([sys.executable, os.path.join(HERE, 'bench_patch.py'), WORK], check=True)
    for name, base in VERSIONS:
        d = os.path.join(WORK, 'X', 'Fireworks', name)
        r = subprocess.run(['cmd.exe', '/d', '/c', '.\\Make.cmd', 'NOPAUSE'], cwd=d,
                           capture_output=True, text=True, errors='replace')
        exe = os.path.join(d, base + '.exe')
        if r.returncode != 0 or not os.path.exists(exe):
            print(r.stdout[-3000:], r.stderr[-3000:])
            sys.exit('Build failed: ' + name)
        print('built', exe)


def main_window(pid):
    found = []

    @ctypes.WINFUNCTYPE(W.BOOL, W.HWND, W.LPARAM)
    def cb(h, l):
        p = W.DWORD()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        if p.value == pid and u.IsWindowVisible(h):
            found.append(h)
        return True
    for _ in range(50):
        u.EnumWindows(cb, 0)
        if found:
            return found[0]
        time.sleep(0.1)
    raise RuntimeError('no window')


def caption(h):
    b = ctypes.create_unicode_buffer(256)
    u.GetWindowTextW(h, b, 256)
    return b.value


def measure(name, base, maximized):
    exe = os.path.join(WORK, 'X', 'Fireworks', name, base + '.exe')
    p = subprocess.Popen([exe], cwd=os.path.dirname(exe))
    try:
        h = main_window(p.pid)
        if maximized:
            u.ShowWindow(h, 3)                                  #SW_MAXIMIZE
        time.sleep(0.5)
        rows, last, t_end = [], None, time.time() + 30
        while len(rows) < WARMUP + SAMPLES and time.time() < t_end:
            c = caption(h)
            if c != last:
                last = c
                m = (RE_CPU if name != 'GPU' else RE_GPU).search(c)
                if m:
                    rows.append([int(x) for x in m.groups()])
            time.sleep(0.05)
        rows = rows[WARMUP:]
        if len(rows) < SAMPLES:
            raise RuntimeError('%s: only %d samples (%r)' % (name, len(rows), last))
    finally:
        p.kill()
        p.wait()
        time.sleep(1)
    med = lambda i: statistics.median(r[i] for r in rows)
    w, hgt, fps = rows[-1][0], rows[-1][1], med(2)
    if name == 'GPU':
        return dict(width=w, height=hgt, fps=fps, blur_ms='', flash_ms='', copy_ms='',
                    frame_ms=round(1000.0 / fps, 2) if fps else '', samples=len(rows),
                    raw=';'.join(str(r[2]) for r in rows))
    # Times are in tenths of microseconds per frame
    return dict(width=w, height=hgt, fps=fps, blur_ms=round(med(3) / 10000, 2),
                flash_ms=round(med(4) / 10000, 2), copy_ms=round(med(5) / 10000, 2),
                frame_ms=round(med(6) / 10000, 2), samples=len(rows),
                raw=';'.join('%d/%d/%d/%d/%d' % tuple(r[2:]) for r in rows))


def machine_info():
    ps = ("$c=Get-CimInstance Win32_Processor|Select -First 1;"
          "$o=Get-CimInstance Win32_OperatingSystem;"
          "$g=Get-CimInstance Win32_VideoController;"
          "$m=Get-CimInstance Win32_PhysicalMemory;"
          "'CPU: '+$c.Name.Trim()+', '+$c.NumberOfCores+' cores / '+$c.NumberOfLogicalProcessors+' threads, '+$c.MaxClockSpeed+' MHz';"
          "foreach($x in $g){'GPU: '+$x.Name+', driver '+$x.DriverVersion+', '+$x.CurrentHorizontalResolution+' x '+$x.CurrentVerticalResolution+' @ '+$x.CurrentRefreshRate+' Hz'};"
          "'RAM: '+[math]::Round(($m|Measure -Sum Capacity).Sum/1GB)+' GB ('+(($m|%{[string]($_.Capacity/1GB)+' GB '+$_.Speed+' MHz'}) -join ', ')+')';"
          "'OS: '+$o.Caption+' '+$o.Version+' build '+$o.BuildNumber+', '+$o.OSArchitecture")
    r = subprocess.run(['powershell', '-NoProfile', '-Command', ps], capture_output=True, text=True)
    return r.stdout.strip()


def main():
    build()
    stamp = datetime.date.today().isoformat()
    results = []
    for maximized in (False, True):
        for name, base in VERSIONS:
            r = measure(name, base, maximized)
            r = dict(date=stamp, version=name, window='maximized' if maximized else '1280 x 720', **r)
            print(r)
            results.append(r)
    out = os.path.join(HERE, 'results.csv')
    with open(out, 'w', newline='') as f:
        wr = csv.DictWriter(f, fieldnames=['date', 'version', 'window', 'width', 'height', 'fps',
                                           'blur_ms', 'flash_ms', 'copy_ms', 'frame_ms',
                                           'samples', 'raw'])
        wr.writeheader()
        wr.writerows(results)
    info = machine_info()
    with open(os.path.join(HERE, 'machine.txt'), 'w') as f:
        f.write(info + '\n')
    print(info)
    print('results:', out)


if __name__ == '__main__':
    main()
