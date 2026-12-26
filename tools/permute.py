"""Search for the source form that reproduces retail's code: random small rewrites of one function.

Usage: python tools/permute.py <src.cpp> '<start of the function definition>' '<symbol>' <retail va>
                               [-c src,src,...] [-n trials] [-j jobs] [-k kinds] [-x|-X] [-o] [-s seed]

Each trial rewrites the function (operand order, statement order, declarations, loop and branch forms,
temporaries), compiles only its file, links it with the -c companions and counts the masked differences
from retail. The best version so far is the start of the next trials. The rewrites keep the meaning except
where noted as a risk by the search itself (swapped statements that share nothing by name), so read the
printed diff before using it. The best body goes to build/perm/<tag>/best.txt; no source file is changed.

Preprocessor conditions inside the function are resolved for the Xenon build first.
-c auto (the default) finds the context by itself: the companion objects and the exports that bring the
function closest to retail.
-k expr,swap restricts the rewrites to these kinds (see mutate); for a function that differs only in the
order of commuted operands, -k expr,expr,expr,type,split finds a fix fastest.
-k comp,call,split,join,swap,declmove uses only natural forms: v.x or v[0], += or .Append(), declaration with or without its value.
-k flow rewrites the control flow only: a || b as two branches with the same statement, a common tail inside or
behind the branches, a guard with an early exit or an if around the rest, a named result, ?: or if/else. For functions
that differ only in registers (block frequencies decide the order in which registers are given out).
-k paren adds or removes brackets that change nothing in C++ but do in the generated code (operand order).
-k ref reads a value through a reference or an inline call instead of by name (PermRef, PermVal in the result
stand for a reference variable, a const T & bound to a temporary, or an inline accessor in the original).
-x exports the function, so its callers in the file do not specialise it; -X exports all that the full link exports.
-w a-b,a-b scores only these ranges of retail addresses, without register numbers: for very large functions.
-l "text|text" rewrites only the top-level statements that contain one of the texts.
-o keeps functions out of line that retail calls and the small link would inline.
"""
import difflib
import hashlib
import os
import random
import re
import shutil
import struct
import sys
import threading
import time
from concurrent.futures import ThreadPoolExecutor

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import cc
import pe
import ppcmask
from cmp import dis
import xdk
from findcode import map_functions
from match import ORIG, ROOT

DEFINED = {f[2:].split("=")[0] for f in cc.FLAGS if f.startswith("/D")} | {"_WIN32", "_MSC_VER"} | {"DEATHWALK_AUTOLOAD"}
TOKEN = re.compile(r"""\s+|//[^\n]*|/\*.*?\*/|L?"(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*'|\d[\w.]*(?:[eE][+-]\d+f?)?|\.\d[\w]*|[A-Za-z_]\w*"""
                   r"""|->\*|<<=|>>=|\.\.\.|->|\+\+|--|<<|>>|<=|>=|==|!=|&&|\|\||\+=|-=|\*=|/=|%=|&=|\|=|\^=|::|.""", re.S)
KEYWORDS = {"if", "else", "for", "while", "do", "switch", "case", "default", "return", "break", "continue", "goto"}
TYPES = {"int", "float", "bool", "char", "short", "long", "unsigned", "signed", "double", "void", "const", "byte", "DWORD", "WORD", "BYTE",
         "BOOL", "HRESULT", "size_t", "struct", "static", "XUID", "UINT", "ULONGLONG"}


def tokens(s):
    """Tokens without blanks and comments."""
    return [t for t in TOKEN.findall(s) if not t.isspace() and not t.startswith(("//", "/*"))]


def join(ts):
    out = ""
    for t in ts:
        if out and (out[-1].isalnum() or out[-1] in "_\"'") and (t[0].isalnum() or t[0] in "_\"'"):
            out += " "
        elif out and out[-1] in "+-&|<>=*/!:%^" and t[0] in "+-&|<>=*/:!%^":
            out += " "
        out += t
    return out


