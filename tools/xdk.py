"""Run an Xbox 360 XDK tool (cl, link, dumpbin, lib, ...) with a timeout.

The XDK's VC80-runtime tools show a modal R6034 dialog and never exit when
their CRT manifest is missing, so every call is killed after a timeout.

XDK location: $PREY360_XDK, else ../xdk2732/xdk/XDK next to the repo.

Usage: python tools/xdk.py <tool> [args...]
"""
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
XDK = os.environ.get("PREY360_XDK") or os.path.join(os.path.dirname(ROOT), "xdk2732", "xdk", "XDK")
BIN = os.path.join(XDK, "bin", "win32")

CRT_MANIFEST = """<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
 <dependency><dependentAssembly>
  <assemblyIdentity type="win32" name="Microsoft.VC80.CRT" version="8.0.50608.0" processorArchitecture="x86" publicKeyToken="1fc8b3b9a1e18e3b"/>
 </dependentAssembly></dependency>
</assembly>
"""
NEEDS_MANIFEST = ("link", "dumpbin", "lib", "editbin", "imagexex")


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
    e["INCLUDE"] = os.pathsep.join([os.path.join(XDK, "include", "xbox"), os.path.join(XDK, "include", "win32")])
    e["LIB"] = os.path.join(XDK, "lib", "xbox")
    e["PATH"] = BIN + os.pathsep + e.get("PATH", "")
    return e


def run(tool, args, cwd=None, timeout=120, check=False):
    """Run a tool; returns (returncode, combined output). returncode None = timed out and killed."""
    ensure_manifests()
    exe = os.path.join(BIN, tool if tool.endswith(".exe") else tool + ".exe")
    try:
        p = subprocess.run([exe] + list(args), cwd=cwd, env=env(), stdin=subprocess.DEVNULL,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=timeout,
                           creationflags=getattr(subprocess, 'BELOW_NORMAL_PRIORITY_CLASS', 0))  # leave the PC usable
    except subprocess.TimeoutExpired as ex:
        out = (ex.output or b"").decode("mbcs", "replace")
        if check:
            raise RuntimeError("%s timed out (dialog?)\n%s" % (tool, out))
        return None, out
    out = p.stdout.decode("mbcs", "replace")
    if check and p.returncode != 0:
        raise RuntimeError("%s failed (%d)\n%s" % (tool, p.returncode, out))
    return p.returncode, out


if __name__ == "__main__":
    rc, out = run(sys.argv[1], sys.argv[2:], cwd=os.getcwd())
    sys.stdout.write(out)
    sys.exit(1 if rc is None else rc)
