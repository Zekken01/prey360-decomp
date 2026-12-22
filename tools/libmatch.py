"""Find XDK static library functions in the retail .text.

The libraries ship as ordinary COFF objects (big-endian PowerPC code), so each function's bytes and
relocations are known exactly: relocated fields are ignored and the rest must be identical.

Some code is in the image more than once (d3dx9 and xgraphics each contain the shader compiler). Those
functions are placed by link order: the linker keeps each object's functions together and in order, so
a function must lie between the placed functions before and after it in its object.

Usage: python tools/libmatch.py [lib names...]     (default: the release libraries listed below)
Writes config/libmatch.txt: <retail VA> <size> <lib>:<member> <symbol>
"""
import os, sys, struct, collections
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, xdk
from match import ORIG, ROOT

LIBDIR = os.path.join(xdk.XDK, "lib", "xbox") if hasattr(xdk, "XDK") else None

DEFAULT = ["libcMT.lib", "libcpMT.lib", "d3d9.lib", "d3dx9.lib", "xapilib.lib", "xaudio.lib", "xact.lib",
           "xgraphics.lib", "xmedia.lib", "xnet.lib", "xonline.lib", "xhv.lib", "x3daudio.lib", "xmp.lib",
           "xbdm.lib", "vcomp.lib", "xmcore.lib", "xboxkrnl.lib", "dxerr9.lib"]

# PowerPC relocation types (IMAGE_REL_PPC_*): which bits of the word at the location they patch.
MASK_LOW16 = 0x0000FFFF
MASK_LI = 0x03FFFFFC
MASK_BD = 0x0000FFFC
RELMASK = {0x01: 0xFFFFFFFF, 0x02: 0xFFFFFFFF, 0x03: MASK_LI, 0x04: MASK_LOW16, 0x05: MASK_BD,
           0x06: MASK_LI, 0x07: MASK_BD, 0x0A: 0xFFFFFFFF, 0x0B: 0xFFFFFFFF, 0x0C: MASK_LOW16,
           0x0D: MASK_LOW16, 0x0F: 0xFFFFFFFF, 0x10: MASK_LOW16, 0x11: MASK_LOW16, 0x13: MASK_LOW16,
           0x14: MASK_LOW16}
REL_PAIR = 0x12  # carries data, not a location


def ar_members(data):
    """(name, bytes) of every COFF member of an archive."""
    assert data[:8] == b"!<arch>\n"
    pos, longnames, out = 8, b"", []
    while pos + 60 <= len(data):
        hdr = data[pos:pos + 60]
        name = hdr[:16].rstrip()
        size = int(hdr[48:58])
        body = data[pos + 60:pos + 60 + size]
        if name == b"//":
            longnames = body
        elif name != b"/":
            if name.startswith(b"/") and name[1:].isdigit():
                o = int(name[1:])
                name = longnames[o:longnames.index(b"\0", o)] if b"\0" in longnames[o:] else longnames[o:]
            out.append((name.decode("latin1").rstrip("/"), body))
        pos += 60 + size + (size & 1)
    return out


