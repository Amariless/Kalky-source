#!/usr/bin/env python3
"""Fills a throwaway HOME for measuring: load.py HOME ENTRIES"""
import json, os, random, sys, time
home, n = sys.argv[1], int(sys.argv[2])
r = random.Random(7)
data, conf = f"{home}/.local/share/kalky", f"{home}/.config/kalky"
os.makedirs(data, exist_ok=True); os.makedirs(conf, exist_ok=True)
with open(f"{data}/history.jsonl", "w") as f:
    for i in range(n):
        a, b, c = r.randint(1, 99999), r.randint(1, 999), r.randint(1, 99)
        v = a * b + c
        e = {"a": 0, "c": str(v), "e": f"{a}×{b}+{c}", "r": [False, False, str(v).rstrip("0"), len(str(v))]}
        if i % 4 == 0:
            e.update(e=f"√({a})÷3+sin({c})", c=f"(sqrt({a})/3+sin({c}))", r=[False, True, "".join(str(r.randint(1, 9)) for _ in range(60)), 2])
        f.write(json.dumps(e, separators=(",", ":"), ensure_ascii=False) + "\n")
letters = "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
rates = {letters[i // 26] + letters[i % 26] + "X": round(r.uniform(.2, 900), 4) for i in range(155)}
rates.update(USD=1, EUR=.85, COP=3900, GBP=.74, JPY=156, MXN=18)
json.dump({"result": "success", "base_code": "USD", "time_last_update_unix": int(time.time()), "rates": rates}, open(f"{data}/rates.json", "w"))
open(f"{conf}/kalky.ini", "w").write("[General]\nwelcomed=true\nupdates=false\nlanguage=es\ntheme=light\nmode=basic\n")
