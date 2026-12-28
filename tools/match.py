"""Link Xenon objects with /LTCG and find each of our functions in the retail .text.

Usage: python tools/match.py <name> <obj or dir>...
  REUSE=1 matches the existing build/link/<name>.pe, _plain.pe and _ref.pe again without linking.
  Links build/obj/... objects into build/link/<name>.pe (+ .map) and writes
  config/match_<name>.txt: one line per function of ours:
      <status> <retail VA or -> <size> <symbol>
  status: EXACT  identical bytes at one retail address
          MASKED identical after address masking (tools/ppcmask.py), unique
          MULTI  several retail addresses (identical small functions)
          NONE   not found
  Then tools/xprop.py places functions through calls and vtables (MULTI or NONE that the matched
  code pins to one address and whose code matches there become EXACT or MASKED).
"""
import os, sys, struct
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, xdk, ppcmask
from findcode import map_functions

ROOT = xdk.ROOT
ORIG = os.environ.get("PREY360_ORIG") or os.path.join(ROOT, "orig", "default.pe")


def collect(paths):
    objs = []
    for p in paths:
        if os.path.isdir(p):
            # Retail's static initializer table lists files sorted without case within each folder
            # (CmdSystem, Common, Console, CVarSystem), as a Visual Studio project orders them.
            for dp, dn, fn in os.walk(p):
                dn.sort(key=str.lower)
                objs += [os.path.join(dp, f) for f in sorted(fn, key=str.lower) if f.endswith(".obj")]
        else:
            objs.append(p)
    objs.sort(key=link_key)  # stable
    return objs


# Retail's link order, read off the addresses of matched functions: its code and its constants run through
# the objects backwards. The order matters beyond layout: LTCG uses the last-linked file's `static const
# float X = 1.0f` for every literal 1.0f, and addresses constants near one another through a shared base.
# id's video encoder (tools/compilers/roqvq) is linked although nothing calls it: its 24 calls of Mem_ClearedAlloc
# decide how the linker inlines that function everywhere else. Dmap, renderbump and the AAS builder are not linked.
# Within a folder files are in alphabetical order; Venom's own files (names are ours) sit where given.
LINK_DIRS = ["idlib", "cm", "framework", "framework/async", "venom", "tools/compilers", "renderer", "sys",
             "sys/win32", "ui", "game", "prey", "sound", "xdksamples"]
LINK_AS = {"venom/vxstats": ("framework", "session_stats"),
           "venom/vxlive": ("venom", "1"), "venom/vxlivelobby": ("venom", "15"), "venom/vxvoice": ("venom", "2"), "venom/vxcontent": ("venom", "3"),
           "venom/vxpak": ("venom", "4"), "venom/vxpakentry": ("venom", "35"), "venom/vxpakmap": ("venom", "345"), "venom/vxpaktexture": ("venom", "45"), "venom/vxrenderdevice": ("renderer", "vx"),
           "venom/vxgamepad": ("sys", "a"), "xdksamples/cwavebankstream": ("sound", "0"),
           "xdksamples/peakmetereffect": ("sound", "1"), "venom/vxsoundcache": ("sound", "snd_cache"),
           "venom/vxsoundemitter": ("sound", "snd_emitter"), "venom/vxsoundsystem": ("sound", "snd_system"),
           "venom/vxaudiohardware": ("sys/win32", "win_snd"), "sys/win32/win_main": ("sys/win32", "win_i"), "sys/win32/win_qgl": ("sys/win32", "win_i1"),
           "sys/win32/win_shared": ("sys/win32", "win_i2"), "sys/win32/win_init": ("sys/win32", "win_m"),
           "renderer/model_beam_hh": ("renderer", "model_pq"), "ui/translation": ("ui", "ptranslation"), "renderer/tr_hhdeform": ("ui", "~"),
           "venom/vxsoundwavefile": ("sound", "snd_wavefile"),
           # last: its copies of DOOM_TO_METERS (0x8205CB38) and METERS_TO_DOOM (0x829C6ECC) stand behind vxSoundWorld's data
           "idlib/precompiled": ("xdksamples", "precompiled"), "venom/vxsoundworld": ("sound", "snd_world")}