def coff_functions(obj):
    """(symbol, code bytes, per-word masks) for each code section with a defined symbol."""
    if len(obj) < 20:
        return []
    machine, nsec, _, symptr, nsym, optsz, _ = struct.unpack_from("<HHIIIHH", obj, 0)
    if machine != 0x1F2 or nsec == 0xFFFF:  # big-endian PowerPC objects only (skip import members)
        return []
    secs = []
    for i in range(nsec):
        o = 20 + optsz + 40 * i
        name, vsize, va, rsize, rptr, relptr, _, nrel, _, ch = struct.unpack_from("<8sIIIIIIHHI", obj, o)
        secs.append((rsize, rptr, relptr, nrel, ch))
    strtab = symptr + 18 * nsym

    def symname(raw):
        if raw[:4] == b"\0\0\0\0":
            o = strtab + struct.unpack_from("<I", raw, 4)[0]
            return obj[o:obj.index(b"\0", o)].decode("latin1")
        return raw.rstrip(b"\0").decode("latin1")

    names, funcs = collections.defaultdict(list), collections.defaultdict(set)
    i = 0
    while i < nsym:
        raw, value, secno, typ, cls, naux = struct.unpack_from("<8sIhHBB", obj, symptr + 18 * i)
        if secno > 0 and cls in (2, 3) and naux == 0:
            names[secno - 1].append((value, symname(raw), cls))
            if typ == 0x20:
                funcs[secno - 1].add((value, symname(raw)))
        i += 1 + naux
    out = []
    for k, (rsize, rptr, relptr, nrel, ch) in enumerate(secs):
        if not (ch & 0x20) or rsize == 0 or not names.get(k):
            continue
        code = obj[rptr:rptr + rsize]
        masks = [0] * (rsize // 4)
        for r in range(nrel):
            loc, _, typ = struct.unpack_from("<IIH", obj, relptr + 10 * r)
            typ &= 0xFF
            if typ == REL_PAIR or typ == 0:
                continue
            if loc // 4 < len(masks):
                masks[loc // 4] |= RELMASK.get(typ, 0xFFFFFFFF)
        syms = sorted(names[k])
        # Split the section at each external function symbol (one per COMDAT with /Gy, several otherwise).
        starts = [v for v, n, c in syms if (c == 2 or (v, n) in funcs[k]) and v % 4 == 0] or [syms[0][0]]
        starts = sorted(set(starts))
        for j, s in enumerate(starts):
            e = starts[j + 1] if j + 1 < len(starts) else rsize
            nm = next(n for v, n, c in syms if v == s)
            out.append((nm, code[s:e], masks[s // 4:e // 4]))
    return out


def build_index(raw):
    """Every offset at which each pair of words occurs."""
    idx = collections.defaultdict(list)
    for o in range(0, len(raw) - 7, 4):
        idx[raw[o:o + 8]].append(o)
    return idx


def find_all(code, words, masks, n, raw, idx, limit=400):
    """Offsets in raw where the function's unmasked bits are found."""
    best = None
    for i in range(n - 1):      # the rarest pair of whole words; the prologue's are everywhere
        if not masks[i] and not masks[i + 1]:
            at = idx.get(code[4 * i:4 * i + 8], ())
            if best is None or len(at) < len(best[1]):
                best = (i, at)
                if len(at) < 4:
                    break
    if best is None or len(best[1]) > 20000:
        return None
    k = best[0]
    hits = []
    for c in best[1]:
        st = c - 4 * k
        if st < 0 or st + 4 * n > len(raw):
            continue
        for i in range(n):
            if (words[i] ^ struct.unpack_from(">I", raw, st + 4 * i)[0]) & ~masks[i] & 0xFFFFFFFF:
                break
        else:
            hits.append(st)
            if len(hits) > limit:
                return None
    return hits


def main():
    libs = sys.argv[1:] or DEFAULT
    libdir = os.path.join(xdk.ROOT, "..", "xdk2732", "xdk", "XDK", "lib", "xbox")
    libdir = os.environ.get("PREY360_XDKLIB", os.path.normpath(libdir))
    img = pe.Image(ORIG)
    text = img.section(".text")[0]
    base = img.image_base + text.rva
    raw = img.read(base, text.vsize)
    idx = build_index(raw)
    objs = []       # (lib, member, [(symbol, size, hits)])
    for lib in libs:
        p = os.path.join(libdir, lib)
        if not os.path.exists(p):
            print("missing", lib)
            continue
        for mname, obj in ar_members(open(p, "rb").read()):
            rows = []
            for sym, code, masks in coff_functions(obj):
                n = len(code) // 4
                while n and code[4 * n - 4:4 * n] == b"\0\0\0\0" and not masks[n - 1]:
                    n -= 1
                if n < 2:
                    continue
                words = struct.unpack(">%dI" % n, code[:4 * n])
                hits = find_all(code, words, masks, n, raw, idx)
                if hits:
                    rows.append((sym, 4 * n, hits))
            if rows:
                objs.append((lib, mname.split("\\")[-1], rows))
    taken, out = {}, []

    def place(o, j, st):
        lib, mname, rows = objs[o]
        sym, size, _ = rows[j]
        taken[st] = (o, j)
        spot[o][j] = st
        out.append((base + st, size, "%s:%s" % (lib, mname), sym))

    spot = [[None] * len(o[2]) for o in objs]
    for o, (lib, mname, rows) in enumerate(objs):
        for j, (sym, size, hits) in enumerate(rows):
            if len(hits) == 1 and size >= 12 and hits[0] not in taken:
                place(o, j, hits[0])
    print("unique: %d functions, %d bytes" % (len(out), sum(r[1] for r in out)))
    again = True
    while again:
        again = False
        for o, (lib, mname, rows) in enumerate(objs):
            for j, (sym, size, hits) in enumerate(rows):
                if spot[o][j] is not None:
                    continue
                lo = next((spot[o][i] for i in range(j - 1, -1, -1) if spot[o][i] is not None), None)
                hi = next((spot[o][i] for i in range(j + 1, len(rows)) if spot[o][i] is not None), None)
                if lo is None and hi is None:
                    continue
                if lo is None:
                    lo = hi - 0x4000
                if hi is None:
                    hi = lo + 0x4000
                c = [h for h in hits if lo < h < hi and h not in taken]
                if len(c) == 1:
                    place(o, j, c[0])
                    again = True
    print("by link order: %d functions, %d bytes" % (len(out), sum(r[1] for r in out)))
    out.sort()
    # A function inside another placed one is a chance match of a shorter one.
    rows, end = [], 0
    for r in out:
        if r[0] >= end:
            rows.append(r)
            end = r[0] + r[1]
    with open(os.path.join(ROOT, "config", "libmatch.txt"), "w", newline="\n") as f:
        for va, n, where, sym in rows:
            f.write("%08x %6d %s %s\n" % (va, n, where, sym))
    print("total %d functions, %d bytes" % (len(rows), sum(r[1] for r in rows)))


if __name__ == "__main__":
    main()
