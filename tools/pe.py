"""Minimal reader for Xbox 360 PE images (big-endian PowerPC code, little-endian PE headers).

Works on both the decrypted retail image (sections at raw offset == RVA) and
images our linker writes (normal file layout).
"""
import struct


class Section:
    def __init__(self, name, rva, vsize, raw, rsize):
        self.name, self.rva, self.vsize, self.raw, self.rsize = name, rva, vsize, raw, rsize


class Image:
    def __init__(self, path):
        self.path = path
        self.data = open(path, "rb").read()
        d = self.data
        pe, = struct.unpack_from("<I", d, 0x3C)
        nsec, = struct.unpack_from("<H", d, pe + 6)
        optsz, = struct.unpack_from("<H", d, pe + 20)
        oh = pe + 24
        self.image_base, = struct.unpack_from("<I", d, oh + 28)
        self.dirs = [struct.unpack_from("<II", d, oh + 96 + 8 * i) for i in range(16)]
        self.sections = []
        st = oh + optsz
        for i in range(nsec):
            s = d[st + 40 * i: st + 40 * i + 40]
            name = s[:8].rstrip(b"\0").decode("latin1")
            vsize, rva, rsize, raw = struct.unpack_from("<IIII", s, 8)
            self.sections.append(Section(name, rva, vsize, raw, rsize))
        # The decrypted retail dump is a memory image: every section sits at its RVA, while
        # the section headers keep their file offsets. A linker-written file ends exactly
        # at its last section's raw data.
        self.memory_layout = len(d) != max(s.raw + s.rsize for s in self.sections)

    def off(self, va):
        rva = va - self.image_base
        if self.memory_layout:
            return rva
        for s in self.sections:
            if s.rva <= rva < s.rva + max(s.vsize, s.rsize):
                return s.raw + (rva - s.rva)
        raise ValueError("va %08x not in any section" % va)

    def va(self, off):
        """File offset to VA."""
        if self.memory_layout:
            return self.image_base + off
        for s in self.sections:
            if s.raw <= off < s.raw + s.rsize:
                return self.image_base + s.rva + (off - s.raw)
        return None

    def read(self, va, n):
        o = self.off(va)
        return self.data[o:o + n]

    def u32(self, va):
        return struct.unpack(">I", self.read(va, 4))[0]

    def section(self, name):
        return [s for s in self.sections if s.name == name]

    def functions(self):
        """(start VA, length in bytes) for every .pdata entry, sorted by address."""
        rva, size = self.dirs[3]  # exception directory = .pdata
        out = []
        if not rva:
            return out
        base = self.off(self.image_base + rva)
        for i in range(size // 8):
            start, info = struct.unpack_from(">II", self.data, base + 8 * i)
            if start == 0:
                continue
            out.append((start, ((info >> 8) & 0x3FFFFF) * 4))
        out.sort()
        return out