def link_key(obj):
    rel = os.path.relpath(os.path.abspath(obj), os.path.join(ROOT, "build")).replace("\\", "/").lower()
    rel = rel.split("/", 1)[-1]  # below obj or another object folder
    rel = rel[:-4] if rel.endswith(".obj") else rel
    d, f = LINK_AS.get(rel) or (os.path.dirname(rel), os.path.basename(rel))
    top = d
    while top and top not in LINK_DIRS:
        top = os.path.dirname(top)
    if top not in LINK_DIRS:
        return (len(LINK_DIRS), "", 0, "")
    late = top == "prey" and (f.startswith("ai_") or f.startswith("game_monster_ai"))  # after the rest of Prey
    return (LINK_DIRS.index(top), d[len(top):], late, f)


# in the order of retail's link line, read off the places of the library code and data; the last five are not proven
XDK_LIBS = ("d3d9.lib d3dx9.lib xgraphics.lib xnet.lib xaudio.lib libcpMT.lib xonline.lib libcMT.lib xhv.lib xapilib.lib "
            "xmedia.lib xmp.lib x3daudio.lib xact.lib xboxkrnl.lib oldnames.lib")


def library_args(names=XDK_LIBS):
    return ["/LIBPATH:" + os.path.normpath(os.path.join(ROOT, "..", "xdk2732", "xdk", "XDK", "lib", "xbox"))] + names.split()


RETAIL_PDB = r"d:\Prey\Sourcecode\Final XENON Release\XENON Prey.pdb"


def _link(name, out, rsp, extra, ref=False):
    if os.environ.get("REUSE") and os.path.exists(os.path.join(out, name + ".pe")):  # re-match only
        return pe.Image(os.path.join(out, name + ".pe")), open(os.path.join(out, name + ".map"), encoding="latin1").read()
    for ext in (".pe", ".exe", ".map"):
        if os.path.exists(os.path.join(out, name + ext)):
            os.remove(os.path.join(out, name + ext))
    # The reference link takes the XDK libraries in, as retail's did. A function of ours that a library calls
    # (the C++ library's strings, operator new) must then keep the plain calling convention; without the
    # libraries the linker specialises it for our few callers. LINKLIBS= turns them off, or names others.
    use = os.environ.get("LINKLIBS", "all" if ref else "")
    libs = library_args(use.replace("all", XDK_LIBS)) if use else []
    # Retail's linker folded equal packaged functions (550 deleting destructors of ours are 292 there); ordinary
    # functions are not packaged (/Gy-), so those stay double. The other two links keep every copy apart.
    # The stack, and a debug directory with this path, stand in retail's header (tools/pehdr.py).
    # The rest of retail's XEX header (title resource, version, LAN key) comes from tools/makexex.py.
    if ref:
        import makexex
    mode = ["/OPT:REF", "/OPT:ICF", "/STACK:0x100000,0x100000", "/DEBUG", "/PDBALTPATH:" + RETAIL_PDB, "/XEXCONFIG:" + makexex.config()] if ref else ["/NOENTRY", "/DLL", "/OPT:NOREF", "/OPT:NOICF"]
    for attempt in range(3):  # beside other links the one with debug information sometimes ends without a file; the reason is not known
        rc, txt = xdk.run("link", ["/nologo", "/LTCG", "/NODEFAULTLIB", "/FORCE:UNRESOLVED"] + mode + ["/IGNORE:4006,4088,4102,4197"] + extra + libs +
                          ["/OUT:%s.exe" % name, "/MAP:%s.map" % name, "@" + rsp], cwd=out, timeout=1800)
        if os.path.exists(os.path.join(out, name + ".pe")):
            break
        sys.stderr.write("link %s failed (attempt %d): %s\n" % (name, attempt + 1, txt[-400:]))
    if not os.path.exists(os.path.join(out, name + ".pe")):
        sys.stderr.write(txt)
        raise SystemExit("link failed")
    return pe.Image(os.path.join(out, name + ".pe")), open(os.path.join(out, name + ".map"), encoding="latin1").read()


