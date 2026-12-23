"""Compare and search one function without a link: five to twenty-five trials a second instead of one in ten seconds.

The text before the function becomes a precompiled header, each trial compiles only the function without /GL, and
the result is compared with retail with addresses masked. Swapped operands and swapped registers mostly show
here as in the whole link, but not always: look with `show` first, and confirm every find in a link.

Usage: python tools/fastperm.py show    <src.cpp> <symbol prefix>... [-n lines]
       python tools/fastperm.py search  <src.cpp> '<start of the function>' '<symbol prefix>' [-r] [permute.py options]
       python tools/fastperm.py rewrite <src.cpp> '<start of the function>' '<symbol prefix>' [-r] [one|pairs|triples]
       python tools/fastperm.py link    <src.cpp> '<start of the function>' '<symbol prefix>' <companion.cpp,...> [permute.py options]
  show     compiles the file and prints what differs: "defs" by what defines each operand, "regs" with registers.
  search   tools/permute.py's random rewrites (-n trials, -j jobs, -k kinds) in this mode.
  rewrite  tries natural rewrites found by pattern: .x for [0], split declarations, a = a + b for a += b, swapped
           operands, ( p + i )-> for p[i]. Singly and combined.
  link     the same search on a small link in retail's model (from no entry, /OPT:REF), for differences that only
           whole-program code generation shows. About 0.2 to 1 trials a second. If the function is missing from
           the image, add a companion that refers to the file (src/framework/FileSystem.cpp pulls in much).
  -r       scores with registers. Without it copies are looked through and only the operands' definitions count,
           which hides the noise of calls whose clobbered registers are only known to the linker.
  In Git Bash set MSYS2_ARG_CONV_EXCL='*' because of the '?' symbols.

From Python: from fastperm import variants
  variants(src, start, prefix, [(name, (old, new)) or (name, [(old, new), ...]), ...], pairs=False, regs=False, show=0)
  prints every variant's score, best first; old=None puts text before the function (a helper, a stub class).

What helped so far: ent->bounds[0][2] for .z; val *= f; val *= c; for one product; v = idVec3( ... ) for v.Set( ... );
one local passed to an inline helper instead of a new one in each; an argument retail passes at no cost because it
still is in its register (vxSoundCache::EndLevelLoad( mapString )).
"""
import difflib, hashlib, itertools, os, random, re, shutil, struct, sys, threading
from concurrent.futures import ThreadPoolExecutor
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cc, pe, permute, ppcmask, xdk
import cmp  # sets the path to capstone
import capstone
from findcode import map_functions
from match import ORIG, ROOT

MD = capstone.Cs(capstone.CS_ARCH_PPC, capstone.CS_MODE_32 | capstone.CS_MODE_BIG_ENDIAN)
FLAGS = [x for x in cc.FLAGS if x != "/GL"]
HELPERS = ("template< class T > __forceinline T &PermRef( T &v ) { return v; }\n"
           "template< class T > __forceinline T PermVal( const T &v ) { return v; }\n")
STORES = ("st", "cmp", "fcmp", "mt", "b", "dcb", "sync", "tw")
DFORM = {15, 14, 24, 54} | set(range(32, 53))
_retail = pe.Image(ORIG)
COVERAGE = [l.split() for l in open(os.path.join(ROOT, "config", "coverage_all.txt")) if len(l.split()) > 3]


def lookup(prefix):
    """(address, size, symbol) of the first named retail function whose symbol starts so."""
    for q in COVERAGE:
        if q[3].startswith(prefix):
            return int(q[0], 16), int(q[1]), q[3]
    raise SystemExit("no function starts with " + prefix)


def text(w):
    l = list(MD.disasm(w, 0))
    return (l[0].mnemonic + " " + l[0].op_str).strip() if l else ".long " + w.hex()


def words(d):
    w = [d[i:i + 4] for i in range(0, len(d) - 3, 4)]
    while w and w[-1] == b"\0\0\0\0":
        w.pop()
    return w


def retail(va, size):
    return words(_retail.read(va, size))


