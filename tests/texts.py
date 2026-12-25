#!/usr/bin/env python3
"""Every text of the interface has its five translations, with the same %1, %2."""
import glob, re, sys
rows = {}
bad = 0
for n, l in enumerate(open("resources/i18n.tsv", encoding="utf8"), 1):
    c = l.rstrip("\n").split("\t")
    if len(c) != 6 or not all(c): print(f"line {n}: {len(c)} columns: {c[0]}"); bad += 1; continue
    if c[0] in rows and rows[c[0]] != c[1:]: print("twice, and different:", c[0]); bad += 1
    rows[c[0]] = c[1:]
    for t in c[1:]:
        if sorted(re.findall(r"%\d", t)) != sorted(re.findall(r"%\d", c[0])) and "%1" in c[0]: print("placeholders:", t); bad += 1
used = set()
src = "".join(open(f, encoding="utf8").read() for f in glob.glob("src/*.cpp"))
used |= set(re.findall(r'\bT\("((?:[^"\\]|\\.)*)"\)', src))
used |= set(re.findall(r'\b(?:text|label|row|section|check|result)\("((?:[^"\\]|\\.)*)"', src))
for m in re.findall(r'choices\(\{(.*?)\}, ("[^"]*")\)', src, re.S): used |= set(re.findall(r'"([^"]*)"', m[0] + m[1]))
used |= set(re.findall(r'key\("[^"]*", (?:F|O|D|Key::Clear|Key::Equals), (?:"[^"]*"|\{\}), "([^"]*)"\)', src))
def table(start): return src[src.index(start):src.index("};", src.index(start))]
used |= set(re.findall(r'\{"[^"]*", "([^"]*)"\}', table("functionList{")))
used |= set(re.findall(r'"([^"]*)"\}', table("constantList{")))
used |= set(re.findall(r'\{"[^"]*", "[^"]*", "([^"]*)"\}', table("Mode> m{")))
used |= set(re.findall(r'\{"((?:[^"\\])*)", "[^"]*"\}', table("themeOptions{")))
m = table("MoneyTool> t{") + src[src.index("MoneyTool> t{"):src.index("class MoneyPage")]
used |= {t for t in re.findall(r'"([^"]*[A-Za-z][^"]*)"', m)}
used |= set(re.findall(r'out.push_back\(\{"([^"]*)"', src)) | set(re.findall(r'rows(?:\.push_back\(| = \{)\{"([^"]*)"', src))
used |= {l.split("\t")[0] for l in open("resources/units.tsv", encoding="utf8") if l[0] != "#"}
same = {"A", "B", "A × B", "A + B", "A − B", "\\1"}
for t in sorted(used - same):
    if t.replace('\\"', '"') not in rows: print("no translation:", t); bad += 1
print(f"{len(rows)} texts, {bad} problems")
sys.exit(bool(bad))