def _link_plain(name, objs):
    out = os.path.join(ROOT, "build", "link")
    os.makedirs(out, exist_ok=True)
    os.makedirs(out, exist_ok=True)
    rsp = os.path.join(out, name + ".rsp")
    with open(rsp, "w") as f:
        f.write("\n".join('"%s"' % os.path.abspath(o) for o in objs))
    return _link(name, out, rsp, [])


def link_names(name):
    """The links of <name> that exist: dead code removed, plain, every function exported."""
    d = os.environ.get("LINKDIR") or os.path.join(ROOT, "build", "link")
    return [n for n in (name + "_ref", name + "_plain", name) if os.path.exists(os.path.join(d, n + ".pe"))]


def best_link(name, sym, rva, size):
    """(link name, image, va, size) of the link whose sym is closest to the retail function at rva."""
    import difflib
    from findcode import map_functions as mf
    d = os.environ.get("LINKDIR") or os.path.join(ROOT, "build", "link")
    b = ppcmask.mask_words(pe.Image(ORIG).read(rva, size)).rstrip(b"\0")
    b = [b[i:i + 4] for i in range(0, len(b) - 3, 4)]
    best = None
    for n in link_names(name):
        img = pe.Image(os.path.join(d, n + ".pe"))
        for va, sz, s in mf(open(os.path.join(d, n + ".map"), encoding="latin1").read(), img):
            if s == sym:
                a = ppcmask.mask_words(img.read(va, sz)).rstrip(b"\0")
                a = [a[i:i + 4] for i in range(0, len(a) - 3, 4)]
                same = sum(m.size for m in difflib.SequenceMatcher(None, a, b, False).get_matching_blocks())
                diff = max(len(a), len(b)) - same
                if best is None or diff < best[0]:
                    best = (diff, n, img, va, sz)
                break
    return best[1:] if best else None


def _link_ref(name, objs):
    """Link as retail was: from main, with unreferenced COMDATs removed (/OPT:REF). The sources are compiled
    with /Gy-, so only inline, template and compiler-generated functions go. This is the link that has to
    become retail; the other two only help to place functions while callers still differ."""
    out = os.path.join(ROOT, "build", "link")
    os.makedirs(out, exist_ok=True)
    rsp = os.path.join(out, name + ".rsp")
    with open(rsp, "w") as f:
        f.write("\n".join('"%s"' % os.path.abspath(o) for o in objs))
    # with the libraries the entry point is the C runtime's, as in retail; without them there is only main
    return _link(name, out, rsp, [] if os.environ.get("LINKLIBS", "all") else ["/ENTRY:main"], ref=True)


def link(name, objs, plain=None):
    """Link twice: the second link exports every function of the first, so LTCG cannot specialise a
    function for the few callers a partial link has (retail sees the whole program's callers)."""
    out = os.path.join(ROOT, "build", "link")
    os.makedirs(out, exist_ok=True)
    os.makedirs(out, exist_ok=True)
    rsp = os.path.join(out, name + ".rsp")
    with open(rsp, "w") as f:
        f.write("\n".join('"%s"' % os.path.abspath(o) for o in objs))
    img, mp = plain or _link(name, out, rsp, [])
    if os.environ.get("NOEXPORT"):
        return img, mp
    names = set()
    for line in mp.splitlines():  # defined functions only: unresolved (/FORCE) symbols have no object
        p = line.split()
        if len(p) >= 5 and p[3] == "f" and p[-1].lower().endswith(".obj") and not p[1].startswith("__"):
            names.add(p[1])
    # Functions retail lets LTCG specialise (single global instance, e.g. `this` folded to the
    # global's address) are left unexported: config/noexport.txt, one regular expression per line.
    nx = os.path.join(ROOT, "config", "noexport.txt")
    if os.path.exists(nx):
        import re
        pats = [re.compile(l.strip()) for l in open(nx) if l.strip() and not l.startswith("#")]
        names = [n for n in names if not any(p.search(n) for p in pats)]
    names = sorted(names)
    deff = os.path.join(out, name + ".def")
    with open(deff, "w") as f:
        f.write("EXPORTS\n" + "".join("    %s\n" % n for n in names))
    return _link(name, out, rsp, ["/DEF:" + deff])


