#!/usr/bin/env python3
"""IWI images, version 27: what a streamed image part decompresses to and what a loose `images/<name>.iwi` holds
(docs/assets/images.md). Every rule here is the Store's own loader: 14076F1D0 reads the header and the size table,
14076F070 maps the format, 14076EE90 (block formats) and 14076ECC0 (the others) lay out the data.

Header (0x40 bytes): `IWi`, version 0x1B, format u8 (+4), flags u8 (+5), width, height, depth u16 (+6, +8, +0xA),
then at +0x20 eight sizes: the file's size with 0, 1, ... 7 top mips left out (the loader reads up to the one its
picmip needs). The data follows the header, the smallest mip first; within a mip, each face (6 for a cube map,
`depth` for a 3D image, else 1) in order.
"""
import struct

HEADER = 0x40
VERSION = 0x1B
FLAG_NO_MIPS, FLAG_CUBE, FLAG_3D = 0x2, 0x4, 0x8

# IWI format -> (DXGI_FORMAT, bytes per 4x4 block or None, bytes per pixel or None): 14076F070
FORMATS = {
    0x01: (0x1C, None, 4),      # R8G8B8A8_UNORM
    0x05: (0x41, None, 1),      # A8_UNORM
    0x0B: (0x47, 8, None),      # BC1_UNORM
    0x0C: (0x4A, 16, None),     # BC2_UNORM
    0x0D: (0x4D, 16, None),     # BC3_UNORM
    0x0E: (0x53, 16, None),     # BC5_UNORM
    0x13: (0x0A, 128, None),    # R16G16B16A16_FLOAT, laid out by the block path as 128 bytes per 4x4
}
DXGI_NAMES = {0x0A: 'R16G16B16A16_FLOAT', 0x1C: 'R8G8B8A8_UNORM', 0x41: 'A8_UNORM', 0x47: 'BC1_UNORM',
              0x4A: 'BC2_UNORM', 0x4D: 'BC3_UNORM', 0x53: 'BC5_UNORM'}


class IwiError(ValueError):
    pass


def level_count(flags, w, h, d):
    """14076EE90: one level when flags has 2, else one more than the doublings to reach the largest side."""
    if flags & FLAG_NO_MIPS:
        return 1
    n, s = 1, 1
    while s < w or s < h or s < d:
        s *= 2
        n += 1
    return n


def mip_size(fmt, w, h):
    _, block, pixel = FORMATS[fmt]
    if block:
        return ((w + 3) >> 2) * ((h + 3) >> 2) * block
    return w * h * pixel


def parse(data):
    """{format, dxgi, flags, width, height, depth, faces, levels, sizes, mips: [{level, face, width, height, offset,
    size}]} with the data offsets inside `data`, largest mip first. Checks that the layout fills the file exactly."""
    if len(data) < HEADER or data[:3] != b'IWi':
        raise IwiError('not an IWI')
    if data[3] != VERSION:
        raise IwiError(f'IWI version {data[3]}, expected {VERSION}')
    fmt, flags = data[4], data[5]
    w, h, d = struct.unpack_from('<3h', data, 6)
    sizes = list(struct.unpack_from('<8I', data, 0x20))
    if fmt not in FORMATS:
        raise IwiError(f'IWI format {fmt:#x} has no case in the loader (14076F070)')
    faces = 6 if flags & FLAG_CUBE else (d if flags & FLAG_3D else 1)
    levels = level_count(flags, w, h, d)
    mips = []
    p = HEADER
    for level in range(levels - 1, -1, -1):          # smallest first, as 14076EE90 walks them
        mw, mh = max(1, w >> level), max(1, h >> level)
        size = mip_size(fmt, mw, mh)
        for face in range(faces):
            mips.append({'level': level, 'face': face, 'width': mw, 'height': mh, 'offset': p, 'size': size})
            p += size
    if p != sizes[0] or p != len(data):
        raise IwiError(f'layout ends at {p:#x}; the header says {sizes[0]:#x}, the data is {len(data):#x}')
    mips.sort(key=lambda m: (m['level'], m['face']))
    return {'format': fmt, 'dxgi': FORMATS[fmt][0], 'flags': flags, 'width': w, 'height': h, 'depth': d,
            'faces': faces, 'levels': levels, 'sizes': sizes, 'mips': mips}
