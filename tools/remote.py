"""Links on a second machine: compile here, link there.

A Linux machine with wibo (https://github.com/decompals/wibo) runs the XDK's link.exe with the same result as Windows. The folder
prey360 in the home directory there holds wibo, xdk2732/xdk/XDK (bin/win32, lib/xbox) and, for imagexex.exe, a stub that exits
with 0 (the real one needs the registry; link.exe deletes its output if that step fails). The .pe and .map come back, no .exe.

xdk.run() calls link() here for every link that does not write debug information, if the file ../prey360-remote/host next to the
repo names the machine (user@address, a key without password) and one of the slots is free (../prey360-remote/slots, default 6).
All working copies and processes share the slots. If anything goes wrong the link runs here.
"""
import hashlib, io, os, re, subprocess, tarfile, threading, time
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DIR = os.path.join(os.path.dirname(ROOT), "prey360-remote")
_have = set(); _lock = threading.Lock()


def _read(name, default=None):
    try: return open(os.path.join(DIR, name)).read().strip()
    except OSError: return default


def host():
    return None if os.name != "nt" or os.environ.get("NOREMOTE") else _read("host")


class Slot:
    """One of the shared slots, held as a locked byte of a file; None if all are taken."""
    def __enter__(self):
        import msvcrt
        for k in range(int(_read("slots", "6"))):
            f = open(os.path.join(DIR, "slot%d" % k), "a+b")
            try:
                f.seek(0); msvcrt.locking(f.fileno(), msvcrt.LK_NBLCK, 1); self.f = f; return self
            except OSError: f.close()
        self.f = None; return None

    def __exit__(self, *a):
        if self.f: self.f.close()


def _ssh(command, data=b"", timeout=1800):
    p = subprocess.run(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=5", host(), command], input=data, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, timeout=timeout, creationflags=getattr(subprocess, "BELOW_NORMAL_PRIORITY_CLASS", 0))
    if p.returncode: raise OSError("ssh: " + p.stderr.decode("latin1")[-300:])
    return p.stdout


def _tar(files):
    b = io.BytesIO()
    with tarfile.open(fileobj=b, mode="w") as t:
        for name, data in files:
            i = tarfile.TarInfo(name); i.size = len(data); i.mode = 0o644; t.addfile(i, io.BytesIO(data))
    return b.getvalue()


def link(args, cwd):
    """(return code, output) as xdk.run gives them, or None: no machine, no free slot, or it failed there"""
    if not host() or "/DEBUG" in args: return None
    with Slot() as s:
        if not s: return None
        try: return _link(args, cwd)
        except (OSError, subprocess.SubprocessError, tarfile.TarError) as e:
            print("remote link failed, linking here:", str(e)[:200], flush=True); return None


def _link(args, cwd):
    job = "j%d_%d_%d" % (os.getpid(), threading.get_ident(), int(time.time() * 1000)); A = []; objs = {}; files = []
    home = _have_home(); pch = set()
    dos = lambda p: "Z:" + (home + "/prey360/" + p).replace("/", "\\")
    def place(path):
        b = open(os.path.join(cwd, path), "rb").read(); n = "%s/%s" % (hashlib.md5(b).hexdigest(), os.path.basename(path)); objs[n] = b
        # the code in the precompiled header stays there: the object names the file by its full path
        pch.update(m.decode("latin1").lower() for m in re.findall(rb"[A-Za-z]:\\[^\0\"]{3,200}?\.pch", b))
        return dos("objs/" + n)
    out = "t"
    for a in args:
        if a.startswith("@"):
            L = [place(l.strip().strip('"')) if l.strip().strip('"').lower().endswith(".obj") else l.strip() for l in open(os.path.join(cwd, a[1:])) if l.strip()]
            files.append(("t.rsp", "\n".join('"%s"' % l if l.startswith("Z:") else l for l in L).encode("latin1"))); a = "@t.rsp"
        elif a.upper().startswith("/LIBPATH:"): a = "/LIBPATH:" + dos("xdk2732/xdk/XDK/lib/xbox")
        elif a.upper().startswith("/OUT:"): out = os.path.splitext(a[5:])[0]; a = "/OUT:t.exe"
        elif a.upper().startswith("/MAP:"): a = "/MAP:t.map"
        elif a.lower().endswith(".obj") and not a.startswith("/"): a = place(a)
        A.append(a)
    new = [n for n in objs if n not in _have]
    if new:
        there = set(_ssh("mkdir -p prey360/objs; cd prey360/objs; ls -d */* 2>/dev/null; true").decode("latin1").split("\n"))
        need = [n for n in new if n not in there]
        if need:
            _ssh("mkdir -p prey360/up/%s && cd prey360/up/%s && tar xf - && for d in *; do mkdir -p ../../objs/$d; mv -f $d/* ../../objs/$d/; done; rm -rf ../%s"
                 % (job, job, job), _tar([(n, objs[n]) for n in need]))
        with _lock: _have.update(objs)
    for p in sorted(pch):   # wibo takes f:\\x for the relative path f:/x, which leads through a link in the job's folder to prey360/drives/f:
        n = p.replace("\\", "/")
        if n not in _have:
            if not _ssh("cd prey360/drives 2>/dev/null && ls '%s' 2>/dev/null; true" % n):
                _ssh("mkdir -p prey360/up/%s prey360/drives && cd prey360/up/%s && tar xf - && mkdir -p '../../drives/%s' && mv -f '%s' '../../drives/%s'; rm -rf ../%s"
                     % (job, job, os.path.dirname(n), os.path.basename(n), n, job), _tar([(os.path.basename(n), open(p, "rb").read())]))
            with _lock: _have.add(n)
    q = lambda a: "'" + a.replace("'", "'\\''") + "'"
    r = _ssh("mkdir -p prey360/jobs/%s && cd prey360/jobs/%s && tar xf - && ln -s ../../drives/* . && nice -n 5 ~/prey360/wibo ~/prey360/xdk2732/xdk/XDK/bin/win32/link.exe %s > t.txt 2>&1 < /dev/null; "
             "echo $? > t.rc; tar cf - t.rc t.txt $(ls t.pe t.map 2>/dev/null); cd ..; rm -rf %s" % (job, job, " ".join(q(a) for a in A), job), _tar(files))
    with tarfile.open(fileobj=io.BytesIO(r)) as t: R = {m.name: t.extractfile(m).read() for m in t.getmembers()}
    if "t.pe" not in R or "t.map" not in R: raise OSError(R["t.txt"].decode("latin1")[-300:])
    for e in ("pe", "map"): open(os.path.join(cwd, out + "." + e), "wb").write(R["t." + e])
    return int(R["t.rc"]), R["t.txt"].decode("latin1")


def _have_home(cache={}):
    if "h" not in cache: cache["h"] = _ssh("echo $HOME").decode().strip()
    return cache["h"]
