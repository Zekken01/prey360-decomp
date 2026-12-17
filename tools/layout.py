"""Print MSVC's class layout and vtable for a class, compiled from a source file with the
Xenon flags (/d1reportSingleClassLayout).

Usage: python tools/layout.py <src.cpp> <class> [--vtable-only]
"""
import os, sys, re
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import xdk, cc


def layout(src, cls):
    defs = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(src) else []
    game = ["/D_D3SDK", "/DGAME_DLL"] if re.search(r"[\\/](game|Prey)[\\/]", os.path.abspath(src)) else []
    obj = os.path.join(xdk.ROOT, "build", "layout.obj")
    rc, out = xdk.run("cl", [f for f in cc.FLAGS if f != "/GL"] + defs + game +
                      ["/d1reportSingleClassLayout" + cls, "/Fo" + obj, os.path.abspath(src)], cwd=xdk.ROOT, timeout=600)
    lines = out.splitlines()
    res, keep = [], False
    for l in lines:
        if re.match(r"^(class|struct) %s\b" % re.escape(cls), l) or l.startswith(cls + "::$vftable@"):
            keep = True
        elif keep and (re.match(r"^(class|struct) ", l) and not l.startswith("class " + cls)):
            keep = False
        if keep:
            res.append(l)
    return res


if __name__ == "__main__":
    out = layout(sys.argv[1], sys.argv[2])
    if "--vtable-only" in sys.argv:
        on = False
        for l in out:
            if "$vftable@" in l:
                on = True
            elif on and re.match(r"^\s*\d+\s*\| &", l):
                print(l)
    else:
        print("\n".join(out))
