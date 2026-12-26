"""Longest rising run, shared by strorder.py and order06.py."""
import bisect


def rising(v):
    """indices of the longest rising run"""
    t, at, back = [], [], [-1] * len(v)
    for i, x in enumerate(v):
        j = bisect.bisect_left(t, x)
        if j == len(t): t.append(x); at.append(i)
        else: t[j] = x; at[j] = i
        back[i] = at[j - 1] if j else -1
    out, i = set(), at[-1] if at else -1
    while i >= 0: out.add(i); i = back[i]
    return out
