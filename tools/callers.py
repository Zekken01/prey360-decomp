"""List retail functions that call or branch to an address, and data words that point at it (vtables).

Usage: python tools/callers.py 0xADDRESS [...]
Matched callers are named from config/match_all.txt.
"""
import os, sys, struct, bisect
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ORIG
from fuzzy import retail_functions

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
img = pe.Image(ORIG)
text = img.section(".text")[0]
base = img.image_base + text.rva
raw = img.read(base, text.vsize)
starts = sorted(a for a, n in retail_functions(img))
names = {}
for line in open(os.path.join(ROOT, "config", "match_all.txt")):
    r = line.split()
    if len(r) >= 4 and r[1] != "-":
        names.setdefault(int(r[1], 16), r[3])

calls = {}
for off in range(0, len(raw) - 3, 4):
    w = struct.unpack_from(">I", raw, off)[0]
    if w >> 26 == 18 and not w & 2:
        li = w & 0x03FFFFFC
        if li & 0x02000000:
            li -= 0x04000000
        calls.setdefault((base + off + li) & 0xFFFFFFFF, []).append((base + off, "bl" if w & 1 else "b"))


def owner(a):
    i = bisect.bisect_right(starts, a) - 1
    return starts[i] if i >= 0 else 0


for s in sys.argv[1:]:
    t = int(s, 16)
    print("%08x:" % t)
    for site, kind in calls.get(t, []):
        f = owner(site)
        print("  %-2s %08x in %08x %s" % (kind, site, f, names.get(f, "")))
    pat = struct.pack(">I", t)
    for sec in img.sections:
        if sec.name in (".text",):
            continue
        data = img.read(img.image_base + sec.rva, sec.vsize)
        i = data.find(pat)
        while i >= 0:
            if i % 4 == 0:
                print("  data %08x (%s)" % (img.image_base + sec.rva + i, sec.name))
            i = data.find(pat, i + 1)
