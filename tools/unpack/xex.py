#!/usr/bin/env python3
"""Unpack an Xbox 360 XEX2 executable into the PE image it carries (the "basefile").

    python3 tools/unpack/xex.py IN.xex OUT.exe

An XEX2 file is a big-endian header (magic, module flags, the PE data's offset, the security info's offset, then
(key, value) optional headers) followed by the PE data. Optional header 0x000003FF, the file format info, says how the
PE data is stored:
  - encryption 0 (none) or 1 (AES-128-CBC, IV zero, with the session key: the security info's file key (+0x150)
    decrypted with AES-128-ECB under the console key). Only the development kit key (all zeros) is used here, which
    development builds are signed for; a file that doesn't decrypt to a PE with it is refused.
  - compression 1 ("basic"): after the info's 8 bytes, (data size, zero size) pairs: copy that many bytes, then write
    that many zeros. Compression 0 is the image as is. Compression 2 (LZX) and 3 (delta patches) are refused.
The result is the image as the console maps it at its load address (security info +0x110), sized by the security
info's image size (+4). Its PE headers still describe the original file's layout, so each section header is rewritten
to the image's: PointerToRawData = VirtualAddress, SizeOfRawData = the section's virtual size (to the next section or
the image's end), so a PE loader reads every section where the console maps it.
"""
import struct
import sys

from cryptography.hazmat.primitives.ciphers import Cipher, algorithms, modes

FILE_FORMAT_INFO = 0x000003FF
DEVKIT_KEY = bytes(16)


class XexError(ValueError):
    pass


def unpack(data: bytes) -> bytes:
    magic, _flags, pe_offset, _reserved, security_offset, count = struct.unpack_from(">4sIIIII", data, 0)
    if magic != b"XEX2":
        raise XexError(f"not an XEX2 file (magic {magic!r})")
    headers = dict(struct.unpack_from(">II", data, 24 + 8 * i) for i in range(count))
    if FILE_FORMAT_INFO not in headers:
        raise XexError("no file format info header")
    info = headers[FILE_FORMAT_INFO]
    info_size, encryption, compression = struct.unpack_from(">IHH", data, info)
    image_size = struct.unpack_from(">I", data, security_offset + 4)[0]

    payload = data[pe_offset:]
    if encryption == 1:
        file_key = data[security_offset + 0x150:security_offset + 0x160]
        session = Cipher(algorithms.AES(DEVKIT_KEY), modes.ECB()).decryptor().update(file_key)
        usable = len(payload) - len(payload) % 16
        payload = Cipher(algorithms.AES(session), modes.CBC(bytes(16))).decryptor().update(payload[:usable])
    elif encryption != 0:
        raise XexError(f"unknown encryption type {encryption}")

    if compression == 0:
        image = bytearray(payload[:image_size])
    elif compression == 1:
        image = bytearray()
        pos = 0
        for i in range((info_size - 8) // 8):
            data_size, zero_size = struct.unpack_from(">II", data, info + 8 + 8 * i)
            image += payload[pos:pos + data_size]
            image += bytes(zero_size)
            pos += data_size
    else:
        raise XexError(f"compression type {compression} (2: LZX, 3: delta) isn't supported")

    if image[:2] != b"MZ":
        raise XexError("the PE data doesn't start with MZ (not a development-kit build, or damaged)")
    if len(image) < image_size:
        image += bytes(image_size - len(image))
    image = image[:image_size]
    to_memory_layout(image)
    return bytes(image)


def to_memory_layout(image: bytearray):
    """Point every section header at the section's place in the memory image."""
    pe = struct.unpack_from("<I", image, 0x3C)[0]
    if image[pe:pe + 4] != b"PE\0\0":
        raise XexError("no PE signature")
    sections, = struct.unpack_from("<H", image, pe + 6)
    optional_size, = struct.unpack_from("<H", image, pe + 20)
    table = pe + 24 + optional_size
    headers = []
    for i in range(sections):
        virtual_size, virtual_address = struct.unpack_from("<II", image, table + 40 * i + 8)
        headers.append((i, virtual_address, virtual_size))
    for i, va, vsize in headers:
        following = [h[1] for h in headers if h[1] > va]
        end = min(following) if following else len(image)
        size = min(max(vsize, 1), end - va) if vsize else 0
        struct.pack_into("<II", image, table + 40 * i + 16, size, va if size else 0)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    image = unpack(open(sys.argv[1], "rb").read())
    open(sys.argv[2], "wb").write(image)
    print(f"{sys.argv[2]}: {len(image):#x} bytes")


if __name__ == "__main__":
    main()
