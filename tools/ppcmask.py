"""Mask address-dependent bits of Xenon PowerPC code so code linked at different
addresses compares equal.

The retail dump carries no usable base relocations, so masking is by pattern:
  - b / bl (opcode 18): the 24-bit target field.
  - lis rX,hi (addis rX,0,hi): the immediate, and rX is then an address register.
  - D-form loads/stores/addi whose base register is an address register: the
    16-bit displacement. addi rY,rX,lo keeps rY an address register.
Any other write to an address register ends its tracking. Integer constants
built with lis are masked too: this loses a little precision, never matches.
"""
import struct

# D-form opcodes whose rA is a base register: addi, lwz, lwzu, lbz, lbzu, stw, stwu, stb, stbu,
# lhz, lhzu, lha, lhau, sth, sthu, lmw, stmw, lfs, lfsu, lfd, lfdu, stfs, stfsu, stfd, stfdu
D_BASE = {14, 32, 33, 34, 35, 36, 37, 38, 39, 40, 41, 42, 43, 44, 45, 46, 47, 48, 49, 50, 51, 52, 53, 54, 55}
LOADS_GPR = {32, 33, 34, 35, 40, 41, 42, 43, 46}  # write rD (a GPR)
DS_BASE = {58, 62}  # ld/std family (DS-form): low 2 bits are sub-opcode
# Opcode 31 extended opcodes. Compares, traps, cache ops, sync, mtspr/mtcrf and plain indexed stores write
# no GPR (bits 21-25 hold a CR field or the stored register); store-with-update writes rA; logical ops
# write rA from rS.
X31_NOWRITE = {0, 32, 4, 68, 54, 86, 278, 246, 1014, 598, 854, 467, 144, 146, 178, 210, 242, 151, 215, 407,
               663, 727, 149, 918, 662, 231, 487, 135, 167, 199, 983, 181 - 32, 150, 214, 470, 982, 758}
X31_UPDATE_RA = {183, 247, 439, 695, 759, 181}
X31_RA_DEST = {28, 60, 124, 284, 316, 412, 444, 476, 24, 536, 792, 824, 922, 954, 26, 27, 539, 794, 413,
               58, 986}


def mask_words(code):
    n = len(code) // 4
    words = list(struct.unpack(">%dI" % n, code[:n * 4]))
    out = []
    addr = set()
    table = False
    for w in words:
        # Switch jump tables sit in the code right after their bctr: absolute code addresses
        # (retail .text 0x821xxxxx-0x829xxxxx; our links start their code near 0x82080000 or 0x88000000).
        if table and (0x82080000 <= w < 0x82A00000 or 0x88000000 <= w < 0x88A80000):
            out.append(0)
            continue
        table = w == 0x4E800420  # bctr
        op = w >> 26
        rd = (w >> 21) & 31
        ra = (w >> 16) & 31
        m = w
        if op == 18:
            m = w & 0xFC000003
        elif op == 15 and ra == 0:  # lis
            m = w & 0xFFFF0000
            addr.add(rd)
        elif op == 24 and rd in addr:  # ori rA,rS,lo: low half of a lis/ori address (rS is bits 21-25)
            m = w & 0xFFFF0000
            addr.add(ra)
        elif op in D_BASE and ra in addr:
            m = w & 0xFFFF0000
            if op == 14:
                addr.add(rd)
            elif op in LOADS_GPR or op in (33, 35, 41, 43, 47):
                addr.discard(rd) if rd != ra else None
        elif op in DS_BASE and ra in addr:
            m = w & 0xFFFF0003
            if op == 58:
                addr.discard(rd)
        else:
            # Anything else that writes rd/ra ends tracking for it (approximate: X-form ALU ops write rA
            # for logical ops, rD for arithmetic). Drop both to stay conservative.
            if op in (14, 15, 7, 8, 12, 13) or op in LOADS_GPR:
                addr.discard(rd)
            elif op == 31:
                xo = (w >> 1) & 0x3FF
                rb = (w >> 11) & 31
                if xo in X31_NOWRITE:
                    pass
                elif xo in X31_UPDATE_RA:  # store with update: rA = rA + rB
                    addr.discard(ra)
                elif xo in X31_RA_DEST:  # logical ops: rA is written, rS (bits 21-25) is a source
                    if xo == 444 and rd == rb and rd in addr:  # mr rA,rS keeps an address
                        addr.add(ra)
                    else:
                        addr.discard(ra)
                else:
                    addr.discard(rd)
            elif op in (25, 26, 27, 28, 29, 21, 20, 23, 30):
                addr.discard(ra)
        if op == 19 and (w & 0x7FE) == 0x20 and (w >> 21) == 0x294:  # blr ends a function
            addr.clear()
        out.append(m)
    return struct.pack(">%dI" % len(out), *out)


def lis_regs(code):
    """Registers that some lis in code sets (flow-insensitive)."""
    regs = set()
    for i in range(0, len(code) - 3, 4):
        w, = struct.unpack_from(">I", code, i)
        if w >> 26 == 15 and (w >> 16) & 31 == 0:
            regs.add((w >> 21) & 31)
    return regs


# Indexed float and vector loads and stores: the register field is an FPR or VR
X31_FLOAT = {535, 567, 599, 631, 663, 695, 727, 759, 983, 6, 7, 38, 39, 71, 103, 135, 167, 199, 231, 359, 487,
             519, 551, 647, 679, 775, 807, 903, 935}


