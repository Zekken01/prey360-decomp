"""Compile Prey source files for Xenon with the retail flags.

Usage: python tools/cc.py <src/...cpp> [...]   -> build/obj/<path>.obj
Exit status 1 if any file fails. Extra cl flags: $CCFLAGS.
"""
import hashlib, os, re, sys, threading
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xdk

# Prey SDK 2005 Release|Win32 settings (match retail idStr exactly), plus Xenon defines.
# WIN32 is defined by both PC project files (engine and game); Venom kept it.
# No /EHsc: Venom built everything without C++ unwind semantics. With /EHsc, constructors,
# destructors and functions with idStr locals get unwind frames (a frame pointer in r31) that
# retail does not have. try/catch still compiles (warning C4530).
# /Gy-: ordinary functions are not packaged as COMDATs, so /OPT:REF keeps those nothing calls (retail has some
# 2,000) and drops only unused inline, template and generated ones. LTCG inlines by the callers that remain.
FLAGS = ["/nologo", "/c", "/GL", "/O2", "/Ob2", "/Oi", "/Ot", "/GF", "/GS-", "/Gy-", "/GR", "/wd4530",
         "/W3", "/DWIN32", "/D_XBOX", "/D_XENON", "/DNDEBUG", "/D__DOOM__", "/DHUMANHEAD", "/D_DOTNET_2005",
         "/I" + os.path.join(xdk.ROOT, "build", "xdksamples")]
OBJ_DIR = os.environ.get("OBJDIR", "obj")


def obj_path(src):
    rel = os.path.relpath(os.path.abspath(src), os.path.join(xdk.ROOT, "src"))
    if rel.startswith(".."):  # build/xdksamples (tools/xdksamples.py)
        rel = os.path.relpath(os.path.abspath(src), os.path.join(xdk.ROOT, "build"))
    return os.path.join(xdk.ROOT, "build", OBJ_DIR, os.path.splitext(rel)[0] + ".obj")


# The Prey SDK projects compile with /Yu and no header name: everything up to `#pragma hdrstop` comes from the
# project's precompiled header, made from precompiled.cpp. It shows in the code: without it this compiler lays
# out uninitialised globals by a hash of their names, with it in reverse order of declaration, as in retail.
PCH_DIR = os.path.join(xdk.ROOT, "build", "pch")
PCH_HEAD = os.path.join(xdk.ROOT, "src", "idLib", "precompiled.h")
_pch_lock = threading.Lock()


def _headers(path, seen):
    """The header and all the project headers it includes, in order."""
    path = os.path.normcase(os.path.abspath(path))
    if path in seen or not os.path.exists(path):
        return
    text = open(path, "rb").read()
    seen[path] = text
    for m in re.finditer(rb'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', text, re.M):
        name = m[1].decode("latin1")
        for d in (os.path.dirname(path), os.path.dirname(PCH_HEAD)):
            if os.path.exists(os.path.join(d, name)):
                _headers(os.path.join(d, name), seen)
                break


