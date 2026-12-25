#!/usr/bin/env python3
"""Compares the engine with mpmath and Python's fractions, which share no code
with it. Usage: reference.py path/to/batch [cases] [seed]"""
import random, subprocess, sys
from fractions import Fraction as F
from math import comb, gcd, factorial
import mpmath as mp
mp.mp.dps = 90
batch, cases, seed = sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 3000, int(sys.argv[3]) if len(sys.argv) > 3 else 1
R = random.Random(seed)
class Skip(Exception): pass
class Bad(Exception): pass   # the engine must refuse too

def num():
    k = R.random()
    if k < .5: v = str(R.randint(0, 20))
    elif k < .75: v = f"{R.randint(0,999)}.{R.randint(0,9999):04d}"
    elif k < .9: v = f"0.{R.randint(1,999):03d}"
    else: v = f"{R.randint(1,99)}E{R.randint(-8,8)}"
    return v, F(v)

def M(v): return v if isinstance(v, (mp.mpf, mp.mpc)) else mp.mpf(v.numerator) / v.denominator
def exact(v): return isinstance(v, F)
def zero(v):
    if exact(v): return v == 0
    if abs(v) < mp.mpf(10) ** -60: raise Skip     # cannot tell with this reference
    return False
def real(v):
    if isinstance(v, mp.mpc):
        if v.imag != 0: raise Skip
        return v.real
    return v
