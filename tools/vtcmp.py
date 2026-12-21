"""Compare retail vtables with ours, slot by slot, to find interfaces whose virtuals moved.

Usage: python tools/vtcmp.py [link name, default all] [class filter]

Reads config/vtables.txt (retail: <class> <offset> <vtable VA> <slot VAs...>), the link map and
image in build/link/, and config/match_all.txt (retail VA -> our symbol for matched functions).
For each class with a primary vtable in both, prints the slot counts and the first slot whose
function is known on both sides but differs. Classes whose slots all agree are left out.
"""
import os, re, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import pe

ROOT = os.path.dirname(HERE)


def main():
    name = sys.argv[1] if len(sys.argv) > 1 else "all"
    flt = sys.argv[2] if len(sys.argv) > 2 else None
    link = os.path.join(ROOT, "build", "link")
    img = pe.Image(os.path.join(link, name + ".pe"))
    mp = open(os.path.join(link, name + ".map"), encoding="latin1").read()

    ours_by_va, vt_ours = {}, {}
    for m in re.finditer(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})", mp, re.M):
        sym, va = m.group(1), int(m.group(2), 16)
        ours_by_va.setdefault(va, sym)
        v = re.match(r"\?\?_7(.+)@@6B@$", sym)
        if v:
            vt_ours[v.group(1)] = va

    # retail VA -> every symbol of ours placed there (identical code is folded, so one retail
    # function can stand for several of ours)
    retail_name = {}
    for line in open(os.path.join(ROOT, "config", "match_all.txt")):
        f = line.split()
        if len(f) >= 4 and f[0] in ("EXACT", "MASKED", "MULTI") and f[1] != "-":
            retail_name.setdefault(int(f[1], 16), set()).add(f[3])
    ours_names = {}
    for m in re.finditer(r"^\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})", mp, re.M):
        ours_names.setdefault(int(m.group(2), 16), set()).add(m.group(1))

    text = [s for s in img.sections if s.name.startswith(".text")]

    def in_text(va):
        return any(s.rva + img.image_base <= va < s.rva + img.image_base + s.vsize for s in text)

    shown = 0
    for line in open(os.path.join(ROOT, "config", "vtables.txt")):
        f = line.split()
        if len(f) < 4 or f[1] != "0":
            continue
        cls = f[0]
        if flt and flt not in cls:
            continue
        mangled = cls if "@" in cls else cls
        if mangled not in vt_ours:
            continue
        rslots = [int(x, 16) for x in f[3:]]
        va = vt_ours[mangled]
        oslots = []
        while len(oslots) < len(rslots) + 64:
            try:
                p = img.u32(va + 4 * len(oslots))
            except Exception:
                break
            if not in_text(p) and p != img.image_base:  # image base: a slot whose function we lack
                break
            oslots.append(p)
        if len(oslots) <= 1:
            continue  # abstract interface: its pure slots are not code
        first = None
        for i, r in enumerate(rslots):
            rn = retail_name.get(r)
            on = ours_names.get(oslots[i]) if i < len(oslots) else None
            if not rn or not on:
                continue
            if any(n.startswith("??_") for n in rn | on):
                continue  # deleting destructors fold together
            if not (rn & on):
                first = (i, sorted(rn)[0], sorted(on)[0])
                break
        if first is None and len(oslots) == len(rslots):
            continue
        shown += 1
        msg = "%-40s retail %3d ours %3d" % (cls, len(rslots), len(oslots))
        if first:
            i, rn, on = first
            msg += "  slot %d (0x%x): retail %s | ours %s" % (i, i * 4, rn, on)
        print(msg)
    print("%d classes differ" % shown)


if __name__ == "__main__":
    main()
