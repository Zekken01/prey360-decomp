"""Wrap if-blocks whose condition mentions a name in #ifndef <macro> / #endif.

Usage: python tools/guardblock.py <name regex> <macro> <file> [...]
  For each `if ( ... )` line whose condition matches and that the preprocessor does
  not already leave out when <macro> is defined, the whole statement (to its closing brace, or the single
  statement after it) goes inside #ifndef <macro>.
  Lines that still mention the name afterwards (else-if chains, assignments) are listed, to edit by hand.
"""
import re, sys


def excluded_lines(lines, macro):
    """Set of line indexes the preprocessor drops when macro is defined (other conditions: kept)."""
    out, stack = set(), []  # stack of (this branch excluded, any earlier branch taken-known)
    for i, l in enumerate(lines):
        s = l.strip()
        m = re.match(r'#\s*(ifndef|ifdef|if|elif|else|endif)\b(.*)', s)
        if m:
            kind, rest = m.group(1), m.group(2).strip()
            if kind in ('ifndef', 'ifdef', 'if'):
                if kind == 'ifndef' and rest.split()[0:1] == [macro]:
                    stack.append(['x'])
                elif kind == 'ifdef' and rest.split()[0:1] == [macro]:
                    stack.append(['k'])
                elif kind == 'if' and re.match(r'!\s*defined\s*\(\s*%s\s*\)\s*$' % macro, rest):
                    stack.append(['x'])
                else:
                    stack.append(['?'])
            elif kind == 'else' and stack:
                stack[-1][0] = {'x': 'k', 'k': 'x', '?': '?'}[stack[-1][0]]
            elif kind == 'elif' and stack:
                stack[-1][0] = '?' if stack[-1][0] != 'k' else 'x'
            elif kind == 'endif' and stack:
                stack.pop()
            out.add(i) if any(f[0] == 'x' for f in stack) else None
            continue
        if any(f[0] == 'x' for f in stack):
            out.add(i)
    return out


def statement_end(lines, i):
    """Index of the last line of the if statement starting at line i (braces counted from its condition)."""
    depth, seen_open = 0, False
    j = i
    # find the end of the condition (balanced parentheses)
    text = ''
    while True:
        text += lines[j]
        if text.count('(') <= text.count(')') and '(' in text:
            break
        j += 1
    rest = lines[j][lines[j].rfind(')') + 1:]
    if '{' not in rest:
        # single statement on the same line, or the next line
        if rest.strip().rstrip(';').strip():
            return j
        k = j + 1
        while not lines[k].strip():
            k += 1
        if lines[k].strip() == '{':
            j = k
        else:
            while ';' not in lines[k]:
                k += 1
            return k
    for k in range(j, len(lines)):
        for ch in lines[k] if k != j else lines[k][lines[k].rfind(')'):] if lines[k].rfind(')') >= 0 else lines[k]:
            if ch == '{':
                depth += 1
                seen_open = True
            elif ch == '}':
                depth -= 1
                if seen_open and depth == 0:
                    # an else chain continues the statement
                    tail = lines[k][lines[k].rfind('}') + 1:].strip()
                    nxt = lines[k + 1].strip() if k + 1 < len(lines) else ''
                    if tail.startswith('else') or nxt.startswith('else'):
                        seen_open = False
                        continue
                    return k
    raise ValueError('no end for statement at line %d' % (i + 1))


def main():
    pat, macro, files = re.compile(sys.argv[1]), sys.argv[2], sys.argv[3:]
    for f in files:
        raw = open(f, newline='').read()
        nl = '\r\n' if '\r\n' in raw else '\n'
        lines = raw.split(nl)
        changed = 0
        while True:
            ex = excluded_lines(lines, macro)
            hit = None
            for i, l in enumerate(lines):
                if i in ex or not pat.search(l):
                    continue
                s = l.strip()
                if re.match(r'if\s*\(', s):
                    hit = i
                    break
            if hit is None:
                break
            s = lines[hit].strip()
            indent = lines[hit][:len(lines[hit]) - len(lines[hit].lstrip())]
            end = statement_end(lines, hit)
            lines.insert(end + 1, '#endif')
            lines.insert(hit, '#ifndef %s' % macro)
            changed += 1
        ex = excluded_lines(lines, macro)
        left = [i for i, l in enumerate(lines) if i not in ex and pat.search(l)]
        open(f, 'w', newline='').write(nl.join(lines))
        print('%s: %d blocks wrapped' % (f, changed))
        for i in left:
            print('  left %s:%d: %s' % (f, i + 1, lines[i].strip()[:100]))


if __name__ == '__main__':
    main()
