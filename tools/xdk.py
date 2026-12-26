"""Run an Xbox 360 XDK tool (cl, link, dumpbin, lib, ...) with a timeout.

The XDK's VC80-runtime tools show a modal R6034 dialog and never exit when
their CRT manifest is missing, so every call is killed after a timeout.

XDK location: $PREY360_XDK, else ../xdk2732/xdk/XDK next to the repo.

On Linux the tools run in wibo ($WIBO, else ../wibo next to the repo; https://github.com/decompals/wibo), and paths are translated.
imagexex.exe does not run there: a stub that exits with 0 has to stand in for it, since link.exe deletes its output when
that step fails. The .pe and .map are the same as on Windows; the .exe (the XEX) is not written.

Usage: python tools/xdk.py <tool> [args...]
"""
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
XDK = os.environ.get("PREY360_XDK") or os.path.join(os.path.dirname(ROOT), "xdk2732", "xdk", "XDK")
BIN = os.path.join(XDK, "bin", "win32")

CODEPAGE = "mbcs" if os.name == "nt" else "latin1"

CRT_MANIFEST = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
 <dependency><dependentAssembly>
  <assemblyIdentity type="win32" name="Microsoft.VC80.CRT" version="8.0.50608.0" processorArchitecture="x86" publicKeyToken="1fc8b3b9a1e18e3b"/>
 </dependentAssembly></dependency>
</assembly>
"""
NEEDS_MANIFEST = ("link", "dumpbin", "lib", "editbin", "imagexex")


WIBO = None if os.name == "nt" else os.environ.get("WIBO") or os.path.join(os.path.dirname(ROOT), "wibo")
TOP = os.path.dirname(ROOT)


def dos(text):
    """Every absolute path below the folder of the repo, as wibo shows it to the program: Z:\\home\\..."""
    return re.sub(re.escape(TOP) + r'[^"\n;]*', lambda m: "Z:" + m[0].replace("/", "\\"), text)


def ensure_manifests():
    """Write CRT manifests next to the tools that lack one (installer normally registers the CRT)."""
    for name in NEEDS_MANIFEST:
        exe = os.path.join(BIN, name + ".exe")
        man = exe + ".manifest"
        if os.path.exists(exe) and not os.path.exists(man):
            with open(man, "w", encoding="utf-8") as f:
                f.write(CRT_MANIFEST)
            os.utime(exe)  # Windows caches the manifest lookup by file time


def env():
    e = dict(os.environ)
    if WIBO:
        e["INCLUDE"] = ";".join(dos(os.path.join(XDK, "include", x)) for x in ("xbox", "win32"))
        e["LIB"] = dos(os.path.join(XDK, "lib", "xbox"))
        return e
    e["INCLUDE"] = os.pathsep.join([os.path.join(XDK, "include", "xbox"), os.path.join(XDK, "include", "win32")])
    e["LIB"] = os.path.join(XDK, "lib", "xbox")
    e["PATH"] = BIN + os.pathsep + e.get("PATH", "")
    return e


def run(tool, args, cwd=None, timeout=120, check=False):
    """Run a tool; returns (returncode, combined output). returncode None = timed out and killed."""
    if tool == "link" and os.name == "nt":
        import remote
        with remote.Slot("/DEBUG" in args) as slot:  # waits until this machine or the second one has room
            return remote.link(list(args), cwd or os.getcwd(), slot) or start(tool, args, cwd, timeout, check)
    return start(tool, args, cwd, timeout, check)


def start(tool, args, cwd, timeout, check):
    exe = os.path.join(BIN, tool if tool.endswith(".exe") else tool + ".exe")
    command = [exe] + list(args)
    if WIBO:
        for a in args:
            if a.startswith("@"):  # a response file: the object files' paths
                f = os.path.join(cwd or ".", a[1:])
                text = open(f).read()
                if dos(text) != text:
                    open(f, "w").write(dos(text))
        command = ["nice", "-n", "10", WIBO, exe] + [dos(a) for a in args]
    else:
        ensure_manifests()
    try:
        p = subprocess.run(command, cwd=cwd, env=env(), stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout,
                           creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))  # leave the PC usable
    except subprocess.TimeoutExpired as ex:
        out = (ex.output or b"").decode(CODEPAGE, "replace")
        if check:
            raise RuntimeError("%s timed out (dialog?)\n%s" % (tool, out))
        return None, out
    out = p.stdout.decode(CODEPAGE, "replace")
    if check and p.returncode != 0:
        raise RuntimeError("%s failed (%d)\n%s" % (tool, p.returncode, out))
    return p.returncode, out


if __name__ == "__main__":
    rc, out = run(sys.argv[1], sys.argv[2:], cwd=os.getcwd())
    sys.stdout.write(out)
    sys.exit(1 if rc is None else rc)
