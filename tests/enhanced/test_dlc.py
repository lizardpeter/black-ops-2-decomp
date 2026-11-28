"""P0019: the game folder's DLC owned and installed, through the game's own product and package callbacks."""
import struct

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


CHECKS = [check_owned_products, check_installed_packages]
