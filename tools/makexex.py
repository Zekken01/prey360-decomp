"""Retail's XEX settings beyond what the linker writes by itself: the title's SPA resource "545407E0" (title name,
achievements, strings), version 0.0.0.3 and the LAN key (config/xex.xml).

tools/match.py hands config() to the retail-like link as /XEXCONFIG, so build/link/all_ref.exe is the runnable XEX.
Without the resource Xenia crashes when Last Call loads. The resource is game data and is not in the repository: it is
copied from orig/default.pe, where retail's image holds it at 0x84130000 (0x3B709 bytes), into build/xex/.

Usage, to pack another image:  python tools/makexex.py image.pe out.xex
"""
import os, sys
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(ROOT, 'tools'))
import xdk

BASE, RES, SIZE = 0x82000000, 0x84130000, 0x3B709


def config():
    """writes build/xex/545407E0.spa and build/xex/xex.xml and returns the path of the latter"""
    d = os.path.join(ROOT, 'build', 'xex'); os.makedirs(d, exist_ok=True)
    raw = open(os.path.join(ROOT, 'orig', 'default.pe'), 'rb').read()
    spa = raw[RES - BASE:RES - BASE + SIZE]
    if spa[:4] != b'XDBF': raise SystemExit('orig/default.pe has no SPA resource at 0x%X' % RES)
    spa_path = os.path.join(d, '545407E0.spa'); open(spa_path, 'wb').write(spa)
    cfg = open(os.path.join(ROOT, 'config', 'xex.xml')).read().replace('@SPA@', spa_path.replace('/', '\\'))
    cfg_path = os.path.join(d, 'xex.xml'); open(cfg_path, 'w').write(cfg)
    return cfg_path


def main():
    if len(sys.argv) != 3: raise SystemExit(__doc__)
    src, out = sys.argv[1], sys.argv[2]
    cfg_path = config()
    rc, text = xdk.run('imagexex', ['/IN:' + os.path.abspath(src), '/OUT:' + os.path.abspath(out), '/CONFIG:' + cfg_path], cwd=ROOT)
    if rc or 'error' in text.lower(): raise SystemExit(text)
    print(out)


if __name__ == '__main__':
    main()
