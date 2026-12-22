"""Compile Prey source files for Xenon with the retail flags.

Usage: python tools/cc.py <src/...cpp> [...]   -> build/obj/<path>.obj
Exit status 1 if any file fails. Extra cl flags: $CCFLAGS.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xdk

# Prey SDK 2005 Release|Win32 settings (match retail idStr exactly), plus Xenon defines.
# WIN32 is defined by both PC project files (engine and game); Venom kept it.
# No /EHsc: Venom built everything without C++ unwind semantics. With /EHsc, constructors,
# destructors and functions with idStr locals get unwind frames (a frame pointer in r31) that
# retail does not have. try/catch still compiles (warning C4530).
FLAGS = ["/nologo", "/c", "/GL", "/O2", "/Ob2", "/Oi", "/Ot", "/GF", "/GS-", "/Gy", "/GR", "/wd4530",
         "/W3", "/DWIN32", "/D_XBOX", "/D_XENON", "/DNDEBUG", "/D__DOOM__", "/DHUMANHEAD", "/D_DOTNET_2005",
         "/I" + os.path.join(xdk.ROOT, "build", "xdksamples")]


def obj_path(src):
    rel = os.path.relpath(os.path.abspath(src), os.path.join(xdk.ROOT, "src"))
    if rel.startswith(".."):  # build/xdksamples (tools/xdksamples.py)
        rel = os.path.relpath(os.path.abspath(src), os.path.join(xdk.ROOT, "build"))
    return os.path.join(xdk.ROOT, "build", "obj", os.path.splitext(rel)[0] + ".obj")


def compile(src, extra=()):
    obj = obj_path(src)
    os.makedirs(os.path.dirname(obj), exist_ok=True)
    defs = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(src) else []
    args = FLAGS + defs + list(extra) + os.environ.get("CCFLAGS", "").split() + ["/Fo" + obj, os.path.abspath(src)]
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