def obj_function(path, sym):
    """The code words of a function in an ordinary (not /GL) object file, or None."""
    d = open(path, "rb").read()
    n, ps, ns = struct.unpack("<H", d[2:4])[0], *struct.unpack("<II", d[8:16])
    st, syms, i = ps + 18 * ns, [], 0
    while i < ns:
        o = ps + 18 * i
        nm = d[o:o + 8]
        nm = d[st + struct.unpack("<I", nm[4:])[0]:].split(b"\0", 1)[0] if nm[:4] == b"\0\0\0\0" else nm.rstrip(b"\0")
        v, s, t, c, a = struct.unpack("<IhHBB", d[o + 8:o + 18])
        syms.append((nm.decode("latin1"), v, s, t))
        i += 1 + a
    for nm, v, s, t in syms:
        if nm == sym and s > 0 and t == 0x20:
            h = struct.unpack("<8sIIIIIIHHI", d[20 + 40 * (s - 1):20 + 40 * s])
            ends = [w for _, w, q, u in syms if q == s and u == 0x20 and w > v]
            return words(d[h[4] + v:h[4] + (min(ends) if ends else h[3])])
    return None


def masked(w):
    v = struct.unpack(">I", w)[0]
    op = v >> 26
    return v & 0xFC000003 if op == 18 else v & 0xFFFF0003 if op == 16 else v & 0xFFFF0000 if op in DFORM else v


def regs(a, b, show=0):
    """Differences with registers; displacements of loads, stores and addi are masked."""
    x, y, k, out = [masked(w) for w in a], [masked(w) for w in b], 0, []
    for g, i, j, p, q in difflib.SequenceMatcher(None, x, y, False).get_opcodes():
        if g != "equal":
            k += max(j - i, q - p)
            for z in range(max(j - i, q - p)):
                if len(out) < show:
                    out.append("   %05x %-34s| %s" % (4 * (i + z), text(a[i + z]) if i + z < j else "", text(b[p + z]) if p + z < q else ""))
    return k, out


def signature(w):
    """Every instruction as its mnemonic and what defines each source; copies are looked through."""
    D, out = {}, []
    g = lambda r: D.get(r, r if r == "r1" else "P" + r)
    for i, x in enumerate(w):
        p = text(x).split(None, 1)
        m, a = p[0], [y.strip() for y in p[1].split(",")] if len(p) > 1 else []
        if m in ("mr", "fmr"):
            D[a[0]] = g(a[1])
            continue
        if m == "lis":
            D[a[0]] = "K"
            continue
        if m == "bl":
            out.append(("bl", i))
            for r in list(D):
                if r[0] == "r" and int(r[1:]) in range(3, 13) or r[0] == "f" and int(r[1:]) < 14:
                    D[r] = "C"
            D["r3"], D["f1"] = "Cr3", "Cf1"
            continue
        if m.startswith("b"):
            out.append((m, i))
            continue
        store, s = m.startswith(STORES), []
        for y in (a if store else a[1:]):
            z = re.match(r"(-?\w+)\((r\d+)\)$", y)
            if z:
                b = g(z[2]) if z[2] != "0" else "0"
                s.append("K" if b == "K" else "S" if z[2] == "r1" else z[1] + "(" + b[:14] + ")")
            elif re.match(r"[rf]\d+$", y):
                s.append(g(y)[:16])
            elif not re.match(r"cr\d", y):
                s.append(y)
        if m in ("addi", "ori") and s and s[0] == "K":
            D[a[0]] = "K"
            continue
        if m == "addi" and a[1] == "r1":
            D[a[0]] = "SA"
            continue
        if not store and a and re.match(r"[rf]\d+$", a[0]):
            D[a[0]] = "K" if s == ["K"] else m + (s[0] if m[0] == "l" else "")
        if m in ("mflr", "mtlr", "stwu", "li") or s == ["K"] or m in ("std", "ld", "stfd", "lfd") and "S" in s:
            continue
        out.append((m + " " + ",".join(s), i))
    return out


def defs(a, b, show=0):
    x, y = [q[0] for q in a], [q[0] for q in b]
    k, out = 0, []
    for g, i, j, p, q in difflib.SequenceMatcher(None, x, y, False).get_opcodes():
        if g != "equal":
            k += max(j - i, q - p)
            for z in range(max(j - i, q - p)):
                if len(out) < show:
                    out.append("   %05x %-44s| %s" % (4 * (b[p + z][1] if p + z < q else 0), x[i + z] if i + z < j else "", y[p + z] if p + z < q else ""))
    return k, out


