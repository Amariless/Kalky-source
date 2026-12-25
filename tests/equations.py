#!/usr/bin/env python3
"""Equations against roots known beforehand and mpmath's own root finder.
A wrong root is a failure, and so is a missing one that the engine does not
warn about ("~"). Usage: equations.py path/to/batch [cases] [seed]"""
import random, subprocess, sys
from fractions import Fraction as F
import mpmath as mp
mp.mp.dps = 60
batch, cases, seed = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 150, int(sys.argv[3]) if len(sys.argv) > 3 else 1
R = random.Random(seed)
M = lambda f: mp.mpf(f.numerator) / f.denominator

def poly(c):  # highest power first
    n = len(c) - 1
    return "+".join(f"({a.numerator}/{a.denominator})*x^{n - i}" if n > i else f"({a.numerator}/{a.denominator})" for i, a in enumerate(c) if a != 0)

def make():
    k = R.random()
    if k < .35:  # chosen rational roots, sometimes repeated
        roots = [F(R.randint(-30, 30), R.choice([1, 1, 1, 2, 3, 5, 10])) for _ in range(R.randint(1, 5))]
        c = [F(R.choice([-3, -1, 1, 1, 2, 7]))]
        for r in roots:
            c = [a - r * b for a, b in zip(c + [F(0)], [F(0)] + c)]
        return poly(c) + "=0", [M(r) for r in set(roots)]
    if k < .7:  # any coefficients
        c = [F(R.randint(-20, 20)) for _ in range(R.randint(2, 6))]
        if c[0] == 0: c[0] = F(1)
        try: z = mp.polyroots([M(a) for a in c], maxsteps=500, extraprec=400)
        except mp.libmp.libhyper.NoConvergence: return make()
        real = [mp.re(r) for r in z if abs(mp.im(r)) < mp.mpf(10) ** -15]
        out = []
        for r in real:
            if all(abs(r - o) > mp.mpf(10) ** -12 for o in out): out.append(r)
        return poly(c) + "=0", out
    a, b = F(R.randint(1, 40), R.randint(1, 9)), F(R.randint(-30, 30), R.randint(1, 5))
    A, B = f"({a.numerator}/{a.denominator})", f"({b.numerator}/{b.denominator})"
    f = R.choice(["exp", "ln", "sqrt", "cube", "abs", "recip", "mix", "cos", "log"])
    if f == "exp": return f"{A}*e^x={A}*3+1", [mp.log(3 + 1 / M(a))]
    if f == "ln": return f"ln(x)+{B}/10=0", [mp.exp(-M(b) / 10)]
    if f == "log": return f"log(x*{A})=2", [100 / M(a)]
    if f == "sqrt": return f"sqrt(x)={A}", [M(a) ** 2]
    if f == "cube": return f"x^3={B}", [mp.sign(M(b)) * mp.cbrt(abs(M(b)))]
    if f == "abs": return f"abs(x-{B})={A}", [M(b) - M(a), M(b) + M(a)]
    if f == "recip": return f"{A}/x=x", [mp.sqrt(M(a)), -mp.sqrt(M(a))]
    if f == "mix": return f"e^x+x={A}", [mp.findroot(lambda x: mp.exp(x) + x - M(a), mp.log(M(a) + 1))]
    if f == "cos" and R.random() < .7:  # touching zero, jumping, or not defined there
        t = mp.pi
        return R.choice([("cos(x)=1", [-4*t, -2*t, 0, 2*t, 4*t]), ("sin(x)=1", [-7*t/2, -3*t/2, t/2, 5*t/2]), ("sin(x)=0", [k*t for k in range(-4, 5)]),
                         ("x^2/x=0", []), ("x mod 3=1", list(range(-17, 20, 3))), ("x!=6", [3]), ("sin(x)/x=0", [k*t for k in range(-4, 5) if k])])
    return "cos(x)=x", [mp.findroot(lambda x: mp.cos(x) - x, 0.7)]

jobs = [make() for _ in range(cases)]
out = subprocess.run([batch], input="".join(f"solve\t{e}\n" for e, _ in jobs), capture_output=True, text=True).stdout.splitlines()
if len(out) != len(jobs): print("CRASH after", len(out), jobs[len(out)][0]); sys.exit(1)
bad = refused = warned = 0
for (e, want), o in zip(jobs, out):
    sure = not o.endswith("~")
    o = o.rstrip("~").strip()
    if o.startswith("ERR"):
        if want: refused += 1; print("REFUSED", e, [mp.nstr(w, 10) for w in want], o)
        continue
    got = [mp.mpf(g) for g in o.split() if not g.endswith("i")]
    close = lambda a, b: abs(a - b) <= mp.mpf(10) ** -25 * max(1, abs(b))
    false = [g for g in got if not any(close(g, w) for w in want)]
    missing = [w for w in want if not any(close(g, w) for g in got)]
    if false or (missing and sure):
        bad += 1; print("WRONG", e, "got", o, "want", [mp.nstr(w, 30) for w in want])
    elif missing: warned += 1; print("INCOMPLETE, with warning", e, "missing", [mp.nstr(w, 10) for w in missing])
print(f"seed {seed}: {cases} equations, {bad} wrong, {warned} incomplete with a warning, {refused} refused")
sys.exit(bool(bad))
