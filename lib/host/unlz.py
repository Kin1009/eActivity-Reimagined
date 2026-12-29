"""V200SIZE: unpacks what lib/host/lzpack.c packed (the format is described there), as cgos/src/unlz.S does on the calculator."""


def unlz(z, room=None):
    """the bytes; room: how far in front of the packed bytes they are unpacked to. None if they would run into each other"""
    out, i, off = bytearray(), 0, 0

    def more(l, most):
        nonlocal i
        if l == most:
            while z[i] == 255: l += 255; i += 1
            l += z[i]; i += 1
        return l
    while True:
        t = z[i]; i += 1
        l = more(t >> 6, 3)
        out += z[i:i + l]; i += l
        if room is not None and room + i < len(out): return None
        if i >= len(z): return bytes(out)
        c = t & 7
        if c >= 4: off = (z[i] | z[i + 1] << 8) + (c - 4 << 16) + 1; i += 2
        elif c: off = z[i] + (c - 1 << 8) + 1; i += 1
        l = more(t >> 3 & 7, 7) + (3 if c >= 4 else 2)
        if off > len(out): raise ValueError('unlz: a match before the start')
        if l <= off: out += out[len(out) - off:len(out) - off + l]
        else: out += (out[-off:] * (l // off + 1))[:l]
        if room is not None and room + i < len(out): return None
