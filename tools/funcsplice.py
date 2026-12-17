"""Put an alternative version of functions behind a preprocessor switch.

    python tools/funcsplice.py <ours.cpp> <theirs.cpp> <condition> <name>[=<theirs name>] ...

For each name, the function in ours (its banner comment and body, found by the
"Class::Name(" definition line) becomes

    #if <condition>
    <ours>
    #else
    <theirs>
    #endif

where <theirs> is the function of that name (or the given other name) from the
other file ("-" for nothing: the function is only guarded). A name of the form "=<theirs name>" with nothing before the "="
inserts a function that ours does not have, after the previous name.
Used to bring Doom 3 versions of functions back for the Xenon build.
"""
import re
import sys


def lines_of(path):
    s = open(path, newline="").read()
    nl = "\r\n" if "\r\n" in s else "\n"
    return s.split(nl), nl


def find(lines, name):
    """(start, end) line range of the function name (banner comment included), end exclusive."""
    pat = re.compile(r"^(?![\s#/]).*?(?<![\w~:])" + re.escape(name) + r"\s*\(")
    for i, l in enumerate(lines):
        if pat.match(l) and not l.rstrip().endswith(";"):
            start = i
            if i > 0 and lines[i - 1].strip() == "*/":
                j = i - 1
                while j > 0 and lines[j].strip() != "/*":
                    j -= 1
                start = j
            k = i
            while lines[k].rstrip() != "}":
                k += 1
            return start, k + 1
    raise SystemExit("not found: " + name)


def main():
    ours, theirs, cond = sys.argv[1], sys.argv[2], sys.argv[3]
    names = sys.argv[4:]
    L, nl = lines_of(ours)
    T, _ = lines_of(theirs)
    # work bottom-up so earlier ranges stay valid
    jobs = []
    prev_end = None
    for n in names:
        mine, _, other = n.partition("=")
        other = other or mine
        tb = [] if other == "-" else T[slice(*find(T, other))]
        if mine:
            a, b = find(L, mine)
            jobs.append((a, b, ["#if " + cond] + L[a:b] + ["#else"] + tb + ["#endif"]))
            prev_end = b
        else:
            jobs.append((prev_end, prev_end, ["", "#if !(" + cond + ")"] + tb + ["#endif"]))
    for a, b, new in sorted(jobs, key=lambda j: j[0], reverse=True):
        L[a:b] = new
    open(ours, "w", newline="").write(nl.join(L))


if __name__ == "__main__":
    main()
