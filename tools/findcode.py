"""Compile + LTCG-link a test source, then search the retail .text for each function.

Usage: python tools/findcode.py <src.cpp> [cl flags...]
Prints each function of our image, its size, and retail addresses whose bytes
match exactly (branch/reloc masking not applied yet: use on leaf functions).
"""
import os, sys, tempfile, shutil
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, xdk

ORIG = os.environ.get("PREY360_ORIG") or os.path.join(xdk.ROOT, "orig", "default.pe")


def build(src, flags, work):
    shutil.copy(src, work)
    name = os.path.basename(src)
    obj = os.path.splitext(name)[0] + ".obj"
    xdk.run("cl", ["/nologo", "/c", "/GL"] + flags + [name], cwd=work, check=True)
    rc, out = xdk.run("link", ["/nologo", "/LTCG", "/NODEFAULTLIB", "/FORCE:UNRESOLVED", "/NOENTRY", "/DLL",
                               "/OPT:NOREF", "/OUT:t.exe", "/MAP:t.map", obj], cwd=work)
    return pe.Image(os.path.join(work, "t.pe")), open(os.path.join(work, "t.map"), encoding="latin1").read()


def map_functions(mp, img, libraries=False):
    """(va, size, name) for every code symbol in a link map. Leaf functions have no .pdata.
    Functions that come from a library (listed as "d3d9.lib:clear.obj") only with libraries=True."""
    secs, syms = {}, []
    for line in mp.splitlines():
        p = line.split()
        if len(p) >= 4 and p[-1] == "CODE" and ":" in p[0]:
            sec, off = p[0].split(":")
            secs[int(sec, 16)] = int(off, 16) + int(p[1].rstrip("H"), 16)
        elif len(p) >= 5 and p[3] == "f" and ":" in p[0]:
            sec, off = p[0].split(":")
            syms.append((int(sec, 16), int(off, 16), int(p[2], 16), p[1], ":" in p[-1]))
    syms.sort()
    exact = dict(img.functions()) if img is not None else {}  # .pdata lengths are exact
    out = []
    for i, (sec, off, va, name, lib) in enumerate(syms):
        j = i + 1
        while j < len(syms) and syms[j][:2] == (sec, off):  # several names of one folded function
            j += 1
        end = syms[j][1] if j < len(syms) and syms[j][0] == sec else secs.get(sec, off)
        size = end - off
        if va in exact and exact[va] <= size:
            size = exact[va]
        if libraries or not lib:
            out.append((va, size, name))
    return out


def main():
    src, flags = sys.argv[1], sys.argv[2:]
    orig = pe.Image(ORIG)
    text = [s for s in orig.sections if s.name == ".text"][0]
    tdata = orig.data[orig.off(orig.image_base + text.rva):orig.off(orig.image_base + text.rva) + text.vsize]
    tbase = orig.image_base + text.rva
    os.makedirs(os.path.join(xdk.ROOT, "build"), exist_ok=True)
    work = tempfile.mkdtemp(prefix="fc_", dir=os.path.join(xdk.ROOT, "build"))
    img, mp = build(src, flags, work)
    for va, n, name in map_functions(mp, img):
        code = img.read(va, n)
        while code.endswith(b"\0\0\0\0"):
            code = code[:-4]
        n = len(code)
        hits, i = [], tdata.find(code)
        while i >= 0 and len(hits) < 5:
            if i % 4 == 0:
                hits.append("%08x" % (tbase + i))
            i = tdata.find(code, i + 1)
        print("%-40s %5d  %s" % (name, n, " ".join(hits) or "-"))
    shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
