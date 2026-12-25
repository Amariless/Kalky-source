#!/usr/bin/env python3
"""Start time (to the first picture handed to the compositor), memory and idle CPU.
Run it inside a throwaway Wayland session with a temporary HOME."""
import os, re, statistics, subprocess, sys, time

times, private, pss, idle = [], [], [], []
for turn in range(7):
    t = time.time()
    p = subprocess.Popen(sys.argv[1:], stderr=subprocess.PIPE, stdout=subprocess.DEVNULL, text=True,
                         env={**os.environ, "WAYLAND_DEBUG": "1"})
    for line in p.stderr:
        if re.search(r"wl_surface.*attach\(wl_buffer", line):
            break
    times.append((time.time() - t) * 1000)
    p.kill(); p.wait()
for turn in range(2):
    p = subprocess.Popen(sys.argv[1:], stderr=subprocess.DEVNULL, stdout=subprocess.DEVNULL)
    time.sleep(3)
    m = dict(l.split()[:2] for l in open(f"/proc/{p.pid}/smaps_rollup").read().splitlines()[1:])
    private.append((int(m["Private_Dirty:"]) + int(m["Private_Clean:"])) / 1024)
    pss.append(int(m["Pss:"]) / 1024)
    ticks = lambda: sum(map(int, open(f"/proc/{p.pid}/stat").read().rsplit(")", 1)[1].split()[11:13]))
    a = ticks(); time.sleep(10); idle.append(ticks() - a)
    p.kill(); p.wait()
print(f"start {statistics.median(times[1:]):.0f} ms (first {times[0]:.0f}), private {max(private):.0f} MB, PSS {max(pss):.0f} MB, idle CPU {max(idle)} ticks in 10 s")
