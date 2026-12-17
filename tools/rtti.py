"""Recover MSVC RTTI from the retail image: class names, vtables and their slots.

Usage: python tools/rtti.py                  -> config/vtables.txt (all classes)
       python tools/rtti.py <class> [...]    -> print those classes' vtables

MSVC layout (32-bit, big-endian pointers here):
  TypeDescriptor:   pVFTable, spare, char name[] (".?AVclass@@")
  CompleteObjectLocator: signature, offset, cdOffset, pTypeDescriptor, pClassHierarchyDescriptor
  vtable[-1] = &CompleteObjectLocator
"""
import os, re, sys, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe
from match import ROOT, ORIG


def scan(img, allow_null=False):
    d = img.data
    base = img.image_base
    secs = [(img.image_base + s.rva, s.vsize, s.name) for s in img.sections]
    text = img.section(".text")[0]
    tlo, thi = base + text.rva, base + text.rva + text.vsize

    def in_data(va):
        return any(lo <= va < lo + n and nm in (".rdata", ".data") for lo, n, nm in secs)

    # Type descriptors from their names.
    tds = {}
    for m in re.finditer(rb"\.\?A[VU][A-Za-z0-9_@?$]+@@\0", d):
        name_va = img.va(m.start())
        if name_va is not None:
            tds[name_va - 8] = m.group()[4:-3].decode()
    # Index every aligned big-endian word in .rdata/.data that points to a TD (COL candidates).
    cols = {}
    for lo, n, nm in secs:
        if nm not in (".rdata", ".data"):
            continue
        blob = img.read(lo, n)
        for i in range(0, len(blob) - 20, 4):
            sig, o, cd, td = struct.unpack_from(">IIII", blob, i)
            if sig == 0 and td in tds and o < 0x10000 and cd < 0x10000:
                cols[lo + i] = (tds[td], o)
    # vtables: a word == COL address, followed by code pointers.
    vts = []
    for lo, n, nm in secs:
        if nm not in (".rdata", ".data"):
            continue
        blob = img.read(lo, n)
        for i in range(0, len(blob) - 8, 4):
            w, = struct.unpack_from(">I", blob, i)
            if w in cols:
                slots = []
                j = i + 4
                while j + 4 <= len(blob):
                    f, = struct.unpack_from(">I", blob, j)
                    if not (tlo <= f < thi or (allow_null and f == 0)):
                        break
                    slots.append(f)
                    j += 4
                if slots:
                    cls, o = cols[w]
                    vts.append((cls, o, lo + i + 4, slots))
    return vts


def main():
    if len(sys.argv) > 2 and sys.argv[1] == "--compare":
        compare(sys.argv[2])
        return
    img = pe.Image(ORIG)
    vts = scan(img)
    if len(sys.argv) > 1:
        for cls, o, va, slots in vts:
            if cls in sys.argv[1:]:
                print("%s (offset %d) vtable %08x, %d slots" % (cls, o, va, len(slots)))
                for k, f in enumerate(slots):
                    print("  %3d 0x%03x %08x" % (k, 4 * k, f))
        return
    os.makedirs(os.path.join(ROOT, "config"), exist_ok=True)
    with open(os.path.join(ROOT, "config", "vtables.txt"), "w", newline="\n") as f:
        for cls, o, va, slots in sorted(vts):
            f.write("%s %d %08x %s\n" % (cls, o, va, " ".join("%08x" % s for s in slots)))
    print("%d vtables, %d classes" % (len(vts), len(set(v[0] for v in vts))))


def compare(name):
    """Slot counts per class: retail vs our link build/link/<name>.pe."""
    ours = {}
    for cls, o, va, slots in scan(pe.Image(os.path.join(ROOT, "build", "link", name + ".pe")), allow_null=True):
        if o == 0:
            ours[cls] = len(slots)
    rows = []
    for cls, o, va, slots in scan(pe.Image(ORIG)):
        if o == 0 and cls in ours and ours[cls] != len(slots):
            rows.append((len(slots) - ours[cls], cls, len(slots), ours[cls]))
    for d, cls, r, u in sorted(rows, key=lambda x: x[1]):
        print("%-40s retail %3d ours %3d (%+d)" % (cls, r, u, d))
    print("%d classes differ" % len(rows))


if __name__ == "__main__":
    main()
