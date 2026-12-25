#!/usr/bin/env python3
"""Statistics, matrices, linear systems, processor integers and units against
Python's statistics and fractions modules and GNU units (when installed)."""
import random, shutil, statistics as st, subprocess, sys
from fractions import Fraction as F
import mpmath as mp
mp.mp.dps = 60
batch, seed = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 1
R = random.Random(seed)
jobs = []   # line, check(output) -> bool
near = lambda a, b, e=-27: abs(mp.mpf(a) - b) <= mp.mpf(10) ** e * max(1, abs(b)) if b == 0 else abs(mp.mpf(a) / b - 1) <= mp.mpf(10) ** e
m = lambda f: mp.mpf(f.numerator) / f.denominator
def val(): return R.choice([str(R.randint(-50, 50)), f"{R.uniform(-1000, 1000):.3f}", str(R.randint(0, 9))])
for _ in range(150):
    d = [val() for _ in range(R.randint(1, 40))]; q = [F(x) for x in d]
    want = {"Count": F(len(q)), "Sum": sum(q), "Mean": sum(q) / len(q), "Median": F(st.median(q)), "Minimum": min(q), "Maximum": max(q),
            "Range": max(q) - min(q), "Sum of squares": sum(x * x for x in q)}
    want = {k: m(v) for k, v in want.items()}
    if len(q) > 1:
        a, _, c = st.quantiles(q, n=4, method="inclusive"); v = st.variance(q); p = st.pvariance(q)
        want |= {"First quartile": m(F(a)), "Third quartile": m(F(c)), "Variance (sample)": m(v), "Variance (population)": m(p),
                 "Standard deviation (sample)": mp.sqrt(m(v)), "Standard deviation (population)": mp.sqrt(m(p))}
    modes = st.multimode(q)
    mode = m(modes[0]) if len(modes) == 1 and q.count(modes[0]) > 1 else None
    def check(o, want=want, mode=mode):
        g = dict(x.split("=") for x in o.rstrip(";").split(";"))
        return all(near(g[k], v) for k, v in want.items()) and (("Most common" in g) == (mode is not None)) and (mode is None or near(g["Most common"], mode))
    jobs.append(("stats\t" + " ".join(d), check))
for _ in range(100):
    n = R.randint(3, 20); x = [val() for _ in range(n)]; y = [val() for _ in range(n)]
    X, Y = [m(F(v)) for v in x], [m(F(v)) for v in y]
    mx, my = sum(X) / n, sum(Y) / n
    sxx, syy, sxy = sum((a - mx) ** 2 for a in X), sum((b - my) ** 2 for b in Y), sum((a - mx) * (b - my) for a, b in zip(X, Y))
    if sxx == 0 or syy == 0: continue
    w = (sxy / sxx, my - sxy / sxx * mx, sxy / mp.sqrt(sxx * syy))
    jobs.append((f"regress\t{' '.join(x)}|{' '.join(y)}", lambda o, w=w: all(near(a, b, -25) for a, b in zip(o.split(), w))))
def det(a):   # by minors: slow, and nothing like elimination
    return a[0][0] if len(a) == 1 else sum((-1) ** c * a[0][c] * det([r[:c] + r[c+1:] for r in a[1:]]) for c in range(len(a)))
def mult(a, b): return [[sum(x * y for x, y in zip(r, c)) for c in zip(*b)] for r in a]
for _ in range(200):
    n = R.randint(1, 5); t = [[R.choice([str(R.randint(-9, 9)), "0", f"{R.randint(-99, 99)/10}"]) for _ in range(n)] for _ in range(n)]
    if R.random() < .2 and n > 1: t[1] = t[0]
    a = [[F(x) for x in r] for r in t]; d = det(a)
    def check(o, a=a, d=d, n=n):
        gd, gi, gs, gr = o.split("/", 1)[0], None, None, None
        # fractions contain "/" too: split on " /"-delimited parts
        parts = o.replace(" /", "\0").split("\0")
        gd = F(parts[0].strip()); rest = parts[1:]
        if d != 0: inv = [F(x) for x in rest[0].split()]; rest = rest[1:]
        else: rest[0:1] = [rest[0].lstrip("/")]
        sq = [F(x) for x in rest[0].split()]; rank = int(rest[1])
        ok = gd == d and sq == [x for r in mult(a, a) for x in r] and (rank == n) == (d != 0)
        if d != 0: ok = ok and mult(a, [inv[i*n:i*n+n] for i in range(n)]) == [[F(i == j) for j in range(n)] for i in range(n)]
        return ok
    jobs.append(("matrix\t" + "|".join(" ".join(r) for r in t), check))
    b = [str(R.randint(-9, 9)) for _ in range(n)]
    def check2(o, a=a, d=d, b=b):
        *x, k = o.split()
        if d == 0: return k in "12"
        return k == "0" and all(sum(p * F(q) for p, q in zip(r, x)) == F(c) for r, c in zip(a, b))
    jobs.append(("linear\t" + "|".join(" ".join(r + [c]) for r, c in zip(t, b)), check2))
