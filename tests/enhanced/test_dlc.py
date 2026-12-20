"""P0019: the game folder's DLC owned and installed, through the game's own product and package callbacks. P0075:
the content enumeration marks content discovered (Content_IsDiscovered's flag), which LiveStorage_ProcessOnlineWAD
waits for (B0158)."""
import struct

import symbols

from unicorn import x86_const as x86

PATCH = "P0019"
BUILDS = ["t6mp_msstore", "t6zm_msstore"]
SEASON_PASS, PERSONALIZATION, BASE = b"9P0H6M2Q1QVM", b"9NFR8RK6RT6S", b"9NFB5MDCWF47"
EXE = r"C:\Games\Black Ops II\t6mp.exe"


def text(mu, address):
    return bytes(mu.mem_read(address, 64)).split(b"\0")[0]


def folder(ctx, season_pass):
    seen = []

    def module_name(_, mu):
        mu.mem_write(mu.reg_read(x86.UC_X86_REG_RDX), (EXE + "\0").encode("utf-16le"))
        mu.reg_write(x86.UC_X86_REG_RAX, len(EXE))

    def attributes(_, mu):
        data = bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RCX), 160))
        path = data[:next(i for i in range(0, len(data), 2) if data[i:i + 2] == b"\0\0")].decode("utf-16le")
        seen.append(path)
        mu.reg_write(x86.UC_X86_REG_RAX, 0x20 if season_pass else 0xFFFFFFFF)
    ctx.imports({"kernel32.dll!GetModuleFileNameW": (module_name, 3),
                 "kernel32.dll!GetFileAttributesW": (attributes, 1)})
    return seen


def check_owned_products(ctx):
    for season_pass in (True, False):
        seen = folder(ctx, season_pass)
        products = []

        def product(mu):
            products.append(text(mu, struct.unpack("<Q", bytes(mu.mem_read(mu.reg_read(x86.UC_X86_REG_RCX), 8)))[0]))
            return 1
        result = ctx.m.call(ctx.enhanced("XStoreQueryAssociatedProductsAsync"), [0, 2, 25, 0], "uint",
                            fakes=ctx.hooks({"Content_OnStoreProduct": product}))
        assert result[0] == 0, result[0]
        assert products == ([SEASON_PASS] if season_pass else []) + [PERSONALIZATION], products
        assert seen and all(p == r"C:\Games\Black Ops II\zone\all\seasonpass.ipak" for p in seen), seen


def check_installed_packages(ctx):
    callback = ctx.original("Content_OnPackage")
    for season_pass, kind, stop, want in (
        (True, 1, False, [SEASON_PASS, PERSONALIZATION]),
        (True, 1, True, [SEASON_PASS]),          # the callback ends the enumeration
        (False, 1, False, [PERSONALIZATION]),
        (True, 0, False, [BASE]),
        (True, 2, False, []),
    ):
        folder(ctx, season_pass)
        packages = []

        def package(mu):
            assert mu.reg_read(x86.UC_X86_REG_RCX) == 0x1234  # the caller's context
            details = mu.reg_read(x86.UC_X86_REG_RDX)
            store_id = struct.unpack("<Q", bytes(mu.mem_read(details + 0x30, 8)))[0]
            packages.append(text(mu, store_id))
            assert struct.unpack("<i", bytes(mu.mem_read(details + 0x10, 4)))[0] == kind
            return 0 if stop else 1
        result = ctx.m.call(ctx.enhanced("XPackageEnumeratePackages"), [kind, 0, 0x1234, callback], "uint",
                            fakes=ctx.hooks({"Content_OnPackage": package}))
        assert result[0] == 0, result[0]
        assert packages == want, (season_pass, kind, packages)


def check_content_discovered(ctx):
    """P0075: discovery ends with the content enumeration (kind 1, Content_Init's second), whatever the callback
    answers; enumerating the game's own package (kind 0) or another kind leaves it alone."""
    flag = symbols.resolve(ctx.build, "s_contentDiscovered")[0]
    callback = ctx.original("Content_OnPackage")
    for season_pass, kind, stop, discovered in (
        (True, 1, False, True), (True, 1, True, True), (False, 1, False, True),
        (True, 0, False, False), (True, 2, False, False),
    ):
        folder(ctx, season_pass)

        def setup(w):
            w.u8(flag, 0)
        result = ctx.m.call(ctx.enhanced("XPackageEnumeratePackages"), [kind, 0, 0x1234, callback], "uint",
                            setup=setup, fakes=ctx.hooks({"Content_OnPackage": lambda mu: 0 if stop else 1}))
        assert result[0] == 0, result[0]
        written = result[2].get(flag)
        assert (written == b"\1") == discovered and (discovered or written in (None, b"\0")), \
            (season_pass, kind, stop, written)


CHECKS = [check_owned_products, check_installed_packages, check_content_discovered]
