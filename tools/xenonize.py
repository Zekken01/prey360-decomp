"""Duplicate one function into an #ifdef _XENON / #else / #endif pair, with the
OpenGL calls Venom replaced rewritten to the vxRenderDevice equivalents.

usage: python tools/xenonize.py FILE "start of the function's first line" [--dry]

Only the calls in the table below are rewritten; anything else stays as it is and is
listed at the end so it can be ported by hand. The original version is kept after
#else, unchanged.
"""
import re
import sys

GEN = {"S": 0, "T": 1, "R": 2, "Q": 3}
CMP = {"NEVER": "NEVER", "LESS": "LESS", "EQUAL": "EQUAL", "LEQUAL": "LESSEQUAL",
       "GREATER": "GREATER", "NOTEQUAL": "NOTEQUAL", "GEQUAL": "GREATEREQUAL", "ALWAYS": "ALWAYS"}

RULES = [
    (r"qglDisableClientState\( GL_TEXTURE_COORD_ARRAY \)", "renderDevice.EnableTexCoordArray( false )"),
    (r"qglEnableClientState\( GL_TEXTURE_COORD_ARRAY \)", "renderDevice.EnableTexCoordArray( true )"),
    (r"qglEnable\( GL_TEXTURE_GEN_([STRQ]) \)", lambda m: "renderDevice.EnableTexGen( %d )" % GEN[m.group(1)]),
    (r"qglDisable\( GL_TEXTURE_GEN_([STRQ]) \)", lambda m: "renderDevice.DisableTexGen( %d )" % GEN[m.group(1)]),
    (r"qglTexCoord2f\(", "renderDevice.SetTexCoord("),
    (r"qglColor3fv\( ([^()]+?) \)", lambda m: "renderDevice.SetColor( %s[0], %s[1], %s[2], 1.0f )" % ((m.group(1),) * 3)),
    (r"qglColor4fv\( ([^()]+?) \)", lambda m: "renderDevice.SetColor( %s[0], %s[1], %s[2], %s[3] )" % ((m.group(1),) * 4)),
    (r"qglColor3f\( ([^()]+?) \)", lambda m: "renderDevice.SetColor( %s, 1 )" % m.group(1)),
    (r"qglColor4f\(", "renderDevice.SetColor("),
    (r"qglDisable\( GL_STENCIL_TEST \)", "renderDevice.stencilTestEnable = 0"),
    (r"qglEnable\( GL_STENCIL_TEST \)", "renderDevice.stencilTestEnable = 1"),
    (r"qglDisable\( GL_DEPTH_TEST \)", "renderDevice.SetRenderState( D3DRS_ZENABLE, FALSE )"),
    (r"qglEnable\( GL_DEPTH_TEST \)", "renderDevice.SetRenderState( D3DRS_ZENABLE, TRUE )"),
    (r"qglStencilFunc\( GL_(\w+),", lambda m: "renderDevice.SetStencilFunc( D3DCMP_%s," % CMP[m.group(1)]),
    (r"qglPolygonOffset\(", "renderDevice.SetPolygonOffset("),
    (r"qglScissor\(", "renderDevice.SetScissor("),
    (r"qglLoadMatrixf\(", "renderDevice.SetModelViewMatrix("),
    (r"qglDepthRange\(", "renderDevice.SetDepthRange("),
]


def main():
    path, start = sys.argv[1], sys.argv[2]
    dry = "--dry" in sys.argv
    s = open(path, newline="").read()
    nl = "\r\n" if "\r\n" in s else "\n"
    a = s.index(start)
    b = s.index(nl + "}", a) + len(nl + "}")
    body = s[a:b]
    x = body
    for pat, rep in RULES:
        x = re.sub(pat, rep, x)
    left = sorted(set(re.findall(r"qgl\w+", x)))
    out = "#ifdef _XENON" + nl + x + nl + "#else" + nl + body + nl + "#endif"
    if dry:
        print(x)
    else:
        open(path, "w", newline="").write(s[:a] + out + s[b:])
    if left:
        print("left for hand porting:", " ".join(left))


if __name__ == "__main__":
    main()