# Thirds are exact, and roots are zero when they should be.
for l, w in [("matrix\t1/3 1|1 3", "0 "), ("matrix\tsqrt(2) 2|1 sqrt(2)", "0 "), ("matrix\tpi 2*pi|1 2", "0 ")]:
    jobs.append((l, lambda o, w=w: o.startswith(w) and o.endswith("/1")))
for l, w in [("1/3 1 1|1 3 3", "2"), ("1/3 1 1|1 3 4", "1"), ("sqrt(2) 2 1|1 sqrt(2) 5", "1"), ("sqrt(2) 2 sqrt(2)|1 sqrt(2) 1", "2"), ("1/3 1/7 10/21|1 -1 0", "1 1 0")]:
    jobs.append(("linear\t" + l, lambda o, w=w: o == w))
def wrap(v, n, s):
    v &= (1 << n) - 1
    return v - (1 << n) if s and v >> (n - 1) else v
for _ in range(1500):
    n, s, base = R.choice([8, 16, 32, 64]), R.random() < .5, R.choice([2, 8, 10, 16])
    lit = lambda v: {2: f"{v:b}", 8: f"{v:o}", 10: str(v), 16: f"{v:X}"}[base]
    def g(d):
        if d == 0:
            v = R.choice([R.getrandbits(n), R.getrandbits(4), (1 << n) - 1, 1 << (n - 1)]); return lit(v), wrap(v, n, s)
        o = R.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>", "~"])
        a, x = g(d - 1)
        if o == "~": return f"~({a})", wrap(~x, n, s)
        if o in ("<<", ">>"):
            k = R.randint(0, n + 2); return f"({a}){o}{lit(k)}", wrap(x << k if o == "<<" else x >> k, n, s)
        b, y = g(d - 1)
        if o in "/%":
            if y == 0: return a, x
            q = abs(x) // abs(y) * (1 if (x < 0) == (y < 0) else -1)
            return f"({a}){o}({b})", wrap(q if o == "/" else x - q * y, n, s)
        return f"({a}){o}({b})", wrap({"+": x + y, "-": x - y, "*": x * y, "&": x & y, "|": x | y, "^": x ^ y}[o], n, s)
    e, v = g(R.randint(1, 3))
    jobs.append((f"bits {n} {'s' if s else 'u'} {base}\t{e}", lambda o, v=v: o == str(v)))