def pch_flags(src, idlib, extra=()):
    """The flags that make `src` use its project's precompiled header; builds the header when needed.
    The file name holds a hash of flags and header texts, so working copies and test runs do not disturb each other."""
    if os.environ.get("NOPCH") or "/GL" not in FLAGS:
        return []
    head = re.split(rb"^[ \t]*#[ \t]*pragma[ \t]+hdrstop", open(src, "rb").read(), maxsplit=1, flags=re.M)
    if len(head) < 2:
        return []
    # /Yu skips whatever stands before the pragma. A file with more than the common header there uses a precompiled header of its own, made
    # from that text: gamesys/TypeInfo.cpp redefines `private` (2005game.vcproj gives it game2.pch), three sound files need <vector> first.
    # Retail shows it: such a file has no copy of METERS_TO_DOOM (sound.h) and of the C++ library's "bad allocation", as one without has
    left = re.sub(rb"/\*.*?\*/|//[^\n]*", b"", head[0], flags=re.S).replace(b"\r", b"")
    left = re.sub(rb'"[^"\n]*precompiled\.h"', lambda m: b'"' + PCH_HEAD.encode() + b'"', left)
    # Image_init.cpp has tr_local.h there as well: such a header is named by its full path, since the text is compiled in another folder
    near = os.path.dirname(os.path.abspath(src)); own = []

    def full(m):
        p = os.path.join(near, m[2].decode("latin1"))
        if not os.path.isabs(m[2].decode("latin1")) and os.path.exists(p):
            own.append(p); return m[1] + b'"' + p.replace(os.sep, "/").encode("latin1") + b'"'
        return m[0]
    left = re.sub(rb'(#[ \t]*include[ \t]*)"([^"\n]+)"', full, left)
    common = not re.sub(rb'[ \t]*#[ \t]*include[ \t]*"[^"\n]*precompiled\.h"', b"", left).strip()
    text = '#include "%s"\n' % PCH_HEAD if common else left.decode("latin1").strip() + "\n"
    flags = FLAGS + (["/D__IDLIB__"] if idlib else []) + [x for x in extra if x.startswith("/D")]
    with _pch_lock:
        seen = {}
        _headers(PCH_HEAD, seen)
        for p in own:
            _headers(p, seen)
        h = hashlib.md5(" ".join(flags).encode())
        for k in sorted(seen):
            h.update(seen[k])
        if not common:
            h.update(text.encode("latin1"))
        name = ("idlib_" if idlib else "game_" if common else "own_") + h.hexdigest()[:16]
        pch = os.path.join(PCH_DIR, name + ".pch")
        if not os.path.exists(pch):
            os.makedirs(PCH_DIR, exist_ok=True)
            tmp = os.path.join(PCH_DIR, "%s_%d" % (name, os.getpid()))
            open(tmp + ".cpp", "w").write(text + "#pragma hdrstop\n")
            rc, out = xdk.run("cl", flags + ["/Yc", "/Fp" + tmp + ".pch", "/Fo" + tmp + ".obj", tmp + ".cpp"], cwd=xdk.ROOT, timeout=300)
            if rc:
                raise SystemExit("precompiled header:\n" + out)
            try:
                os.replace(tmp + ".pch", pch)
            except OSError:  # another process was faster
                pass
            for e in (".cpp", ".obj", ".pch"):
                if os.path.exists(tmp + e):
                    os.remove(tmp + e)
    return ["/Yu", "/Fp" + pch]


def compile(src, extra=()):
    obj = obj_path(src)
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    defs = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(src) else []
    more = list(extra) + os.environ.get("CCFLAGS", "").split()
    args = FLAGS + defs + more + pch_flags(src, bool(defs), more) + ["/Fo" + obj, os.path.abspath(src)]
    if os.path.exists(obj):  # working copies may share objects by hard link: replace, never write through
        os.remove(obj)
    rc, out = xdk.run("cl", args, cwd=xdk.ROOT, timeout=300)
    return rc == 0, out


if __name__ == "__main__":
    from concurrent.futures import ThreadPoolExecutor
    jobs = int(os.environ.get("JOBS", str(max(1, (os.cpu_count() or 2) - 1))))
    files = [f.strip() for f in sys.argv[1:] if f.strip()]  # a CRLF list file leaves a \r on each name
    missing = [f for f in files if not os.path.isfile(f)]
    if missing:
        raise SystemExit("no such source: " + ", ".join(map(repr, missing[:10])))
    with ThreadPoolExecutor(jobs) as pool:
        results = list(pool.map(compile, files))
    bad = 0
    for f, (ok, out) in zip(files, results):
        lines = [l for l in out.splitlines() if l.strip() and l.strip() != os.path.basename(f)]
        errs = [l for l in lines if " error " in l or "fatal error" in l]
        print("%s %s" % ("OK  " if ok else "FAIL", f))
        for l in (errs or ([] if ok else lines))[:int(os.environ.get("CCERRS", "8"))]:
            print("     " + l)
        bad += not ok
    sys.exit(1 if bad else 0)
