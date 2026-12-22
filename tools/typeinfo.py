"""Names from retail's class registration.

typeinfo.py <name>     (name: a link that match.py made, e.g. all)

Every idClass type has a static idTypeInfo whose constructor takes the class name as a string and the
addresses of its CreateInstance, Spawn, Save and Restore functions. The initializers are all in
retail, so they say exactly which function each address is, also where many functions have identical
code. Writes config/pins.txt: <retail address> <symbol>. match.py places a function at its pin when
the code there is the same.

The third constructor argument is the class's event callback table: pairs of event and function. Where
our table (from the build/link/<name> image) and retail's have the same length, entry by entry they
name the same functions.
"""
import os
import re
import struct
import sys

import pe
from match import ORIG, ROOT, map_functions

INIT_SIZE = 108
SIGS = (("CreateInstance", "SAPAVidClass@@XZ"), ("Spawn", "XXZ"), ("Save", "XPAVidSaveGame@@@Z"),
        ("Restore", "XPAVidRestoreGame@@@Z"))
ACCESS = ("", "QAA", "IAA", "AAA", "QBA", "IBA", "ABA", "UAA", "UBA", "MAA", "MBA", "EAA", "EBA")


def call_arguments(img, va, n):
    """Constant registers at the first call in the code at va."""
    regs = {}
    for w in struct.unpack(">%dI" % (n // 4), img.read(va, n)):
        op, d, a, imm = w >> 26, (w >> 21) & 31, (w >> 16) & 31, w & 0xFFFF
        s = imm - 0x10000 if imm & 0x8000 else imm
        if op == 15 and a == 0:
            regs[d] = imm << 16
        elif op == 14:
            regs[d] = s & 0xFFFFFFFF if a == 0 else (regs[a] + s) & 0xFFFFFFFF if a in regs else 0
        elif op == 18 and w & 1:
            return regs
    return {}


def name_at(img, va):
    try:
        m = re.match(rb"[A-Za-z_]\w*\0", img.read(va, 96))
    except Exception:
        return None
    return m.group()[:-1].decode() if m else None


def classes(img):
    """Class name -> constructor arguments (registers) of every idTypeInfo initializer in img."""
    starts = {va for va, n in img.functions()}
    res = {}
    for va, n in img.functions():
        if n == INIT_SIZE:
            r = call_arguments(img, va, n)
            cls, sup = name_at(img, r.get(4, 0)), name_at(img, r.get(5, 0))
            if cls and (sup or cls == "idClass") and r.get(7, 0) in starts:
                res[cls] = r
    return res


def callbacks(img, va):
    """Function addresses of an event callback table."""
    res = []
    text = img.section(".text")[0]
    lo, hi = img.image_base + text.rva, img.image_base + text.rva + text.vsize
    while va:
        try:
            ev, fn = struct.unpack(">II", img.read(va + 8 * len(res), 8))
        except Exception:
            return res
        if not ev or not lo <= fn < hi:
            return res
        res.append(fn)
    return res


def main():
    img = pe.Image(ORIG)
    symbols = set()
    for l in open(os.path.join(ROOT, "config", "match_%s.txt" % sys.argv[1])):
        symbols.add(l.split(None, 3)[3].strip())
    pins, theirs = {}, classes(img)
    for cls, r in theirs.items():
        for reg, (fn, sig) in zip((7, 8, 9, 10), SIGS):
            for acc in ACCESS:
                s = "?%s@%s@@%s%s" % (fn, cls, acc, sig)
                if s in symbols and r.get(reg):
                    pins[s] = r[reg]
                    break
    base = os.path.join(ROOT, "build", "link", sys.argv[1])
    link = pe.Image(base + ".pe")
    names = {va: s for va, n, s in map_functions(open(base + ".map", encoding="latin1").read(), link)}
    votes = {}
    for cls, r in classes(link).items():
        if cls not in theirs:
            print("not in retail:", cls)
            continue
        a, b = callbacks(link, r.get(6, 0)), callbacks(img, theirs[cls].get(6, 0))
        if len(a) != len(b):
            print("%s: %d callbacks, retail %d" % (cls, len(a), len(b)))
            continue
        for x, y in zip(a, b):
            if x in names:
                votes.setdefault(names[x], set()).add(y)
    for s, v in votes.items():
        if len(v) == 1 and s not in pins:
            pins[s] = v.pop()
    with open(os.path.join(ROOT, "config", "pins.txt"), "w", newline="\n") as f:
        for s, va in sorted(pins.items(), key=lambda p: (p[1], p[0])):
            f.write("%08x %s\n" % (va, s))
    print("%d classes, %d functions" % (len(theirs), len(pins)))


if __name__ == "__main__":
    main()