class Fast(permute.Search):
    """permute.Search with the link replaced. The function may stand twice (#ifdef _XENON first): the first counts."""
    REGS = False

    def __init__(self, path, head, sym, va, comp=None, export=None):
        self.path, self.sym, self.va = path, sym, va
        raw = open(path, "rb").read().decode("latin1").replace("\r\n", "\n")
        if head not in raw:
            raise SystemExit("function start not found")
        i = raw.index(head)
        o = raw.index("{", i)
        e = raw.index("\n}", o) + 2
        self.pre, self.sig, self.body = raw[:i], raw[i:o], raw[i:e]
        self.tree = permute.Parser(permute.tokens(permute.resolve(raw[o:e]))).block()
        self.dir = os.path.join(ROOT, "build", "perm", "%s_%d" % (hashlib.md5(sym.encode()).hexdigest()[:8], os.getpid()))
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.local, self.count, self.lock, self.copies = threading.local(), 0, threading.Lock(), {}
        self.flags = FLAGS + (["/D__IDLIB__"] if "src/idLib" in path.replace("\\", "/") else []) + ["/I" + self.dir]
        here = os.path.dirname(os.path.abspath(path))
        full = lambda m: '%s"%s"' % (m[1], os.path.join(here, m[2]) if os.path.exists(os.path.join(here, m[2])) else m[2])
        pre = re.sub(r'(#\s*include\s*)"([^"]+)"', full, re.sub(r"#\s*pragma\s+hdrstop", "", self.pre))
        pre += "\n#endif\n" * max(0, len(re.findall(r"^\s*#\s*if", pre, re.M)) - len(re.findall(r"^\s*#\s*endif", pre, re.M)))
        open(self.dir + "/pre.h", "w", encoding="latin1", newline="\n").write(pre + "\n" + HELPERS)
        open(self.dir + "/yc.cpp", "w").write('#include "pre.h"\n')
        rc, t = xdk.run("cl", self.flags + ["/Ycpre.h", "/Fp" + self.dir + "/p.pch", "/Fo" + self.dir + "/yc.obj", self.dir + "/yc.cpp"], cwd=ROOT, timeout=300)
        if rc:
            raise SystemExit("header: " + "\n".join(l for l in t.split("\n") if "error" in l)[:900])
        self.theirs = retail(va, lookup(sym)[1])
        self.their_sig = signature(self.theirs)

    def compile(self, txt):
        if not hasattr(self.local, "n"):
            with self.lock:
                self.count += 1
                self.local.n = self.count
        p = "%s/v%d" % (self.dir, self.local.n)
        # a static function nothing calls would not be compiled
        txt = re.sub(r"^static (?=[^{;=]*\()", "", txt, count=1) if txt.startswith("static ") else txt
        open(p + ".cpp", "w", encoding="latin1", newline="\n").write('#include "pre.h"\n' + txt + "\n")
        rc, t = xdk.run("cl", self.flags + ["/Yupre.h", "/Fp" + self.dir + "/p.pch", "/Fo" + p + ".obj", p + ".cpp"], cwd=ROOT, timeout=120)
        if rc:
            self.error = "\n".join(l for l in t.split("\n") if "error" in l)[:400]
            return None
        return obj_function(p + ".obj", self.sym)

    def compare(self, w, show=0):
        return regs(w, self.theirs, show) if self.REGS else defs(signature(w), self.their_sig, show)

    def score(self, tree, objs=None, export=None):
        w = self.compile(self.sig + permute.show(tree, 0))
        return self.compare(w)[0] if w else None

    def close(self):
        shutil.rmtree(self.dir, ignore_errors=True)