def written(w):
    """The GPR an instruction writes, or None."""
    op, rd, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    if op in (14, 15, 7, 8, 12, 13, 58) or op in LOADS_GPR:
        return rd
    if op in (20, 21, 23, 24, 25, 26, 27, 28, 29, 30):
        return ra
    if op in (37, 39, 45, 49, 51, 53, 55) or op == 62 and w & 3 == 1:  # stores and float loads with update
        return ra
    if op == 31:
        xo = (w >> 1) & 0x3FF
        if xo in (567, 631, 695, 759):
            return ra
        if xo in X31_NOWRITE or xo in X31_FLOAT:
            return None
        return ra if xo in X31_UPDATE_RA or xo in X31_RA_DEST else rd
    return None


def step(w, regs):
    """regs (a set of registers that hold an address) after instruction w. A call changes nothing here:
    link-time code generation knows which registers the callee leaves alone and keeps addresses in them."""
    op, rs, ra = w >> 26, (w >> 21) & 31, (w >> 16) & 31
    slot = (ra, w & 0xFFFF)   # an address the compiler spilled to the stack (r31: frame pointer)
    if op == 36 and ra in (1, 31):
        return regs | {slot} if rs in regs else regs - {slot}
    r = written(w)
    if r is None:
        return regs
    if op == 32 and slot in regs:
        return regs | {r}
    keeps = (op == 15 and ra == 0 or op == 14 and ra in regs or op == 24 and rs in regs
             or op == 31 and (w >> 1) & 0x3FF == 444 and rs == (w >> 11) & 31 and rs in regs)
    if keeps:
        return regs | {r}
    return regs - {r} if r in regs else regs


def mask_flow(code):
    """Like mask_words for one whole function, but follows branches: a register holds an address where
    every path to that point leaves one in it."""
    n = len(code) // 4
    words = struct.unpack(">%dI" % n, code[:n * 4])
    # Jump table words after a bctr, and the successors of each instruction.
    table, i = set(), 0
    while i < n:
        if words[i] == 0x4E800420:
            i += 1
            while i < n and (0x82080000 <= words[i] < 0x82A00000 or 0x88000000 <= words[i] < 0x88A80000):
                table.add(i)
                i += 1
        else:
            i += 1
    start = {0}
    jumps = {}
    start |= {i + 1 for i in table if i + 1 not in table}   # the first case follows the table
    for i, w in enumerate(words):
        if i in table or w & 1:
            continue
        op, d = w >> 26, None
        if op == 16:
            d = (w & 0xFFFC) - ((w & 0x8000) << 1)
        elif op == 18:
            d = (w & 0x3FFFFFC) - ((w & 0x2000000) << 1)
        if d is not None and 0 <= i + d // 4 < n:
            jumps[i] = i + d // 4
            start.add(i + d // 4)
            start.add(i + 1)
        elif op in (16, 18) or op == 19:
            start.add(i + 1)
    known = {0: frozenset()}
    switch = None   # state at the last bctr: a block nothing else reaches is one of its cases
    work, seen_tables = [0], set()
    order = sorted(b for b in start if b < n)
    ends = {b: (order[k + 1] if k + 1 < len(order) else n) for k, b in enumerate(order)}
    state = {}

    def flow(b, regs):
        for i in range(b, ends[b]):
            if i in table:
                continue
            state[i] = regs
            regs = step(words[i], regs)
        return regs

    def reach(b, regs):
        if b >= n or b in table:
            return
        old = known.get(b)
        new = regs if old is None else old & regs
        if old is None or new != old:
            known[b] = frozenset(new)
            work.append(b)
    while True:
        while work:
            b = work.pop()
            regs = frozenset(flow(b, known[b]))
            i = ends[b] - 1
            while i in table and i > b:
                i -= 1
            w = words[i]
            if i in jumps:
                reach(jumps[i], regs)
            if w == 0x4E800420:
                switch = regs
            elif not (w >> 26 == 18 and not w & 1 or w == 0x4E800020):
                reach(ends[b], regs)
        rest = [b for b in order if b not in known and b not in table]
        if not rest:
            break
        # nearest bctr above it, if any
        b = rest[0]
        prev = [i for i in range(b) if words[i] == 0x4E800420 and i in state]
        reach(b, step(words[prev[-1]], state[prev[-1]]) if prev else frozenset())
    out = []
    for i, w in enumerate(words):
        if i in table:
            out.append(0)
            continue
        op, ra, rd = w >> 26, (w >> 16) & 31, (w >> 21) & 31
        regs = state.get(i, ())
        if op == 18:
            w &= 0xFC000003
        elif op == 15 and ra == 0:
            w &= 0xFFFF0000
        elif op == 24 and rd in regs or op in D_BASE and ra in regs:
            w &= 0xFFFF0000
        elif op in DS_BASE and ra in regs:
            w &= 0xFFFF0003
        out.append(w)
    return struct.pack(">%dI" % n, *out)


def equal_relaxed(a, b):
    """True when a and b, both whole functions, differ only in addresses. mask_words() is linear and
    loses track of an address that is still in its register in a block reached by a jump."""
    if len(a) != len(b):
        return False
    return mask_words(a) == mask_words(b) or mask_flow(a) == mask_flow(b)
