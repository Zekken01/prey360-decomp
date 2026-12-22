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
        # (retail .text 0x821xxxxx-0x829xxxxx; our links start their code near 0x82080000 or 0x88080000).
        if table and (0x82080000 <= w < 0x82A00000 or 0x88080000 <= w < 0x88A80000):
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


def equal_relaxed(a, b):
    """True when a and b mask the same, except D-form words (addi, loads, stores) that differ only
    in their 16-bit offset and use a register that a lis sets somewhere in the function. Linear
    masking loses track of a lis across branches (a block reached by a jump), so such words are
    address differences too."""
    if len(a) != len(b):
        return False
    ma, mb = mask_words(a), mask_words(b)
    if ma == mb:
        return True
    ra, rb = lis_regs(a), lis_regs(b)
    for i in range(0, len(a) - 3, 4):
        if ma[i:i + 4] == mb[i:i + 4]:
            continue
        x, = struct.unpack_from(">I", a, i)
        y, = struct.unpack_from(">I", b, i)
        if (x ^ y) & 0xFFFF0000 or x >> 26 not in D_BASE:
            return False
        base = (x >> 16) & 31
        if base not in ra or base not in rb:
            return False
    return True