class Linked(permute.Search):
    """The same search on a small link in retail's model."""

    def __init__(self, path, head, sym, va, comp, export=None):
        self.path, self.sym, self.va = path, sym, va
        raw = open(path, "rb").read().decode("latin1").replace("\r\n", "\n")
        i = raw.index(head)
        o = raw.index("{", i)
        e = raw.index("\n}\n", o) + 2
        self.pre, self.sig, self.post = raw[:i], raw[i:o], raw[e:]
        self.tree = permute.Parser(permute.tokens(permute.resolve(raw[o:e]))).block()
        self.dir = os.path.join(ROOT, "build", "perm", "%s_%dl" % (hashlib.md5(sym.encode()).hexdigest()[:8], os.getpid()))
        os.makedirs(self.dir, exist_ok=True)
        self.objs = [cc.obj_path(c) for c in comp]
        self.local, self.count, self.lock, self.copies = threading.local(), 0, threading.Lock(), {}
        self.theirs = retail(va, lookup(sym)[1])

    def score(self, tree, objs=None, export=None):
        if not hasattr(self.local, "d"):
            with self.lock:
                self.count += 1
                self.local.d = "%s/w%d" % (self.dir, self.count)
            os.makedirs(self.local.d, exist_ok=True)
        d, idl = self.local.d, "src/idLib" in self.path.replace("\\", "/")
        # beside the original, so that its includes work
        s = os.path.join(os.path.dirname(os.path.abspath(self.path)), "zz%d_%s_%s" % (os.getpid(), os.path.basename(d), os.path.basename(self.path)))
        try:
            open(s, "w", encoding="latin1", newline="\n").write(self.pre + permute.HELPERS + self.sig + permute.show(tree, 0).rstrip("\n") + self.post)
            rc, t = xdk.run("cl", cc.FLAGS + (["/D__IDLIB__"] if idl else []) + cc.pch_flags(self.path, idl) + ["/Fo" + d + "/a.obj", s], cwd=ROOT, timeout=300)
        finally:
            if os.path.exists(s):
                os.remove(s)
        if rc:
            self.error = "\n".join(l for l in t.split("\n") if "error" in l)[:600]
            return None
        open(d + "/t.rsp", "w").write("\n".join('"%s"' % o for o in [d + "/a.obj"] + self.objs))
        for e in ("pe", "exe", "map"):
            if os.path.exists(d + "/t." + e):
                os.remove(d + "/t." + e)
        xdk.run("link", ["/nologo", "/LTCG", "/NODEFAULTLIB", "/FORCE:UNRESOLVED", "/NOENTRY", "/DLL", "/OPT:REF", "/OPT:NOICF",
                         "/IGNORE:4006,4088,4102,4197", "/OUT:t.exe", "/MAP:t.map", "@" + d + "/t.rsp"], cwd=d, timeout=600)
        if not os.path.exists(d + "/t.pe"):
            self.error = "the link made no image"
            return None
        img = pe.Image(d + "/t.pe")
        for a, z, n in map_functions(open(d + "/t.map", encoding="latin1").read(), img):
            if n == self.sym:
                return regs(words(img.read(a, z)), self.theirs)[0]
        self.error = "the function is not in the image: add a companion that refers to the file"
        return None


def variants(path, head, prefix, V, pairs=False, regs=False, show=0, jobs=6, top=60):
    va, _, sym = lookup(prefix)
    s = Fast(path, head, sym, va)
    s.REGS = regs
    V = [(n, x if isinstance(x, list) else [x]) for n, x in V]
    todo = [("base", [])] + V + ([(a[0] + " + " + b[0], a[1] + b[1]) for a, b in itertools.combinations(V, 2)] if pairs else [])

    def one(v):
        t = s.body
        for a, b in v[1]:
            if a is None:
                t = b + t
            elif a not in t:
                return v[0], None, ["not found: " + a[:50].strip()]
            else:
                t = t.replace(a, b, 1)
        w = s.compile(t)
        return (v[0],) + ((s.compare(w, show)[0], len(w)), s.compare(w, show)[1]) if w else (v[0], None, [getattr(s, "error", "not compiled")])
    try:
        with ThreadPoolExecutor(jobs) as ex:
            r = list(ex.map(one, todo))
    finally:
        s.close()
    print("base", r[0][1], "retail words", len(s.theirs))
    print("\n".join(r[0][2]))
    best = r[0][1][0] if r[0][1] else 1 << 30
    for n, x, o in sorted(r[1:], key=lambda q: q[1] or (1 << 30, 0))[:top]:
        if not pairs or x and x[0] < best or " + " not in n:
            print("%-60s %s%s" % (n, x or "-", " <<" if x and x[0] < best else ""))
            if o and (x is None or x[0] < best):
                print("\n".join(o))


def rewrites(t):
    """(name, start, end, new text) of the natural rewrites that fit somewhere in a function."""
    C, st, ix = [], t.index("{"), {"x": "0", "y": "1", "z": "2"}
    def add(k, m, new):
        if m.start() > st:
            C.append((k + " " + " ".join(t[max(0, m.start() - 22):m.end() + 4].split()), m.start(), m.end(), new))
    for m in re.finditer(r"(?<=[\w\])])\.([xyz])\b(?!\()", t):
        add("index", m, "[" + ix[m[1]] + "]")
    for m in re.finditer(r"(?<=[\w\])])\[ ?([012]) ?\](?=\s*[-+*/;,)=<>])", t):
        add("member", m, "." + "xyz"[int(m[1])])
    for m in re.finditer(r"\n(\t+)((?:float|int|double|idVec[234]|idStr|bool|short|byte)) (\w+) = ", t):
        add("split", m, "\n%s%s %s;\n%s%s = " % (m[1], m[2], m[3], m[1], m[3]))
    for m in re.finditer(r"\n(\t+)([\w.\->\[\] ]+?) ([-+*])= ([^;\n]+);", t):
        add("assign", m, "\n%s%s = %s %s ( %s );" % (m[1], m[2], m[2], m[3], m[4]))
    for m in re.finditer(r"\n(\t+)([\w.\->\[\] ]+?) = \2 ([-+*]) ([^;\n]+);", t):
        add("compound", m, "\n%s%s %s= %s;" % (m[1], m[2], m[3], m[4]))
    for m in re.finditer(r"(?<=[(,=+] )([\w.]+(?:\[ ?\w+ ?\])?(?:->\w+|\.\w+)*) ([*+]) ([\w.]+(?:\[ ?\w+ ?\])?(?:->\w+|\.\w+)*)(?= ?[;),+<>])", t):
        add("swap", m, "%s %s %s" % (m[3], m[2], m[1]))
    for m in re.finditer(r"(\w+)\[ ?(i|j|k) ?\]\.", t):
        add("pointer", m, "( %s + %s )->" % (m[1], m[2]))
    return C