UN = {}
def gen(d, ang):
    if d == 0 or R.random() < .12:
        if R.random() < .12:
            c = R.choice(["pi", "e", "phi"]); return c, {"pi": +mp.pi, "e": +mp.e, "phi": (1 + mp.sqrt(5)) / 2}[c]
        return num()
    k = R.choice("++--**//^^npfffffff")
    if k in "+-*/":
        (a, x), (b, y) = gen(d-1, ang), gen(d-1, ang)
        s = f"({a}){k}({b})"
        if k == '/' and zero(y): raise Bad
        if exact(x) and exact(y): return s, {'+': x+y, '-': x-y, '*': x*y}[k] if k != '/' else x/y
        x, y = M(x), M(y)
        r = {'+': lambda: x+y, '-': lambda: x-y, '*': lambda: x*y, '/': lambda: x/y}[k]()
        if k in '+-' and abs(r) < mp.mpf(10)**-40 * (abs(x)+abs(y)): raise Skip
        return s, r
    if k == '^':
        a, x = gen(d-1, ang)
        n = R.choice([-3, -2, -1, 0, 1, 2, 3, 5])
        if R.random() < .3:
            b, y = gen(d-1, ang)
            y = M(real(y)); x = M(real(x))
            if x <= 0 or abs(y) > 50 or abs(mp.log(x)) > 60: raise Skip
            return f"({a})^({b})", x ** y
        if zero(x) and n <= 0: raise Bad
        return f"({a})^{n}", x ** n if exact(x) else M(x) ** n
    if k == 'n':
        a, x = gen(d-1, ang); return f"-({a})", -x
    if k == 'p':
        (a, x), p = gen(d-1, ang), R.randint(1, 99)
        op = R.choice("+-")
        q = F(100 + (p if op == '+' else -p), 100)
        return f"({a}){op}{p}%", x * q if exact(x) else M(x) * M(q)
    f = R.choice(["sin","cos","tan","asin","acos","atan","sinh","cosh","tanh","asinh","acosh","atanh","ln","log","log2","exp","sqrt","cbrt","abs","floor","ceil","trunc","frac","round","round2","sign","fact","ncr","npr","gcd","lcm","min","max","mod","logb","root","gamma"])
    if f == "fact": n = R.randint(0, 60); return f"{n}!", F(factorial(n))
    if f in ("ncr", "npr"):
        n, r = R.randint(0, 60), R.randint(0, 20)
        return f"{f}({n};{r})", F(comb(n, r) * (factorial(r) if f == "npr" else 1))
    if f in ("gcd", "lcm"):
        n, m = R.randint(1, 9999), R.randint(1, 9999)
        return f"{f}({n};{m})", F(gcd(n, m) if f == "gcd" else n * m // gcd(n, m))
    a, x = gen(d-1, ang)
    x = real(x)
    if f in ("min", "max", "mod", "logb"):
        b, y = gen(d-1, ang); y = real(y)
        if f == "mod":
            if zero(y): raise Bad
            if not (exact(x) and exact(y)): raise Skip
            return f"mod({a};{b})", x - y * ((x / y).__floor__())
        if f == "logb":
            if zero(x): raise Bad
            if zero(y) or y < 0 or y == 1: raise Bad
            if x < 0: raise Skip
            l = mp.log(M(y))
            if abs(l) < mp.mpf(10)**-30: raise Skip
            return f"log({a};{b})", mp.log(M(x)) / l
        if exact(x) and exact(y): return f"{f}({a};{b})", (min if f == "min" else max)(x, y)
        return f"{f}({a};{b})", (min if f == "min" else max)(M(x), M(y))
    if f in ("floor", "ceil", "trunc", "frac", "round", "round2", "sign", "abs") and exact(x):
        fl = F(x.__floor__()); t = fl if x >= 0 or fl == x else fl + 1
        half = lambda v: F((abs(v) + F(1, 2)).__floor__()) * (1 if v >= 0 else -1)
        r = {"floor": fl, "ceil": F(x.__ceil__()), "trunc": t, "frac": x - t, "round": half(x), "round2": half(x*100)/100, "sign": F((x > 0) - (x < 0)), "abs": abs(x)}[f]
        return (f"round({a};2)" if f == "round2" else f"{f}({a})"), r
    if f in ("floor", "ceil", "trunc", "frac", "round", "round2"): raise Skip
    if f == "sign": zero(x); return f"sign({a})", F(1 if x > 0 else -1)
    if f == "abs": return f"abs({a})", abs(x)
    X = M(x); u = {"rad": 1, "deg": mp.pi / 180, "grad": mp.pi / 200}[ang]
    if f in ("sin", "cos", "tan"):
        if abs(X) > 1e15: raise Skip
        r = getattr(mp, f)(X * u)
        if f == "tan" and (abs(r) > 1e40): raise Bad if exact(x) else Skip
        if abs(r) < mp.mpf(10)**-60 and abs(X * u) > 1: return f"{f}({a})", F(0)   # sin(pi)
        return f"{f}({a})", r
    if f in ("asin", "acos"):
        if abs(x) > 1: raise Bad
        return f"{f}({a})", getattr(mp, f)(X) / u
    if f == "atan": return f"atan({a})", mp.atan(X) / u
    if f == "atanh":
        if abs(x) >= 1: raise Bad
    if f == "acosh" and x < 1: raise Bad
    if f in ("sinh", "cosh", "exp") and abs(X) > 500: raise Skip
    if f == "tanh" and abs(X) > 50: raise Skip
    if f in ("ln", "log", "log2"):
        if zero(x): raise Bad
        if x < 0: raise Skip
        return f"{f}({a})", mp.log(X) / {"ln": 1, "log": mp.log(10), "log2": mp.log(2)}[f]
    if f == "sqrt":
        return f"sqrt({a})", mp.sqrt(X)
    if f == "cbrt": return f"cbrt({a})", mp.sign(X) * mp.cbrt(abs(X))
    if f == "root":
        n = R.choice([2, 3, 4, 5]);
        if x < 0 and n % 2 == 0: raise Skip
        return f"root({a};{n})", mp.sign(X) * mp.root(abs(X), n) if x != 0 else F(0)
    if f == "gamma":
        if exact(x) and x.denominator == 1 and x <= 0: raise Bad
        if abs(X) > 60: raise Skip
        return f"gamma({a})", mp.gamma(X)
    return f"{f}({a})", getattr(mp, f)(X)

def build():
    ang = R.choice(["rad", "deg", "grad"])
    st = R.getstate()
    try:
        s, v = gen(R.randint(1, 4), ang)
        if not exact(v) and (not mp.isfinite(v)): raise Skip
        return ang, s, v
    except (Skip, Bad, OverflowError, ZeroDivisionError, ValueError): return None

jobs = []
while len(jobs) < cases:
    j = build()
    if j and len(j[1]) < 400: jobs.append(j)
out = subprocess.run([batch], input="".join(f"{a}\t{s}\n" for a, s, _ in jobs), capture_output=True, text=True).stdout.splitlines()
if len(out) != len(jobs): print("CRASH after", len(out), jobs[len(out)][:2]); sys.exit(1)
bad = refused = 0
def read(t):
    t = t.replace("E+", "E")
    if t.endswith("i"):
        body = t[:-1].removesuffix("×")
        cut = max((i for i, c in enumerate(body) if c in "+-" and i > 0 and body[i-1] != "E"), default=0)
        re, im = body[:cut] or "0", body[cut:] or "1"
        if im in "+-": im += "1"
        return mp.mpc(re, im)
    return mp.mpf(t)
for (a, s, v), o in zip(jobs, out):
    if o.startswith("ERR"):
        refused += 1
        if refused <= 15: print("REFUSED", a, s, "=", mp.nstr(M(v), 15), o)
        continue
    r, w = read(o), M(v)
    ok = abs(r - w) <= mp.mpf(10) ** -28 * max(abs(w), mp.mpf(0)) or (w == 0 and r == 0)
    if not ok:
        bad += 1
        if bad <= 15: print("WRONG", a, s, "got", o, "want", mp.nstr(w, 30))
print(f"seed {seed}: {len(jobs)} cases, {bad} wrong, {refused} refused")
sys.exit(bool(bad))
