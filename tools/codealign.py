"""Order of all functions of the ordinary code, ours against retail, side by side.

Both images' functions are taken in address order and aligned by their code (addresses and offsets masked), so this needs no names and also
shows functions of a single instruction, which moves.py can not place: an empty function that retail keeps means that something in the source
calls it, and its neighbours say in which file and between which definitions it stands. Left retail, right ours. Different code of about the
same length counts as the same function (list those with -v).

Usage: python tools/codealign.py [-v] [link, default build/snap/all_ref]      needs <link>.pe and <link>.map
"""
import difflib, os, re, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import pe, xdk

LO, HI = 0x82410000, 0x82A00000		# behind the functions packaged one by one


def code(image, addr, size):
    """the instructions of a function without padding; branch targets, offsets and constants of address loads masked"""
    data = image.read(addr, size)
    out = []
    for x in struct.unpack(">%dI" % (len(data) // 4), data[:len(data) // 4 * 4]):
        op = x >> 26
        if not x:
            continue
        if x >> 24 in (0x82, 0x83):		# an address in the code
            x = 0x82000000
        elif op == 18:
            x &= 0xFC000003
        elif op == 16:
            x &= 0xFFFF0003
        elif op in (7, 8, 10, 11, 12, 13, 14, 15, 24, 25) or 32 <= op <= 55:
            x &= 0xFFFF0000
        elif op in (58, 62):
            x &= 0xFFFF0003
        out.append(x)
    return tuple(out)


def retail_functions():
    for line in open(os.path.join(xdk.ROOT, "config", "coverage_all.txt")):
        q = line.split(None, 3)
        a = int(q[0], 16)
        if LO <= a < HI:
            yield a, int(q[1]), q[3].split()[0] if len(q) > 3 else "?", ""


def our_functions(link):
    names = {}
    for line in open(link + ".map", encoding="latin1"):
        m = re.match(r"\s*[0-9a-f]{4}:[0-9a-f]{8}\s+(\S+)\s+([0-9a-f]{8})\s+f\s+(?:i\s+)?(\S.*?)\s*$", line)
        if m and not m[1].startswith("__") and LO <= int(m[2], 16) < HI:
            names.setdefault(int(m[2], 16), (m[1], m[3]))
    addrs = sorted(names)
    for a, b in zip(addrs, addrs[1:] + [addrs[-1] + 4]):
        yield a, b - a, names[a][0], names[a][1]


def main():
    args = [a for a in sys.argv[1:] if a != "-v"]
    link = args[0] if args else os.path.join(xdk.ROOT, "build", "snap", "all_ref")
    retail, ours = list(retail_functions()), list(our_functions(link))
    orig, image = pe.Image(os.path.join(xdk.ROOT, "orig", "default.pe")), pe.Image(link + ".pe")
    X = [code(orig, f[0], f[1]) for f in retail]
    Y = [code(image, f[0], f[1]) for f in ours]
    places = 0
    for op, i, j, p, q in difflib.SequenceMatcher(None, X, Y, False).get_opcodes():
        if op == "equal":
            continue
        a, b = sum(X[i:j], ()), sum(Y[p:q], ())
        if a == b:		# one function that the list of retail's cuts in pieces
            continue
        if len(a) == len(b) and len(a) > 8 and sum(u != v for u, v in zip(a, b)) < len(a) * 0.2:
            continue
        if j - i == q - p and all(abs(len(x) - len(y)) <= 2 and len(x) > 8 for x, y in zip(X[i:j], Y[p:q])):
            if "-v" in sys.argv:
                print("code only  %08x %s" % retail[i][:3:2])
            continue
        places += 1
        print("-- %s, behind %s" % (ours[p][3] if p < len(ours) else "end", ours[p - 1][2][:60] if p else "-"))
        for k in range(max(j - i, q - p)):
            left = "%08x %4d %s" % (retail[i + k][0], 4 * len(X[i + k]), retail[i + k][2][:52]) if k < j - i else ""
            right = "%08x %4d %s" % (ours[p + k][0], 4 * len(Y[p + k]), ours[p + k][2][:52]) if k < q - p else ""
            print("   %-68s | %s" % (left, right))
    print(places, "places")


main()