def rewrite(path, head, prefix, mode="pairs", limit=1500, jobs=8, top=30):
    va, _, sym = lookup(prefix)
    s = Fast(path, head, sym, va)
    C, ok = rewrites(s.body), lambda z: all(a[2] <= b[1] for a, b in zip(sorted(z, key=lambda c: c[1]), sorted(z, key=lambda c: c[1])[1:]))
    sets = [()] + [(c,) for c in C]
    for n in {"one": (), "pairs": (2,), "triples": (2, 3)}[mode]:
        sets += [z for z in itertools.combinations(C, n) if ok(z)]
    if len(sets) > limit:
        random.seed(1)
        sets = sets[:1 + len(C)] + random.sample(sets[1 + len(C):], limit)

    def one(z):
        t = s.body
        for c in sorted(z, key=lambda c: -c[1]):
            t = t[:c[1]] + c[3] + t[c[2]:]
        w = s.compile(t)
        return z, s.compare(w)[0] if w else None
    try:
        with ThreadPoolExecutor(jobs) as ex:
            r = list(ex.map(one, sets))
    finally:
        s.close()
    base = r[0][1]
    got = {z: k for z, k in r if k is not None}
    print("base %s, %d rewrites, %d runs" % (base, len(C), len(sets)))
    # a combination counts only if it beats each of its parts
    good = [(k, len(z), z) for z, k in got.items() if z and k < base and not any(got.get(tuple(q for q in z if q is not c), base) <= k for c in z)]
    for k, _, z in sorted(good, key=lambda x: x[:2])[:top]:
        print("  %4d  %s" % (k, " && ".join(c[0] for c in z)))


def main():
    a = sys.argv[1:]
    if len(a) < 3 or a[0] not in ("show", "search", "rewrite", "link"):
        raise SystemExit(__doc__)
    Fast.REGS = "-r" in a
    a = [x for x in a if x != "-r"]
    if a[0] == "show":
        n = 30
        if "-n" in a:
            i = a.index("-n")
            n = int(a[i + 1])
            del a[i:i + 2]
        o = os.path.join(ROOT, "build", "perm", "show%d.obj" % os.getpid())
        os.makedirs(os.path.dirname(o), exist_ok=True)
        rc, t = xdk.run("cl", FLAGS + (["/D__IDLIB__"] if "src/idLib" in a[1].replace("\\", "/") else []) + ["/Fo" + o, os.path.abspath(a[1])], cwd=ROOT, timeout=300)
        if rc:
            raise SystemExit("\n".join(l for l in t.split("\n") if "error" in l)[:1500])
        for p in a[2:]:
            va, size, sym = lookup(p)
            w = obj_function(o, sym)
            if not w:
                print("%s: not in the object (static or inline?)" % sym)
                continue
            b = retail(va, size)
            k, x = defs(signature(w), signature(b), n)
            r, y = regs(w, b, n)
            print("%s %08x: ours %d words, retail %d; defs %d, regs %d" % (sym, va, len(w), len(b), k, r))
            print("\n".join(["  defs"] + x + ["  regs"] + y))
        os.remove(o)
        return
    va, _, sym = lookup(a[3])
    if a[0] == "rewrite":
        return rewrite(a[1], a[2], a[3], *a[4:5])
    linked = a[0] == "link"
    permute.Search = Linked if linked else Fast
    sys.argv = ["permute.py", a[1], a[2], sym, "%08x" % va, "-c", a[4] if linked else "-"] + a[5 if linked else 4:]
    permute.main()


if __name__ == "__main__":
    main()