def resolve(text):
    """Drop the lines of #if branches the Xenon build does not take."""
    out, stack = [], []
    for line in text.split("\n"):
        m = re.match(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b(.*)", line)
        if not m:
            if all(s[0] for s in stack):
                out.append(line)
            continue
        k, arg = m.group(1), re.sub(r"//.*|/\*.*?\*/", "", m.group(2)).strip()
        if k == "endif":
            stack.pop()
        elif k == "else":
            stack[-1] = [not stack[-1][1], True]
        else:
            if k == "ifdef":
                v = arg.split()[0] in DEFINED
            elif k == "ifndef":
                v = arg.split()[0] not in DEFINED
            else:
                e = re.sub(r"defined\s*\(\s*(\w+)\s*\)|defined\s+(\w+)", lambda q: str(int((q.group(1) or q.group(2)) in DEFINED)), arg)
                e = re.sub(r"[A-Za-z_]\w*", lambda q: str(int(q.group() in DEFINED)), e)
                try:
                    v = bool(eval(e.replace("&&", " and ").replace("||", " or ").replace("!", " not ").replace(" not =", "!=")))
                except Exception:
                    v = False
            if k == "elif":
                stack[-1] = [v and not stack[-1][1], stack[-1][1] or v]
            else:
                stack.append([v, v])
    return "\n".join(out)


# ---- statements -------------------------------------------------------------------------------------
class Parser:
    def __init__(self, ts):
        self.t, self.i = ts, 0

    def peek(self):
        return self.t[self.i] if self.i < len(self.t) else None

    def take(self, want=None):
        t = self.t[self.i]
        if want and t != want:
            raise ValueError("expected %s, got %s near %s" % (want, t, " ".join(self.t[max(0, self.i - 8):self.i + 5])))
        self.i += 1
        return t

    def parens(self):
        """Token list inside a balanced ( )."""
        self.take("(")
        d, out = 1, []
        while True:
            t = self.take()
            d += t in "([{" and len(t) == 1
            d -= t in ")]}" and len(t) == 1
            if not d:
                return out
            out.append(t)

    def block(self):
        self.take("{")
        out = []
        while self.peek() != "}":
            out.append(self.statement())
        self.take("}")
        return ["block", out]

    def statement(self):
        t = self.peek()
        if t == "{":
            return self.block()
        if t == "if":
            self.take()
            c = self.parens()
            a, b = self.statement(), None
            if self.peek() == "else":
                self.take()
                b = self.statement()
            return ["if", c, a, b]
        if t == "for":
            self.take()
            p, parts = self.parens(), [[]]
            d = 0
            for x in p:
                d += x in "([{" and len(x) == 1
                d -= x in ")]}" and len(x) == 1
                if x == ";" and not d:
                    parts.append([])
                else:
                    parts[-1].append(x)
            return ["for", parts[0], parts[1], parts[2], self.statement()]
        if t == "while":
            self.take()
            c = self.parens()
            return ["while", c, self.statement()]
        if t == "do":
            self.take()
            b = self.statement()
            self.take("while")
            c = self.parens()
            self.take(";")
            return ["do", c, b]
        if t == "switch":
            self.take()
            c = self.parens()
            return ["switch", c, self.statement()]
        if t in ("case", "default"):
            out = []
            while True:
                x = self.take()
                out.append(x)
                if x == ":":
                    return ["label", out]
        if self.i + 1 < len(self.t) and self.t[self.i + 1] == ":" and re.match(r"[A-Za-z_]\w*$", t):
            return ["label", [self.take(), self.take()]]
        out, d = [], 0
        while True:
            x = self.take()
            d += x in "([{" and len(x) == 1
            d -= x in ")]}" and len(x) == 1
            if x == ";" and not d:
                return ["s", out]
            out.append(x)


def show(n, ind=1):
    p = "\t" * ind
    k = n[0]
    if k == "block":
        return p + "{\n" + "".join(show(x, ind + 1) for x in n[1]) + p + "}\n"

    def body(x):
        return " {\n" + "".join(show(y, ind + 1) for y in (x[1] if x[0] == "block" else [x])) + p + "}"
    if k == "s":
        return p + join(n[1]) + ";\n"
    if k == "label":
        return "\t" * (ind - 1) + join(n[1]) + "\n"
    if k == "if":
        s = p + "if ( " + join(n[1]) + " )" + body(n[2])
        if n[3]:
            s += " else" + body(n[3])
        return s + "\n"
    if k == "for":
        return p + "for ( " + join(n[1]) + "; " + join(n[2]) + "; " + join(n[3]) + " )" + body(n[4]) + "\n"
    if k == "do":
        return p + "do" + body(n[2]) + " while ( " + join(n[1]) + " );\n"
    return p + k + " ( " + join(n[1]) + " )" + body(n[2]) + "\n"


# ---- expressions: [op, left, right] trees over token lists --------------------------------------------
PREC = [{"="}, {"?"}, {"||"}, {"&&"}, {"|"}, {"^"}, {"&"}, {"==", "!="}, {"<", ">", "<=", ">="}, {"<<", ">>"}, {"+", "-"}, {"*", "/", "%"}]
MIRROR = {"<": ">", ">": "<", "<=": ">=", ">=": "<="}
OPEN, CLOSE = set("([{"), set(")]}")


def split_binary(ts):
    """Position of the last lowest-precedence binary operator outside brackets, or None."""
    d, ops = 0, []
    prev = None
    for i, t in enumerate(ts):
        if t in OPEN:
            d += 1
        elif t in CLOSE:
            d -= 1
        elif not d and i and prev is not None and re.match(r"[\w)\]\"']", prev[-1]) and prev not in ("return",) \
                and not re.match(r"[\w(\"'.]|->|::|\+\+|--|!$|~", t):
            ops.append((i, t))
        prev = t
    for i, t in ops:  # assignments and the conditional operator are not touched
        if t in ("=", "?", ":", ",", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<=", ">>="):
            return None
    for lv in PREC[2:]:
        for i, t in reversed(ops):
            if t in lv:
                return i
    return None


def is_cast(ts, i):
    """ts[i] is ')' that ends a cast?"""
    d, j = 0, i
    while j >= 0:
        d += ts[j] == ")"
        d -= ts[j] == "("
        if not d:
            break
        j -= 1
    inner = ts[j + 1:i]
    return bool(inner) and all(re.match(r"[A-Za-z_]\w*$|\*|&|::", t) for t in inner) and (inner[0] in TYPES or inner[-1] == "*") \
        and not (j and re.match(r"[\w)\]]", ts[j - 1][-1]) and ts[j - 1] not in KEYWORDS)


def mutate_expr(ts, rng, cond=False):
    """One random rewrite somewhere in a token list, or None."""
    spans = []  # candidate sub-ranges: whole, bracket contents, arguments, right-hand sides
    def add(a, b):
        if b - a >= 3:
            spans.append((a, b))
    st = []
    seg = 0
    for i, t in enumerate(ts):
        if t in OPEN:
            st.append((i, seg))
            seg = i + 1
        elif t in CLOSE:
            add(seg, i)
            seg = st.pop()[1]
        elif t in (",", "=", "return", "?", ":", "+=", "-=", "*=", "/="):
            add(seg, i)
            seg = i + 1
    add(seg, len(ts))
    todo, all_ = list(spans), []
    while todo:  # every operand of every binary operator is a span as well
        a, b = todo.pop()
        k = split_binary(ts[a:b])
        if k is None:
            continue
        if any(x in "<>" for x in ts[a:b]) and any(x in TYPES or x.startswith("id") for x in ts[a:a + k + 1] if len(x) > 2) and ts[a + k] in "<>":
            continue  # a template argument list
        all_.append((a, a + k, b))
        todo += [(a, a + k), (a + k + 1, b)]
    choices = [("bin", x) for x in all_]
    for i, t in enumerate(ts):
        if t == "[" and i:
            choices.append(("index", i))
        if t in ("++", "--"):
            choices.append(("inc", i))
        if t in ("+=", "*=", "-=", "/=", "&=", "|=") and not any(x in OPEN for x in ts[:0]):
            choices.append(("opassign", i))
        if t == "&" and i + 1 < len(ts) and (not i or not re.match(r"[\w)\]]", ts[i - 1][-1])):
            choices.append(("addr", i))
        if t == "!" or t == "=" and i > 1:
            choices.append(("not" if t == "!" else "assign", i))
    rng.shuffle(choices)
    for kind, x in choices:
        if kind == "bin":
            a, k, b = x
            op, l, r = ts[k], ts[a:k], ts[k + 1:b]
            if op in ("+", "*", "&", "|", "^", "==", "!="):
                # a - b + c: the left side may bind weaker than the right
                if op == "*" and split_binary(l) is not None and any(q in "/%" for q in l):
                    continue
                return ts[:a] + wrap(r, op, False) + [op] + wrap(l, op, True) + ts[b:]
            if op in MIRROR:
                return ts[:a] + r + [MIRROR[op]] + l + ts[b:]
        elif kind == "index":
            d, e = 0, x
            while True:
                d += ts[e] == "["
                d -= ts[e] == "]"
                if not d:
                    break
                e += 1
            s = x  # start of the postfix expression
            while s > 0:
                p = ts[s - 1]
                if p in ")]":
                    c, d = s - 1, 0
                    while True:
                        d += ts[c] in ")]"
                        d -= ts[c] in "(["
                        if not d:
                            break
                        c -= 1
                    s = c
                elif re.match(r"[A-Za-z_]\w*$", p) and p not in KEYWORDS or p in (".", "->", "::"):
                    s -= 1
                else:
                    break
            if s == x or e + 1 < len(ts) and ts[e + 1] == "(":
                continue
            base, idx = ts[s:x], ts[x + 1:e]
            pair = [base, wrap(idx, "+", False)]
            if rng.random() < 0.5:
                pair.reverse()
            return ts[:s] + ["(", "*", "("] + pair[0] + ["+"] + pair[1] + [")", ")"] + ts[e + 1:]
        elif kind == "inc":
            if len(ts) == 2:
                form = rng.choice((0, 1, 2))
                v = [t for t in ts if t not in ("++", "--")]
                op = "++" if "++" in ts else "--"
                new = [v + [op], [op] + v, v + [op[0] + "=", "1"]][form]
                if new != ts:
                    return new
        elif kind == "opassign":
            l, r = ts[:x], ts[x + 1:]
            if "," in l or any(t in TYPES for t in l) or "++" in l or "(" in l:
                continue
            op = ts[x][0]
            if op in "+*&|" and rng.random() < 0.5:
                return l + ["="] + wrap(r, op, False) + [op] + l
            return l + ["="] + l + [op] + ["("] + r + [")"]
        elif kind == "assign":
            l, r = ts[:x], ts[x + 1:]
            if len(r) > len(l) and r[:len(l)] == l and r[len(l)] in ("+", "-", "*", "&", "|") and split_binary(r) == len(l):
                return l + [r[len(l)] + "="] + r[len(l) + 1:]
        elif kind == "not" and cond:
            if x == 0 and re.match(r"[A-Za-z_(]", ts[1]) and split_binary(ts[1:]) is None:
                return ts[1:] + ["==", "0"]
    return None


def wrap(ts, op, right):
    k = split_binary(ts)
    if k is None:
        return ts
    lv = next(i for i, s in enumerate(PREC) if ts[k] in s)
    mine = next(i for i, s in enumerate(PREC) if op in s)
    if lv > mine:
        return ts
    return ["("] + ts + [")"]


def negate(c, rng):
    k = split_binary(c)
    inv = {"==": "!=", "!=": "==", "<": ">=", ">=": "<", ">": "<=", "<=": ">"}
    if k is not None and c[k] in inv:
        return c[:k] + [inv[c[k]]] + c[k + 1:]
    if c[0] == "!" and split_binary(c[1:]) is None:
        return c[1:]
    return ["!", "("] + c + [")"]


# ---- statement rewrites -------------------------------------------------------------------------------
def names(ts):
    return {t for t in ts if re.match(r"[A-Za-z_]\w*$", t) and t not in TYPES}


def declared(s):
    """(type tokens, name, init tokens or None) of a one-variable declaration."""
    ts = s[1]
    if s[0] != "s" or not ts or ts[0] in KEYWORDS or ts[0] == "static":
        return None
    e = ts.index("=") if "=" in ts else len(ts)
    head = ts[:e]
    if len(head) < 2 or any(t in "()[],.<" or t in ("->", "+", "-") for t in head) or not re.match(r"[A-Za-z_]\w*$", head[-1]):
        return None
    if not all(re.match(r"[A-Za-z_]\w*$|\*|&|::", t) for t in head) or not (head[-2] in "*&" or re.match(r"\w", head[-2])) or head[-2] == "::":
        return None
    return head[:-1], head[-1], ts[e + 1:] if e < len(ts) else None


def written(ts):
    """Names a simple statement may change (left of an assignment, ++/--, address taken)."""
    w = set()
    for i, t in enumerate(ts):
        if t in ("=", "+=", "-=", "*=", "/=", "|=", "&=", "^=", "<<=", ">>=", "%="):
            w |= names(ts[:i])
        if t in ("++", "--"):
            w |= names(ts[max(0, i - 4):i + 4])
        if t == "&" and i and not re.match(r"[\w)\]]", ts[i - 1][-1]):
            w |= names(ts[i:i + 4])
    return w


def independent(a, b):
    """May two simple statements trade places? By name only; a call moves over nothing but a declaration."""
    if a[0] != "s" or b[0] != "s" or not a[1] or not b[1] or a[1][0] in KEYWORDS or b[1][0] in KEYWORDS:
        return False
    if "(" in a[1] and "(" in b[1]:
        return False
    return not (written(a[1]) & names(b[1]) or written(b[1]) & names(a[1]))


def blocks(n, out):
    if n[0] == "block":
        out.append(n)
        for x in n[1]:
            blocks(x, out)
    else:
        for x in n[1:]:
            if isinstance(x, list) and x and isinstance(x[0], str) and x[0] in ("block", "s", "if", "for", "while", "do", "switch", "label"):
                blocks(x, out)


def exprs(n, out):
    k = n[0]
    if k == "s":
        out.append((n, 1, False))
    elif k == "block":
        for x in n[1]:
            exprs(x, out)
    elif k == "if":
        out.append((n, 1, True))
        exprs(n[2], out)
        if n[3]:
            exprs(n[3], out)
    elif k == "for":
        out += [(n, 1, False), (n, 2, True), (n, 3, False)]
        exprs(n[4], out)
    elif k in ("while", "do", "switch"):
        out.append((n, 1, k != "switch"))
        exprs(n[2], out)


def copy(n):
    return [copy(x) if isinstance(x, list) else x for x in n]


ASSIGN = ("=", "+=", "-=", "*=", "/=", "|=", "&=", "^=", "<<=", ">>=", "%=", "++", "--")
# how a value is reached decides the order of commuted operands: by name, through a reference, or copied by an inline call
HELPERS = ("template< class T > __forceinline T &PermRef( T &x ) { return x; }\n"
           "template< class T > __forceinline T PermVal( T x ) { return x; }\n")


def chains(ts):
    """(start, end) of every variable, member or element expression: a, a.b, a->b[ i ]. A called name is left out."""
    out = []
    for i, t in enumerate(ts):
        if not re.match(r"[A-Za-z_]\w*$", t) or t in KEYWORDS or t in TYPES or (i and (ts[i - 1] in (".", "->", "::") or re.match(r"[\w*&]+$", ts[i - 1]) and ts[i - 1] not in KEYWORDS and i == 1)):
            continue
        e, prev = i + 1, None
        while e < len(ts):
            if ts[e] in (".", "->") and e + 1 < len(ts):
                prev, e = e, e + 2
            elif ts[e] == "[":
                d, j = 0, e
                while j < len(ts):
                    d += (ts[j] == "[") - (ts[j] == "]")
                    j += 1
                    if not d:
                        break
                prev, e = None, j
            else:
                break
        if e < len(ts) and ts[e] in ("(", "::"):
            if prev is None or ts[e] == "::":
                continue
            e = prev
        out.append((i, e))
    return out


def mutate_ref(root, rng):
    if rng.random() < 0.3:  # T x = e;  ->  const T &x = T( e );
        bl, c = [], []
        blocks(root, bl)
        for b in bl:
            c += [(s, declared(s)) for s in b[1] if declared(s) and declared(s)[2] and len(declared(s)[0]) == 1 and declared(s)[2][0] != "{"]
        if c:
            s, (ty, nm, e) = rng.choice(c)
            s[1] = ["const"] + ty + ["&", nm, "="] + ty + ["("] + e + [")"]
            return True
    ex = []
    exprs(root, ex)
    rng.shuffle(ex)
    for n, i, _ in ex[:12]:
        ts = n[i]
        if not ts or "{" in ts:
            continue
        lo = ts.index("=") + 1 if n[0] == "s" and declared(n) and "=" in ts else 0
        c = [(a, b) for a, b in chains(ts) if a >= lo and not ts[a].startswith("Perm")]
        if not c or (n[0] == "s" and declared(n) and not lo):
            continue
        a, b = rng.choice(c)
        lhs = (b < len(ts) and ts[b] in ASSIGN + (".", "->")) or (a and ts[a - 1] in ("++", "--", "&"))
        n[i] = ts[:a] + ["PermRef" if lhs or rng.random() < 0.6 else "PermVal", "("] + ts[a:b] + [")"] + ts[b:]
        return True
    return False


def binaries(ts):
    """(start, operator, end) of every binary expression in a token list."""
    spans, st, seg = [], [], 0
    for i, t in enumerate(ts):
        if t in OPEN:
            st.append(seg)
            seg = i + 1
        elif t in CLOSE:
            spans.append((seg, i))
            seg = st.pop()
        elif t in ASSIGN or t in (",", "return", "?", ":"):
            spans.append((seg, i))
            seg = i + 1
    spans.append((seg, len(ts)))
    out = []
    while spans:
        a, b = spans.pop()
        k = split_binary(ts[a:b]) if b - a >= 3 else None
        if k is None or ts[a + k] in "<>" and any(x in TYPES or x.startswith("id") for x in ts[a:a + k]):
            continue
        out.append((a, a + k, b))
        spans += [(a, a + k), (a + k + 1, b)]
    return out


def mutate_paren(root, rng):
    ex, c = [], []
    exprs(root, ex)
    for n, i, _ in ex:
        ts = n[i]
        if not ts:
            continue
        for a, k, b in binaries(ts):
            whole = a and b < len(ts) and ts[a - 1] == "(" and ts[b] == ")"
            if not whole:
                c.append((n, i, a, b, True))
            elif a > 1 and not (re.match(r"[\w)\]>]", ts[a - 2][-1]) and ts[a - 2] not in ("return",)):  # a bracket, not a call or cast
                # still the same tree? the inner operator must bind tighter than its neighbours
                lv = next(j for j, x in enumerate(PREC) if ts[k] in x)
                near = [next((j for j, x in enumerate(PREC) if t in x), 0) for t in (ts[a - 2], ts[b + 1] if b + 1 < len(ts) else ";")]
                if lv > max(near) and ts[a - 2] not in ("!", "~", "-", "&", "*"):
                    c.append((n, i, a - 1, b + 1, False))
    if not c:
        return False
    n, i, a, b, add = rng.choice(c)
    ts = n[i]
    n[i] = ts[:a] + ["("] + ts[a:b] + [")"] + ts[b:] if add else ts[:a] + ts[a + 1:b - 1] + ts[b:]
    return True


def mutate_form(root, rng, kind):
    """Equivalent ways to write an access, which leave another number of variables behind:
    comp: v.x <-> v[0] (one place, one statement, or every place of one name); call: a += b <-> a.Append( b );
    (T a = e; <-> T a; a = e; are the kinds split and join)"""
    ex = []
    exprs(root, ex)
    if kind == "call":
        c = [n for n, i, _ in ex if n[0] == "s" and ("+=" in n[1] or "Append" in n[1])]
        if not c:
            return False
        n = rng.choice(c)
        ts = n[1]
        if "+=" in ts:
            k = ts.index("+=")
            n[1] = ts[:k] + [".", "Append", "("] + ts[k + 1:] + [")"]
            return True
        k = ts.index("Append")
        if ts[k - 1] != "." or ts[-1] != ")":
            return False
        n[1] = ts[:k - 1] + ["+="] + ts[k + 2:-1]
        return True
    def places(ts):
        out = []
        for a, b in chains(ts):
            for k in range(a + 1, b):
                if ts[k] == "." and ts[k + 1] in ("x", "y", "z") and (k + 2 >= len(ts) or ts[k + 2] not in (".", "[", "(")):
                    out.append((k, k + 2, ["[", str("xyz".index(ts[k + 1])), "]"], ts[a]))
                if ts[k] == "[" and k + 2 < len(ts) and ts[k + 1] in ("0", "1", "2") and ts[k + 2] == "]" and (k + 3 >= len(ts) or ts[k + 3] not in (".", "[", "(")):
                    out.append((k, k + 3, [".", "xyz"[int(ts[k + 1])]], ts[a]))
        return sorted({x[0]: x for x in out}.values(), reverse=True)
    c = [(n, i, q) for n, i, _ in ex if n[i] for q in [places(n[i])] if q]
    if not c:
        return False
    n, i, q = rng.choice(c)
    one = rng.choice(q)
    how = rng.random()
    todo = [(n, i, [one])] if how < 0.4 else [(n, i, q)] if how < 0.7 else [(m, j, [x for x in w if x[3] == one[3]]) for m, j, w in c]
    for m, j, w in todo:
        for k, e, new, _ in w:
            m[j] = m[j][:k] + new + m[j][e:]
    return True


FLOW = ("splitor", "joinor", "tailout", "tailin", "dropjump", "guard", "unguard", "splitguard", "joinguard", "result", "ternary", "unternary", "nest", "elseif", "invert", "loop")


def body(n):
    """Statements of a branch as a list (the list itself for a block)."""
    if n[0] != "block":
        n[:] = ["block", [copy(n)]]
    return n[1]


def jump(L):
    return bool(L) and L[-1][0] == "s" and L[-1][1][:1] in (["return"], ["continue"], ["break"], ["goto"])


def ends(root, out, last=None):
    """(block, jump) of every block whose end is the end of a loop body (continue) or of a void function (return)."""
    if root[0] == "block":
        if last:
            out.append((root, last))
        for i, x in enumerate(root[1]):
            ends(x, out, last if i == len(root[1]) - 1 else None)
    elif root[0] == "if":
        for x in root[2:4]:
            if x:
                ends(x, out, last)
    elif root[0] in ("for", "while", "do"):
        ends(root[-1], out, "continue")
    elif root[0] == "switch":
        ends(root[2], out, None)


def mutate_flow(root, rng, kind):
    bl = []
    blocks(root, bl)
    rng.shuffle(bl)
    if kind == "dropjump":
        c = []
        ends(root, c, "return")
        c = [b for b, j in c if b[1] and b[1][-1] == ["s", [j]]]
        if c:
            rng.choice(c)[1].pop()
        return bool(c)
    for b in bl:
        L = b[1]
        c = []
        for i, s in enumerate(L):
            if s[0] == "if":
                k = split_binary(s[1])
                op = s[1][k] if k is not None else None
                A = s[2][1] if s[2][0] == "block" else [s[2]]
                B = s[3][1] if s[3] and s[3][0] == "block" else [s[3]] if s[3] else None
                if kind == "splitor" and op == "||" and len(show(s[2])) < 400:
                    c.append((s, k))
                elif kind == "joinor" and B and len(B) == 1 and B[0][0] == "if" and show(["block", A]) == show(["block", B[0][2][1] if B[0][2][0] == "block" else [B[0][2]]]):
                    c.append((s, B[0]))
                elif kind == "tailout" and B and A and show(A[-1]) == show(B[-1]) and not declared(A[-1]) and not (jump(A) and i + 1 < len(L)):
                    c.append((i, s, A, B))
                elif kind == "tailin" and B and i + 1 < len(L) and L[i + 1][0] == "s" and not declared(L[i + 1]) and not jump(A) and not jump(B):
                    c.append((i, s, A, B))
                elif kind == "guard" and not s[3] and i + 2 == len(L) and L[-1][0] == "s" and L[-1][1][:1] == ["return"] and len(L[-1][1]) < 4:
                    c.append((i, s, A))
                elif kind == "unguard" and not s[3] and len(A) == 1 and jump(A) and i + 2 < len(L) and show(A[0]) == show(L[-1]):
                    c.append((i, s, A))
                elif kind == "splitguard" and not s[3] and op == "||" and jump(A) and len(show(s[2])) < 400:
                    c.append((i, s, k))
                elif kind == "joinguard" and not s[3] and jump(A) and i + 1 < len(L) and L[i + 1][0] == "if" and not L[i + 1][3] and show(s[2]) == show(L[i + 1][2]):
                    c.append((i, s))
                elif kind == "result" and op in ("==", "!=", "<", ">", "<=", ">=") and "(" in s[1][:k] and not any(t in ("&&", "||") for t in s[1]):
                    c.append((i, s, k))
                elif kind == "unternary" and B and len(A) == len(B) == 1 and A[0][0] == B[0][0] == "s" and "=" in A[0][1] and "=" in B[0][1] \
                        and A[0][1][:A[0][1].index("=") + 1] == B[0][1][:B[0][1].index("=") + 1] and not declared(A[0]):
                    c.append((i, s, A[0][1], B[0][1]))
            elif kind == "ternary" and s[0] == "s" and s[1].count("?") == 1 and "=" in s[1] and s[1].index("=") < s[1].index("?") and not declared(s):
                c.append((s,))
        if not c:
            continue
        q = rng.choice(c)
        if kind == "splitor":
            s, k = q
            s[3] = ["if", s[1][k + 1:], copy(s[2]), s[3]]
            s[1] = s[1][:k]
        elif kind == "joinor":
            s, t = q
            s[1], s[3] = wrap(s[1], "||", False) + ["||"] + wrap(t[1], "||", True), t[3]
        elif kind == "tailout":
            i, s, A, B = q
            L.insert(i + 1, copy(A[-1]))
            body(s[2]).pop()
            body(s[3]).pop()
            if not s[3][1]:
                s[3] = None
        elif kind == "tailin":
            i, s, A, B = q
            t = L.pop(i + 1)
            body(s[2]).append(copy(t))
            body(s[3]).append(t)
        elif kind == "guard":
            i, s, A = q
            L[i:i + 1] = [["if", negate(s[1], rng), ["block", [copy(L[-1])]], None]] + A
        elif kind == "unguard":
            i, s, A = q
            L[i:] = [["if", negate(s[1], rng), ["block", L[i + 1:-1]], None], L[-1]]
        elif kind == "splitguard":
            i, s, k = q
            L[i:i + 1] = [["if", s[1][:k], copy(s[2]), None], ["if", s[1][k + 1:], s[2], None]]
        elif kind == "joinguard":
            i, s = q
            L[i:i + 2] = [["if", wrap(s[1], "||", False) + ["||"] + wrap(L[i + 1][1], "||", True), s[2], None]]
        elif kind == "result":
            i, s, k = q
            nm = "result%d" % rng.randrange(1000, 9999)
            L[i:i + 1] = [["s", ["int", nm, "="] + s[1][:k]], ["if", [nm] + s[1][k:], s[2], s[3]]]
        elif kind == "unternary":
            i, s, x, y = q
            e = x.index("=")
            L[i] = ["s", x[:e + 1] + s[1] + ["?"] + x[e + 1:] + [":"] + y[e + 1:]]
        elif kind == "ternary":
            ts = q[0][1]
            e, m = ts.index("="), ts.index("?")
            d, n = 0, None
            for j in range(m, len(ts)):
                d += ts[j] in OPEN
                d -= ts[j] in CLOSE
                if ts[j] == ":" and not d:
                    n = j
                    break
            if n is None:
                return False
            q[0][:] = ["if", ts[e + 1:m], ["block", [["s", ts[:e + 1] + ts[m + 1:n]]]], ["block", [["s", ts[:e + 1] + ts[n + 1:]]]]]
        return True
    return False


KINDS = ("expr",) * 6 + ("swap",) * 5 + ("split", "join", "hoist", "sink", "invert", "loop", "chain", "unchain", "nest", "inline", "elseif", "declmove", "declmove", "type")


def mutate(root, rng):
    """Apply one rewrite to root (in place). Returns its name, or None."""
    kind = rng.choice(KINDS)
    if kind == "ref":
        return kind if mutate_ref(root, rng) else None
    if kind == "paren":
        return kind if mutate_paren(root, rng) else None
    if kind in ("comp", "call"):
        return kind if mutate_form(root, rng, kind) else None
    if kind in FLOW[:12]:
        return kind if mutate_flow(root, rng, kind) else None
    bl = []
    blocks(root, bl)
    if kind == "expr":
        ex = []
        exprs(root, ex)
        rng.shuffle(ex)
        for n, i, cond in ex[:12]:
            if n[i]:
                r = mutate_expr(n[i], rng, cond)
                if r and r != n[i]:
                    n[i] = r
                    return kind
        return None
    rng.shuffle(bl)
    for b in bl:
        L = b[1]
        if kind == "swap":
            c = [i for i in range(len(L) - 1) if independent(L[i], L[i + 1])]
            if c:
                i = rng.choice(c)
                L[i], L[i + 1] = L[i + 1], L[i]
                while rng.random() < 0.4 and i + 2 < len(L) and independent(L[i + 1], L[i + 2]):
                    i += 1
                    L[i], L[i + 1] = L[i + 1], L[i]
                return kind
        elif kind == "split":  # T x = e;  ->  T x; x = e;
            c = [(i, d) for i, d in ((i, declared(s)) for i, s in enumerate(L)) if d and d[2] and "&" not in d[0] and "const" not in d[0] and "{" not in d[2]]
            if c:
                i, (ty, nm, e) = rng.choice(c)
                L[i:i + 1] = [["s", ty + [nm]], ["s", [nm, "="] + e]]
                return kind
        elif kind == "join":  # T x; ... x = e;  ->  T x = e;
            for i, s in enumerate(L):
                d = declared(s)
                if d and d[2] is None:
                    for j in range(i + 1, len(L)):
                        if L[j][0] == "s" and L[j][1][:2] == [d[1], "="]:
                            if d[1] not in L[j][1][2:]:
                                L[j] = ["s", d[0] + [d[1]] + L[j][1][1:]]
                                del L[i]
                                return kind
                            break
                        if d[1] in show(L[j]):
                            break
        elif kind == "hoist":  # a loop's or inner block's variable declared outside
            for i, s in enumerate(L):
                if s[0] == "for" and declared(["s", s[1]]) and declared(["s", s[1]])[2]:
                    ty, nm, e = declared(["s", s[1]])
                    s[1] = [nm, "="] + e
                    L.insert(rng.choice((0, i)), ["s", ty + [nm]])
                    return kind
        elif kind == "sink":
            for i, s in enumerate(L):
                d = declared(s)
                if d and d[2] is None and i + 1 < len(L):
                    u = [j for j in range(i + 1, len(L)) if re.search(r"\b%s\b" % d[1], show(L[j]))]
                    if len(u) == 1 and L[u[0]][0] == "for" and L[u[0]][1][:2] == [d[1], "="]:
                        L[u[0]][1] = d[0] + L[u[0]][1]
                        del L[i]
                        return kind
        elif kind == "declmove":  # move a declaration without initialiser anywhere above its first use
            c = [i for i, s in enumerate(L) if declared(s) and declared(s)[2] is None]
            if c:
                i = rng.choice(c)
                nm = declared(L[i])[1]
                last = i
                while last + 1 < len(L) and not re.search(r"\b%s\b" % nm, show(L[last + 1])):
                    last += 1
                s = L.pop(i)
                L.insert(rng.randint(0, last), s)
                return kind
        elif kind == "invert":
            c = [s for s in L if s[0] == "if" and s[3]]
            if c:
                s = rng.choice(c)
                s[1], s[2], s[3] = negate(s[1], rng), s[3], s[2]
                return kind
        elif kind == "loop":
            c = [i for i, s in enumerate(L) if s[0] == "for" and s[2] and "continue" not in show(s)]
            if c:
                i = rng.choice(c)
                f = L[i]
                body = f[4][1] if f[4][0] == "block" else [f[4]]
                w = ["while", f[2], ["block", body + ([["s", f[3]]] if f[3] else [])]]
                L[i:i + 1] = [["block", ([["s", f[1]]] if f[1] else []) + [w]]]
                return kind
        elif kind == "chain":  # a = e; b = e;  ->  a = b = e;
            for i in range(len(L) - 1):
                x, y = L[i], L[i + 1]
                if x[0] == y[0] == "s" and "=" in x[1] and "=" in y[1] and not declared(x) and not declared(y):
                    a, c = x[1].index("="), y[1].index("=")
                    if x[1][a + 1:] == y[1][c + 1:] and len(x[1]) - a < 6 and "(" not in x[1][a:] and rng.random() < 0.6:
                        L[i:i + 2] = [["s", rng.choice((x[1][:a + 1] + y[1], y[1][:c + 1] + x[1]))]]
                        return kind
        elif kind == "unchain":
            for i, s in enumerate(L):
                if s[0] == "s" and s[1].count("=") >= 2 and not declared(s) and "(" not in s[1][:s[1].index("=")]:
                    p = [k for k, t in enumerate(s[1]) if t == "="]
                    e = s[1][p[-1] + 1:]
                    parts = [s[1][(p[k - 1] + 1 if k else 0):p[k]] for k in range(len(p))]
                    parts.reverse()
                    if rng.random() < 0.5:
                        parts.reverse()
                    L[i:i + 1] = [["s", q + ["="] + e] for q in parts]
                    return kind
        elif kind == "nest":  # if ( a && b ) X  <->  if ( a ) if ( b ) X
            for s in L:
                if s[0] == "if" and not s[3]:
                    k = split_binary(s[1])
                    if k is not None and s[1][k] == "&&":
                        s[2] = ["block", [["if", s[1][k + 1:], s[2], None]]]
                        s[1] = s[1][:k]
                        return kind
                    b2 = s[2][1] if s[2][0] == "block" else [s[2]]
                    if len(b2) == 1 and b2[0][0] == "if" and not b2[0][3]:
                        s[1] = wrap(s[1], "&&", False) + ["&&"] + wrap(b2[0][1], "&&", True)
                        s[2] = b2[0][2]
                        return kind
        elif kind == "elseif":  # if ( c ) { ...return/continue/break; } rest  <->  else { rest }
            for i, s in enumerate(L):
                if s[0] == "if" and not s[3] and i + 1 < len(L):
                    b2 = s[2][1] if s[2][0] == "block" else [s[2]]
                    if b2 and b2[-1][0] == "s" and b2[-1][1][:1] in (["return"], ["continue"], ["break"]) and not any(declared(q) or q[0] == "label" for q in L[i + 1:]) and rng.random() < 0.6:
                        s[3] = ["block", L[i + 1:]]
                        del L[i + 1:]
                        return kind
                if s[0] == "if" and s[3]:
                    b2 = s[2][1] if s[2][0] == "block" else [s[2]]
                    if b2 and b2[-1][0] == "s" and b2[-1][1][:1] in (["return"], ["continue"], ["break"]) and rng.random() < 0.6:
                        r = s[3][1] if s[3][0] == "block" else [s[3]]
                        s[3] = None
                        L[i + 1:i + 1] = r
                        return kind
        elif kind == "inline":  # T x = e; used once in the next statement
            for i, s in enumerate(L[:-1]):
                d = declared(s)
                if d and d[2] and L[i + 1][0] == "s" and L[i + 1][1].count(d[1]) == 1:
                    if not any(re.search(r"\b%s\b" % d[1], show(q)) for q in L[i + 2:]) and rng.random() < 0.7:
                        k = L[i + 1][1].index(d[1])
                        L[i + 1][1][k:k + 1] = ["("] + d[2] + [")"]
                        del L[i]
                        return kind
        elif kind == "type":
            c = [s for s in L if declared(s) and declared(s)[0][0] in ("int", "unsigned", "bool")]
            if c:
                s = rng.choice(c)
                s[1][0] = {"int": rng.choice(("unsigned", "const int", "const int")), "unsigned": "int", "bool": "int"}[s[1][0]]
                return kind
    return None


# ---- trials -------------------------------------------------------------------------------------------
class Search:
    def __init__(self, path, head, sym, va, comp, export):
        self.path, self.sym, self.va = path, sym, va
        raw = open(path, "rb").read().decode("latin1").replace("\r\n", "\n")
        if raw.count(head) != 1:
            raise SystemExit("function start found %d times" % raw.count(head))
        i = raw.index(head)
        o = raw.index("{", i)
        # end of the function: the first line that is just }
        e = raw.index("\n}", o) + 2
        self.pre, self.sig, self.post = raw[:i], raw[i:o], raw[e:]
        self.tree = Parser(tokens(resolve(raw[o:e]))).block()
        self.tag = hashlib.md5(sym.encode()).hexdigest()[:8]
        self.dir = os.path.join(ROOT, "build", "perm", self.tag)
        shutil.rmtree(self.dir, ignore_errors=True)
        os.makedirs(self.dir)
        self.objs = [cc.obj_path(s) for s in comp]
        self.export, self.linked, self.orig = export, "", pe.Image(ORIG)
        self.windows = []
        self.tables()
        img, n = self.orig, None
        for l in open(os.path.join(ROOT, "config", "coverage_all.txt")):
            p = l.split(None, 2)
            if int(p[0], 16) == va:
                n = int(p[1])
        self.theirs, self.size = self.words(img.read(va, n)), n
        self.local = threading.local()
        self.count, self.lock = 0, threading.Lock()

    @staticmethod
    def words(code):
        m = ppcmask.mask_flow(code)
        w = [struct.unpack(">I", m[i:i + 4])[0] for i in range(0, len(m) - 3, 4)]
        w = [x & 0xFFFF0003 if x >> 26 == 16 else x for x in w]
        while w and not w[-1]:
            w.pop()
        return w

    def text(self, tree):
        return self.pre + (HELPERS if "ref" in KINDS else "") + self.sig + show(tree, 0).rstrip("\n") + self.post

    def tables(self):
        """Where every function of the last full link lives, and which of them that link exported."""
        self.out, self.copies, self.names, self.sources = set(), {}, {}, {}
        for l in open(os.path.join(ROOT, "config", "match_all.txt")):
            p = l.split()
            if len(p) > 3 and len(p[1]) == 8 and p[0] in ("EXACT", "MASKED"):
                self.names[int(p[1], 16)] = p[3]
        for f in ("idlib", "game", "engine"):
            for l in open(os.path.join(ROOT, "config", "files_%s.txt" % f)):
                if l.strip():
                    self.sources.setdefault(os.path.splitext(os.path.basename(l.strip()))[0].lower() + ".obj", os.path.join(ROOT, l.strip()))
        self.where, self.exported = {}, set()
        for l in open(os.path.join(ROOT, "build", "snap", "all.map"), encoding="latin1"):
            p = l.split()
            if len(p) >= 4 and p[-1].endswith(".obj") and ":" in p[0]:
                self.where.setdefault(p[1], p[-1].lower())
        deff = os.path.join(ROOT, "build", "link", "all.def")
        if os.path.exists(deff):
            self.exported = {l.strip() for l in open(deff)} - {"EXPORTS"}

    def calls(self, img, a, n, names):
        code, out = img.read(a, n), []
        for i in range(0, n - 3, 4):
            w, = struct.unpack_from(">I", code, i)
            if w >> 26 == 18 and w & 1:
                t = w & 0x3FFFFFC
                out.append(names.get(a + i + (t - 0x4000000 if t & 0x2000000 else t), "?"))
        return out

    def outline(self, tree, one=False):
        """Functions retail calls and this link inlines get __declspec( noinline ), here and in copies of the
        companions' sources. Returns their names."""
        img = pe.Image(os.path.join(self.local.dir, "t.pe"))
        funcs = map_functions(open(os.path.join(self.local.dir, "t.map"), encoding="latin1").read(), img)
        me = [(a, n) for a, n, s in funcs if s == self.sym]
        if not me:
            return []
        ours = set(self.calls(img, me[0][0], me[0][1], {a: s for a, _, s in funcs}))
        want = [x for x in self.calls(self.orig, self.va, self.size, self.names) if x not in ours and x.startswith("?")]
        done = []
        for sym in dict.fromkeys(want):
            q = re.match(r"\?(\w+)@(?:(\w+)@)?@", sym)
            obj = self.where.get(sym)
            if not q or sym in self.out or obj is None or (one and done):
                continue
            self.out.add(sym)
            pat = re.compile(r"^(?=[A-Za-z_])(?!return\b|else\b)([^\n;(]*\b%s\s*\([^;{]*\)\s*(?:const\s*)?\{)" % ((q.group(2) + r"::" if q.group(2) else "") + q.group(1)), re.M)
            if obj == os.path.splitext(os.path.basename(self.path))[0].lower() + ".obj":
                a, k = pat.subn(r"__declspec( noinline ) \1", self.pre)
                b, m = pat.subn(r"__declspec( noinline ) \1", self.post)
                self.pre, self.post = a, b
                if k + m:
                    done.append(sym)
                continue
            src = self.sources.get(obj)
            if not src:
                continue
            text = self.copies.get(src) or open(src, "rb").read().decode("latin1").replace("\r\n", "\n")
            text, k = pat.subn(r"__declspec( noinline ) \1", text)
            if k:
                self.copies[src] = text
                done.append(sym)
        for src, text in self.copies.items():
            d = os.path.join(self.dir, "copies")
            os.makedirs(d, exist_ok=True)
            c = os.path.join(d, os.path.basename(src))
            open(c, "wb").write(text.encode("latin1"))
            idl = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(src) else []
            obj = os.path.splitext(c)[0] + ".obj"
            rc, txt = xdk.run("cl", cc.FLAGS + idl + cc.pch_flags(src, bool(idl)) + ["/I" + os.path.dirname(os.path.abspath(src)), "/Fo" + obj, c], cwd=ROOT, timeout=300)
            if not rc:
                old = os.path.basename(obj).lower()
                self.objs = [o for o in self.objs if os.path.basename(o).lower() != old] + [obj]
        return done

    def companions(self, tree, pool):
        """Find the context that comes closest to the full link: the companion objects (those that define
        something the file refers to, then what those refer to) and what is exported (nothing, the function,
        or all that the full link exports). The choice is kept in build/perm/companions.txt."""
        memo = os.path.join(ROOT, "build", "perm", "companions.txt")
        if os.path.exists(memo):
            for l in open(memo):
                p = l.rstrip("\n").split("\t")
                if p[0] == self.sym and len(p) == 3:
                    self.objs, self.export = [o for o in p[1].split(",") if o], p[2]
                    return
        paths = {}
        for d, _, fs in os.walk(os.path.join(ROOT, "build", "obj")):
            for f in fs:
                paths.setdefault(f.lower(), os.path.join(d, f))
        me = os.path.splitext(os.path.basename(self.path))[0].lower() + ".obj"
        if self.score(tree, [], "") is None and not self.linked:
            return
        sets, objs = [[]], []
        for depth in range(2):
            need = {self.where.get(x, "") for x in re.findall(r"LNK2001.*\((\S+)\)\s*$", self.linked, re.M)}
            more = [paths[o] for o in sorted(need) if o in paths and o != me and paths[o] not in objs]
            if not more:
                break
            objs = objs + more
            sets.append(objs)
            self.score(tree, objs, "")
        jobs = [(o, x) for o in sets for x in ("", "one", "all")]
        res = [(v, len(o), k) for k, (v, (o, x)) in enumerate(zip(pool.map(lambda j: self.score(tree, *j), jobs), jobs)) if v is not None]
        if not res:
            return
        best, _, k = min(res)
        chosen, export = jobs[k]
        print("context: %d with %d objects, exports: %s" % (best, len(chosen), export or "none"), flush=True)
        n = 2
        while len(chosen) > 1 and n <= 2 * len(chosen):  # leave out what does no good
            size = max(1, len(chosen) // n)
            parts = [chosen[a:a + size] for a in range(0, len(chosen), size)]
            res = list(pool.map(lambda q: self.score(tree, [o for o in chosen if o not in q], export), parts))
            drop = [q for v, q in zip(res, parts) if v is not None and v <= best]
            for q in ([sum(drop, [])] if len(drop) > 1 else []) + drop[:1]:
                rest = [o for o in chosen if o not in q]
                v = self.score(tree, rest, export)
                if v is not None and v <= best:
                    chosen, best = rest, v
                    break
            else:
                n *= 2
                if size == 1:
                    break
        print("context: %d with %d objects" % (best, len(chosen)), flush=True)
        self.objs, self.export = chosen, export
        os.makedirs(os.path.dirname(memo), exist_ok=True)
        with open(memo, "a") as f:
            f.write("%s\t%s\t%s\n" % (self.sym, ",".join(chosen), export))

    @staticmethod
    def plain(code, a):
        """Instructions without register numbers, addresses and stack offsets."""
        out = []
        for x in dis(code, a):
            x = re.sub(r"0x8[0-9a-f]{7}", "L", x.split("#")[0].strip())
            m = re.match(r"(\w+) [rf]\d+, (-?\w+)\((r\d+)\)$", x)
            i = re.match(r"(addi|ori) r\d+, (r\d+), (-?\w+)$", x)
            if re.match(r"lis r\d+, -0x", x):
                x = "lis H"
            elif m and (m[3] == "r1" or m[2].startswith("-") or len(m[2]) > 5):
                x = m[1] + (" S" if m[3] == "r1" else " A")
            elif i and (i[2] == "r1" or i[3].startswith("-") or len(i[3]) > 5):
                x = i[1] + (" S" if i[2] == "r1" else " A")
            out.append(re.sub(r"\b([rf])\d+\b", r"\1", x))
        return out

    def set_windows(self, spec):
        for w in spec.split(","):
            a, b = (int(x, 16) for x in w.split("-"))
            self.windows.append(self.plain(self.orig.read(a, b - a), a))

    def window_score(self, code, a):
        ours, k = self.plain(code, a), 0
        for w in self.windows:
            n = len(w)
            k += min(sum(x != y for x, y in zip(ours[i:i + n], w)) for i in range(len(ours) - n + 1))
        return k

    def score(self, tree, objs=None, export=None):
        """Masked differences (None: does not compile)."""
        d = getattr(self.local, "dir", None)
        if d is None:
            with self.lock:
                self.count += 1
                d = self.local.dir = os.path.join(self.dir, "w%d" % self.count)
            os.makedirs(d)
        src = os.path.join(d, os.path.basename(self.path))
        obj = os.path.splitext(src)[0] + ".obj"
        open(src, "wb").write(self.text(tree).encode("latin1"))
        idl = ["/D__IDLIB__"] if os.sep + "idLib" + os.sep in os.path.abspath(self.path) else []
        for f in (obj, os.path.join(d, "t.pe"), os.path.join(d, "t.exe"), os.path.join(d, "t.map")):
            if os.path.exists(f):
                os.remove(f)
        rc, txt = xdk.run("cl", cc.FLAGS + idl + cc.pch_flags(self.path, bool(idl)) + ["/I" + os.path.dirname(os.path.abspath(self.path)), "/Fo" + obj, src], cwd=ROOT, timeout=300)
        if rc:
            self.error = txt
            return None
        rsp = os.path.join(d, "t.rsp")
        objs = self.objs if objs is None else objs
        export = self.export if export is None else export
        open(rsp, "w").write("\n".join('"%s"' % o for o in [obj] + objs))
        extra = ["/EXPORT:" + self.sym] if export == "one" else []
        if export == "all":
            here = {os.path.basename(o).lower() for o in [obj] + objs}
            open(os.path.join(d, "t.def"), "w").write("EXPORTS\n" + "".join("    %s\n" % x for x in sorted(self.exported) if self.where.get(x) in here))
            extra = ["/DEF:t.def"]
        _, self.linked = xdk.run("link", ["/nologo", "/LTCG", "/NODEFAULTLIB", "/FORCE:UNRESOLVED", "/NOENTRY", "/DLL", "/OPT:NOREF", "/OPT:NOICF",
                         "/IGNORE:4006,4088,4102,4197"] + extra + ["/OUT:t.exe", "/MAP:t.map", "@" + rsp], cwd=d, timeout=900)
        if not os.path.exists(os.path.join(d, "t.pe")):
            return None
        img = pe.Image(os.path.join(d, "t.pe"))
        for a, n, s in map_functions(open(os.path.join(d, "t.map"), encoding="latin1").read(), img):
            if s == self.sym:
                if self.windows:
                    return self.window_score(img.read(a, n), a)
                w = self.words(img.read(a, n))
                k = 0
                for o in difflib.SequenceMatcher(None, w, self.theirs, False).get_opcodes():
                    if o[0] != "equal":
                        k += max(o[2] - o[1], o[4] - o[3])
                return k
        return None


def main():
    global KINDS
    a = sys.argv[1:]
    def opt(f, d=None):
        if f in a:
            i = a.index(f)
            v = a[i + 1]
            del a[i:i + 2]
            return v
        return d
    comp = opt("-c", "auto")
    KINDS = tuple(x for k in opt("-k", ",".join(KINDS)).split(",") for x in (FLOW if k == "flow" else (k,)))
    auto = comp == "auto"
    comp = [] if auto else [c for c in comp.split(",") if c and c != "-"]
    n, jobs = int(opt("-n", "2000")), int(opt("-j", str(max(1, (os.cpu_count() or 4) - 3))))
    rng = random.Random(int(opt("-s", "1")))
    export = "one" if "-x" in a else "all" if "-X" in a else ""
    windows, near = opt("-w"), opt("-l")
    outline = "-o" in a
    a = [x for x in a if x not in ("-x", "-X", "-o")]
    s = Search(a[0], a[1], a[2], int(a[3], 16), comp, export)
    if windows:
        s.set_windows(windows)
    if auto:
        with ThreadPoolExecutor(jobs) as ex:
            s.companions(s.tree, ex)
    base = s.score(copy(s.tree))
    one, tries = False, 0
    while base and outline and tries < 25:
        tries += 1
        keep = s.pre, s.post, list(s.objs), dict(s.copies), set(s.out)
        s.score(copy(s.tree))
        names = s.outline(s.tree, one)
        if not names:
            break
        v = s.score(copy(s.tree))
        print("out of line: %s: %s differences" % (" ".join(names), v), flush=True)
        if v is None or v > base:
            s.pre, s.post, s.objs, s.copies = keep[:4]
            if not one:
                s.out = keep[4]
            one = True
            continue
        base = v
    if base is None:
        raise SystemExit("the rewritten source does not build:\n" + getattr(s, "error", "")[:2000])
    print("start: %d differences" % base, flush=True)
    pool = [(base, s.tree, [])]  # versions at the best score
    best, seen, lock = base, set(), threading.Lock()
    stats = {}
    t0 = time.time()

    def trial(seed):
        nonlocal best
        r = random.Random(seed)
        with lock:
            if best == 0:
                return
            sc, tree, hist = r.choice(pool)
        t = copy(tree)
        did = []
        for _ in range(r.choice((1, 1, 1, 2, 2, 3, 4))):
            u = t
            if near:  # one of the statements that contain a given text
                u = ["block", [x for x in t[1] if r.choice(near.split("|")) in show(x)]]
            m = mutate(u, r) if u[1] else None
            if m:
                did.append(m)
        h = hashlib.md5(show(t).encode("latin1")).digest()
        with lock:
            if not did or h in seen:
                return
            seen.add(h)
        try:
            v = s.score(t)
        except Exception as ex:
            v = None
        with lock:
            stats[v] = stats.get(v, 0) + 1
            if v is None or v > best:
                return
            if v < best:
                best = v
                pool.clear()
                print("%6.0fs %5d trials: %d  %s" % (time.time() - t0, sum(stats.values()), v, "+".join(hist + did)), flush=True)
                open(os.path.join(s.dir, "best.txt"), "w").write(show(t, 0))
            if len(pool) < 200:
                pool.append((v, t, hist + did))
            else:
                pool[r.randrange(200)] = (v, t, hist + did)
    with ThreadPoolExecutor(jobs) as ex:
        list(ex.map(trial, [rng.random() for _ in range(n)]))
    print("%d trials in %.0fs, %d did not build; best %d (start %d)" % (sum(stats.values()), time.time() - t0, stats.get(None, 0), best, base))
    for x in os.listdir(s.dir):
        if x != "best.txt":
            shutil.rmtree(os.path.join(s.dir, x), ignore_errors=True)
    if best < base:
        d = difflib.unified_diff(show(s.tree, 0).split("\n"), show(min(pool, key=lambda p: len(p[2]))[1], 0).split("\n"), "before", "best", lineterm="", n=1)
        print("\n".join(d))


if __name__ == "__main__":
    main()