_retail = None


def retail():
    """(raw text bytes, masked text bytes, base VA) for the retail image, masked per function."""
    global _retail
    if _retail:
        return _retail
    img = pe.Image(ORIG)
    text = img.section(".text")[0]
    base = img.image_base + text.rva
    raw = img.read(base, text.vsize)
    starts = sorted(set(a for a, n in img.functions() if base <= a < base + text.vsize))
    # Cut at .pdata starts, then mask each piece (masking state resets at blr inside a piece).
    cuts = [0] + [a - base for a in starts] + [len(raw) - len(raw) % 4]
    parts = []
    for i in range(len(cuts) - 1):
        if cuts[i + 1] > cuts[i]:
            parts.append(ppcmask.mask_words(raw[cuts[i]:cuts[i + 1]]))
    _retail = (raw, b"".join(parts), base)
    return _retail


_index = {}


def _build_index(hay):
    """Map every aligned 8-byte window of hay to its offsets (first 8 hits)."""
    idx = {}
    for i in range(0, len(hay) - 7, 4):
        k = hay[i:i + 8]
        l = idx.get(k)
        if l is None:
            idx[k] = [i]
        elif len(l) < 64:
            l.append(i)
    return idx


def find_all(hay, needle, limit=8):
    """Aligned offsets where needle occurs in hay (at most limit)."""
    if len(needle) < 8:
        hits, i = [], hay.find(needle)
        while i >= 0 and len(hits) < limit:
            if i % 4 == 0:
                hits.append(i)
            i = hay.find(needle, i + 4 - (i % 4) if i % 4 else i + 4)
        return hits
    idx = _index.get(id(hay))
    if idx is None:
        idx = _index[id(hay)] = _build_index(hay)
    cand = idx.get(needle[:8], ())
    if len(cand) >= 64:  # very common prologue: fall back to a scan
        hits, i = [], hay.find(needle)
        while i >= 0 and len(hits) < limit:
            if i % 4 == 0:
                hits.append(i)
            i = hay.find(needle, i + 4 - (i % 4) if i % 4 else i + 4)
        return hits
    return [i for i in cand if hay[i:i + len(needle)] == needle][:limit]


def _last_terminator(code):
    """Offset just past the last blr, bctr or unconditional b in code (0 if none)."""
    for i in range(len(code) - 4, -1, -4):
        w, = struct.unpack_from(">I", code, i)
        if w in (0x4E800020, 0x4E800420) or (w >> 26 == 18 and not (w & 1)):
            return i + 4
    return 0


def match(img, mp):
    raw, masked, base = retail()
    rows = []
    for va, n, name in map_functions(mp, img):
        code = img.read(va, n)
        while code.endswith(b"\0\0\0\0"):
            code = code[:-4]
        if not code:
            continue
        hits = find_all(raw, code)
        if not hits and not find_all(masked, ppcmask.mask_words(code), 1):
            cut = _last_terminator(code)  # leaf functions: the map size can include what follows them
            if 8 <= cut < len(code):
                code = code[:cut]
                hits = find_all(raw, code)
        if len(hits) == 1:
            rows.append(("EXACT", base + hits[0], len(code), name))
            continue
        mhits = find_all(masked, ppcmask.mask_words(code))
        if len(hits) > 1 or len(mhits) > 1:
            h = hits if len(hits) > 1 else mhits
            rows.append(("MULTI", base + h[0], len(code), name))
        elif len(mhits) == 1:
            rows.append(("MASKED", base + mhits[0], len(code), name))
        else:
            rows.append(("NONE", None, len(code), name))
    return rows


def _match_link(link_name):
    p = os.path.join(ROOT, "build", "link", link_name)
    return match(pe.Image(p + ".pe"), open(p + ".map", encoding="latin1").read())


