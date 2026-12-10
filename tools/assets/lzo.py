#!/usr/bin/env python3
"""LZO1X decompression, for image packs (docs/assets/images.md): the game links LZO-Professional 2.02
(lzopro_lzo1x_decompress, server 00A72B70; the Store exe carries the same library's copyright string), and LZO1X's
compressed format is one stream of instructions whatever compressor wrote it. This follows the format as
lzo1x_d.ch decodes it, with every bound checked (the "safe" decoder): a malformed stream raises rather than reading
or writing out of range.
"""


class LzoError(ValueError):
    pass


def decompress(src, max_out=None):
    """The bytes a complete LZO1X stream decodes to. Raises LzoError on a malformed stream, on output beyond
    max_out, and when input is left over after the end marker."""
    out = bytearray()
    n = len(src)
    ip = 0

    def byte():
        nonlocal ip
        if ip >= n:
            raise LzoError('input overrun')
        b = src[ip]
        ip += 1
        return b

    def literals(count):
        nonlocal ip
        if ip + count > n:
            raise LzoError('input overrun')
        if max_out is not None and len(out) + count > max_out:
            raise LzoError('output overrun')
        out.extend(src[ip:ip + count])
        ip += count

    def copy_match(dist, count):
        start = len(out) - dist
        if start < 0:
            raise LzoError('lookbehind overrun')
        if max_out is not None and len(out) + count > max_out:
            raise LzoError('output overrun')
        for i in range(count):          # byte by byte: a match may overlap what it writes
            out.append(out[start + i])

    def run_length(t, bias):
        """A zero length field extends by 255 per zero byte, then the next byte plus bias."""
        if t:
            return t
        while True:
            b = byte()
            if b:
                return t + bias + b
            t += 255

    state = 'first'
    t = 0
    if n and src[0] > 17:
        t = byte() - 17
        if t < 4:
            state = 'match_next'
        else:
            literals(t)
            state = 'first_literal_run'
    else:
        state = 'loop'
    while True:
        if state == 'loop':
            t = byte()
            if t >= 16:
                state = 'match'
                continue
            literals(run_length(t, 15) + 3)
            state = 'first_literal_run'
        if state == 'first_literal_run':
            t = byte()
            if t >= 16:
                state = 'match'
                continue
            # a match of 3 right after a literal run: distance 1 + 0x800 + (t >> 2) + (next << 2)
            copy_match(1 + 0x800 + (t >> 2) + (byte() << 2), 3)
            state = 'match_done'
        if state == 'match':
            if t >= 64:                        # M2: 3-8 bytes within 2 KiB
                dist = 1 + ((t >> 2) & 7) + (byte() << 3)
                copy_match(dist, (t >> 5) - 1 + 2)
            elif t >= 32:                      # M3: within 16 KiB
                count = run_length(t & 31, 31)
                lo, hi = byte(), byte()
                copy_match(1 + (lo >> 2) + (hi << 6), count + 2)
            elif t >= 16:                      # M4: within 48 KiB, or the end marker
                count = run_length(t & 7, 7)
                lo, hi = byte(), byte()
                dist = ((t & 8) << 11) + (lo >> 2) + (hi << 6)
                if dist == 0:                  # end of stream
                    if ip != n:
                        raise LzoError('input not consumed' if ip < n else 'input overrun')
                    return bytes(out)
                copy_match(dist + 0x4000, count + 2)
            else:                              # M1: 2 bytes within 1 KiB, after a match
                copy_match(1 + (t >> 2) + (byte() << 2), 2)
            state = 'match_done'
        if state == 'match_done':
            # the low two bits of the instruction's last offset byte: 0-3 literals follow
            t = src[ip - 2] & 3
            if t == 0:
                state = 'loop'
                continue
            state = 'match_next'
        if state == 'match_next':
            literals(t)
            t = byte()
            state = 'match'
