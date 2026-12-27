#!/usr/bin/env python3
"""Turns what tests/sampler.c wrote into a flame graph (SVG) and prints what took longest.
flame.py samples.txt out.svg "title" """
import bisect, collections, html, os, re, subprocess, sys

maps, stacks = [], []
for line in open(sys.argv[1]):
    if line.startswith("map "):
        m = re.match(r"map ([0-9a-f]+)-([0-9a-f]+) \S+ ([0-9a-f]+) \S+ \S+\s*(.*)", line)
        maps.append((int(m[1], 16), int(m[2], 16), int(m[3], 16), m[4]))
    else:
        stacks.append([int(x, 16) for x in line.split()])
maps.sort()
starts = [m[0] for m in maps]
base = {}
for a, _, off, path in maps:
    if off == 0 and path not in base: base[path] = a
tables = {}
def table(path):
    if path not in tables:
        found = {}
        for extra in ([], ["-D"]):
            out = subprocess.run(["nm", "-C", "-S", "--defined-only", *extra, path], capture_output=True, text=True).stdout
            for l in out.splitlines():
                p = l.split(" ", 3)
                if len(p) == 4 and p[2] in "tTwWuiV": found.setdefault(int(p[0], 16), (p[3], int(p[1], 16)))
        keys = sorted(found)
        tables[path] = keys, found
    return tables[path]
cache = {}
def name(a):
    if a in cache: return cache[a]
    i = bisect.bisect(starts, a) - 1
    r = "?"
    if i >= 0 and a < maps[i][1] and maps[i][3].startswith("/"):
        path = maps[i][3]
        keys, found = table(path)
        at = a - base.get(path, maps[i][0])
        k = bisect.bisect(keys, at) - 1
        lib = os.path.basename(path).split(".so")[0]
        r = f"[{lib}]"
        # Beyond the end of the nearest name it is a private function: only its library is known.
        if k >= 0 and at - keys[k] < found[keys[k]][1]:
            f = found[keys[k]][0].replace("(anonymous namespace)::", "").split("@@")[0]
            r = re.sub(r"\(.*", "", f) if not f.startswith("(") else f
            r = f"{r or f} [{lib}]"
    cache[a] = r
    return r
ours = lambda n: "[kalky" in n or "[bench" in n
root = [0, {}]
self_time, total = collections.Counter(), collections.Counter()
for s in stacks:
    if not s: continue
    names = [name(a if i == 0 else a - 1) for i, a in enumerate(s)][::-1]
    self_time[names[-1]] += 1
    for n in set(names): total[n] += 1
    node = root
    node[0] += 1
    for n in names:
        node = node[1].setdefault(n, [0, {}])
        node[0] += 1
W, H, out, deepest = 1400, 17, [], 0
def draw(node, x, depth):
    global deepest
    for n, child in sorted(node[1].items()):
        w = child[0] / root[0] * W
        if w >= 0.4:
            deepest = max(deepest, depth)
            own = ours(n)
            hue = sum(map(ord, n)) % 25
            fill = f"hsl({(150 if own else 25) + hue},{55 if own else 75}%,{62 if own else 66}%)"
            label = html.escape(n[: max(0, int(w / 6.6) - 1)]) if w > 24 else ""
            out.append(f'<g><title>{html.escape(n)}: {child[0]} ms, {child[0] / root[0]:.1%}</title><rect x="{x:.1f}" y="{40 + depth * H}" width="{max(w - .4, .3):.1f}" height="{H - 1}" fill="{fill}"/>'
                       + (f'<text x="{x + 3:.1f}" y="{40 + depth * H + 12}">{label}</text>' if label else "") + "</g>")
            draw(child, x, depth + 1)
        x += w
if root[0]: draw(root, 0, 0)
title = html.escape(sys.argv[3] if len(sys.argv) > 3 else sys.argv[1])
with open(sys.argv[2], "w") as f:
    f.write(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {60 + (deepest + 1) * H}" font-family="monospace" font-size="11"><rect width="100%" height="100%" fill="#fff"/>'
            f'<text x="6" y="22" font-size="15">{title} · {root[0]} ms de CPU (verde: código de Kalky; pasa el ratón para ver cada parte)</text>{"".join(out)}</svg>')
print(f"== {title}: {root[0]} samples")
for what, c, k in (("self", self_time, 14), ("total, Kalky only", collections.Counter({n: v for n, v in total.items() if ours(n)}), 26)):
    print(f"-- {what}")
    for n, v in c.most_common(k): print(f"{v / max(1, root[0]):6.1%} {v:6} {n[:150]}")