def pin(names, best):
    """Functions whose retail address the class registration gives (config/pins.txt, tools/typeinfo.py):
    placed there when any link's code is the same."""
    pins = {}
    for name in ("pins.txt", "names.txt"):      # names.txt: corrections made by hand
        p = os.path.join(ROOT, "config", name)
        for l in open(p) if os.path.exists(p) else ():
            if l[0] == "#":
                continue
            va, sym = l.split(None, 1)
            sym = sym.strip()
            if va == "-":
                if sym in best:
                    best[sym] = ("NONE", None, best[sym][2], sym)
                continue
            pins[sym] = int(va, 16)
    raw, _, base = retail()
    placed = set()
    for link_name in names:
        b = os.path.join(ROOT, "build", "link", link_name)
        img = pe.Image(b + ".pe")
        for va, n, sym in map_functions(open(b + ".map", encoding="latin1").read(), img):
            at = pins.get(sym)
            if at is None or sym in placed:
                continue
            code = img.read(va, n)
            while code.endswith(b"\0\0\0\0"):
                code = code[:-4]
            cut = _last_terminator(code)  # leaf functions: the map size can include what follows them
            for c in (code, code[:cut] if 4 <= cut < len(code) else None):
                if not c:
                    continue
                theirs = raw[at - base:at - base + len(c)]
                if c == theirs or ppcmask.equal_relaxed(c, theirs):
                    best[sym] = ("EXACT" if c == theirs else "MASKED", at, len(c), sym)
                    placed.add(sym)
                    break
    for sym, at in pins.items():  # placed elsewhere by identical code: not this function
        if sym in best and sym not in placed and best[sym][0] in ("EXACT", "MASKED") and best[sym][1] != at:
            best[sym] = ("NONE", None, best[sym][2], sym)


RANK = {"EXACT": 0, "MASKED": 1, "MULTI": 2, "NONE": 3}


def main():
    """Match three links and keep the best result per function: one from main with dead code removed, as
    retail was linked (only when the objects include main), a plain one that keeps everything, and one
    that exports every function. Retail specialises some functions for their callers and keeps others
    generic (export-all closer)."""
    name, paths = sys.argv[1], sys.argv[2:]
    objs = collect(paths)
    # The first two links run at once (link.exe is single-threaded); the export list needs the plain map.
    import threading
    res = {}
    has_main = any(os.path.basename(o).lower() == "win_main.obj" for o in objs)
    def dead():
        res["ref"] = _link_ref(name + "_ref", objs)
    t = threading.Thread(target=dead)
    if has_main:
        t.start()
    res["plain"] = _link_plain(name + "_plain", objs)
    res["export"] = link(name, objs, res["plain"])
    if has_main:
        t.join()
    best = {}
    from multiprocessing import Pool
    names = [n for k, n in (("ref", name + "_ref"), ("plain", name + "_plain"), ("export", name)) if k in res]
    with Pool(len(names)) as pool:  # searching .text for each link's functions is CPU bound
        found = pool.map(_match_link, names)
    for rows in found:
        for row in rows:
            old = best.get(row[3])
            if old is None or RANK[row[0]] < RANK[old[0]]:
                best[row[3]] = row
    pin(names, best)
    rows = sorted(best.values(), key=lambda r: (RANK[r[0]], r[1] or 0, r[3]))
    os.makedirs(os.path.join(ROOT, "config"), exist_ok=True)
    with open(os.path.join(ROOT, "config", "match_%s.txt" % name), "w", newline="\n") as f:
        for st, va, n, sym in rows:
            f.write("%-6s %s %6d %s\n" % (st, "%08x" % va if va else "-       ", n, sym))
    # place what calls and vtables pin down (MULTI with one caller-given address, and so on)
    import xprop
    xprop.apply(name)
    rows = []
    for line in open(os.path.join(ROOT, "config", "match_%s.txt" % name)):
        p = line.split(None, 3)
        rows.append((p[0], p[1], int(p[2]), p[3]))
    tot = {}
    for st, va, n, sym in rows:
        c, b = tot.get(st, (0, 0))
        tot[st] = (c + 1, b + n)
    for st in ("EXACT", "MASKED", "MULTI", "NONE"):
        c, b = tot.get(st, (0, 0))
        print("%-6s %5d functions %8d bytes" % (st, c, b))


if __name__ == "__main__":
    main()
