"""Write the current numbers into README.md, from config/coverage_all.txt (made by tools/coverage.py).

Usage: python tools/progress.py
"""
import collections, re

rows = collections.defaultdict(lambda: [0, 0])
for line in open("config/coverage_all.txt"):
    f = line.split()
    if len(f) >= 3:
        rows[f[2]][0] += 1
        rows[f[2]][1] += int(f[1])
rows["REST"] = [a + b for a, b in zip(rows["PAIRED"], rows["UNKNOWN"])]
total = sum(v[1] for k, v in rows.items() if k != "REST")
share = lambda k: 100.0 * rows[k][1] / total
text = open("README.md", encoding="utf-8").read()
for label, k in (("Game and engine, matching", "OURS"), ("Game and engine, not matching yet", "REST"), ("Microsoft's libraries", "LIB")):
    text, n = re.subn(r"\| %s \| [\d,]+ \| [\d.]+%% \|" % re.escape(label), "| %s | %s | %.1f%% |" % (label, format(rows[k][0], ","), share(k)), text)
    assert n == 1, label
done = 100 * share("OURS") / (100 - share("LIB"))
text, n = re.subn(r"\*\*[\d.]+%\*\* of the code there is to write", "**%.0f%%** of the code there is to write" % done, text)
assert n == 1
open("README.md", "w", encoding="utf-8", newline="\n").write(text)
print("%.1f%% matching, %.1f%% without the libraries" % (share("OURS"), done))