# --- units: every one against GNU units, through its own definitions
G = {"µm": "micrometer", "nm": "nanometer", "Å": "angstrom", "nmi": "nauticalmile", "au": "149597870700 m", "ly": "c julianyear", "pc": "149597870700 m / tan(1 arcsec) * tan(1 arcsec) * 648000 / pi",
 "a": "are", "ha": "hectare", "ac": "intacre", "l": "liter", "ml": "milliliter", "cl": "centiliter", "tsp": "teaspoon", "tbsp": "tablespoon", "fl oz": "usfloz", "cup": "uscup",
 "pt": "uspint", "qt": "usquart", "gal": "usgallon", "imp fl oz": "brfloz", "imp pt": "brpint", "imp gal": "brgallon", "bbl": "42 usgallon", "t": "tonne", "st": "stone", "short ton": "shortton", "long ton": "longton",
 "µg": "microgram", "ct": "carat", "oz t": "troyounce", "°R": "degR", "km/h": "km/hour", "kn": "knot", "min": "minute", "h": "hour", "d": "day", "wk": "week", "mo": "gregorianyear/12", "yr": "gregorianyear", "µs": "microsecond",
 "kB": "kilobyte", "B": "byte", "MB": "megabyte", "GB": "gigabyte", "TB": "terabyte", "PB": "petabyte", "KiB": "1024 byte", "MiB": "1024^2 byte", "GiB": "1024^3 byte", "TiB": "1024^4 byte", "PiB": "1024^5 byte", "kbit": "kilobit", "Mbit": "megabit", "Gbit": "gigabit",
 "kbit/s": "kilobit/s", "Mbit/s": "megabit/s", "Gbit/s": "gigabit/s", "kB/s": "kilobyte/s", "MB/s": "megabyte/s", "GB/s": "gigabyte/s", "KiB/s": "1024 byte/s", "MiB/s": "1024^2 byte/s", "GiB/s": "1024^3 byte/s",
 "Torr": "torr", "cal": "calorie_th", "kcal": "kilocalorie_th", "Wh": "watt hour", "kWh": "kilowatt hour", "BTU": "btu_IT", "ft⋅lbf": "foot lbf", "hp (M)": "metrichorsepower", "hp": "550 foot lbf/s", "BTU/h": "btu_IT/hour", "dyn": "dyne",
 "°": "degree", "rad": "radian", "gon": "grade", "′": "arcmin", "″": "arcsec", "tr": "2 pi radian", "rpm": "1/minute", "Ω": "ohm", "mΩ": "milliohm", "kΩ": "kiloohm", "MΩ": "megaohm", "µA": "microampere", "µF": "microfarad", "mAh": "milliampere hour", "Ah": "ampere hour",
 "cm²": "cm^2", "m²": "m^2", "km²": "km^2", "mm²": "mm^2", "in²": "in^2", "ft²": "ft^2", "yd²": "yd^2", "mi²": "mi^2", "m³": "m^3", "cm³": "cm^3", "in³": "in^3", "ft³": "ft^3"}
rows = [l.rstrip("\n").split("\t") for l in open("resources/units.tsv", encoding="utf8") if l[0] != "#"]
skipped = 0
if shutil.which("units"):
    base = {}
    for r in rows: 
        if r[2] == "1": base[r[0]] = r[1]
    base["Volume"], base["Temperature"], base["Data"] = "m³", "K", "bit"
    for cat, sym, *_ in rows:
        if cat == "Fuel consumption" or sym in ("°C", "°F"): continue
        o = subprocess.run(["units", "-t", "-o", "%.15g", G.get(sym, sym), G.get(base[cat], base[cat])], capture_output=True, text=True).stdout.strip()
        try: w = mp.mpf(o)
        except Exception: print("units cannot read", cat, sym, o); skipped += 1; continue
        jobs.append((f"unit\t{cat}\t{sym}\t{base[cat]}\t1", lambda o, w=w: near(o, w, -9 if w else 0)))
else: print("GNU units not installed: unit factors NOT compared")
for f, t, v, w in [("°C","°F","100","212"),("°C","°F","0-40","-40"),("°F","°C","98.6","37"),("°C","K","0-273.15","0"),("K","°F","0","-459.67"),("°R","K","9","5")]:
    jobs.append((f"unit\tTemperature\t{f}\t{t}\t{v}", lambda o, w=w: o == w))
for f, t, v, w in [("l/100 km","km/l","5","20"),("km/l","l/100 km","20","5"),("mpg","l/100 km","30","7.84048611111"),("mpg imp","mpg","30","24.980225"),("l/100 km","l/100 km","7","7")]:
    jobs.append((f"unit\tFuel consumption\t{f}\t{t}\t{v}", lambda o, w=w: near(o, mp.mpf(w), -6)))
for r in rows: # and back again
    for q in rows:
        if q[0] == r[0]: jobs.append((f"unit\t{r[0]}\t{r[1]}\t{r[1]}\t7.25", lambda o: o == "7.25")); break
out = subprocess.run([batch], input="".join(j[0] + "\n" for j in jobs), capture_output=True, text=True).stdout.splitlines()
if len(out) != len(jobs): print("CRASH after", len(out), jobs[len(out)][0]); sys.exit(1)
bad = 0
for (l, ok), o in zip(jobs, out):
    try: good = ok(o)
    except Exception as e: good = False; o += f"  [{type(e).__name__}: {e}]"
    if not good:
        bad += 1
        if bad <= 15: print("WRONG", l[:200], "->", o[:200])
print(f"seed {seed}: {len(jobs)} checks, {bad} wrong, {skipped} units not compared")
sys.exit(bool(bad))
