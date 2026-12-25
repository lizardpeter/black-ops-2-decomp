"""P0191: the setting that picks the renderer (enhanced/qcommon/renderer_choice.cpp).

r_renderer is kept, and the menu is told which renderers the DLL has and which one runs. The loader's mark of a start
goes after 30 drawn frames and not before; a setting the loader passed over follows to the renderer that runs. A build
with one renderer in it touches no file and lists none.
"""
import struct

from unicorn import x86_const as x86

from harness import OBJECTS

BUILDS = ["t6mp_msstore", "t6zm_msstore"]
PATCH = "P0191"
DVAR, AVAILABLE = OBJECTS + 0x100, OBJECTS + 0x200


def text(mu, va, step=1):
    out = ""
    while (c := bytes(mu.mem_read(va + step * len(out), step))) != b"\0" * step:
        out += c.decode("latin1" if step == 1 else "utf-16-le")
    return out


def run(ctx, available, saved, frames):
    memory, events = {}, []
    arg = lambda mu, i: mu.reg_read([x86.UC_X86_REG_RCX, x86.UC_X86_REG_RDX, x86.UC_X86_REG_R8, x86.UC_X86_REG_R9][i])

    def imported(value, event=None):
        def fn(m, mu):
            if event:
                event(mu)
            mu.reg_write(x86.UC_X86_REG_RAX, value)
        return fn

    def path(m, mu):
        name = "C:\\game\\t6_enhanced.dll"
        mu.mem_write(arg(mu, 1), name.encode("utf-16-le") + b"\0\0")
        mu.reg_write(x86.UC_X86_REG_RAX, len(name))
    ctx.imports({"kernel32.dll!GetModuleHandleW": (imported(0x180000000), 1),
                 "kernel32.dll!GetProcAddress": (imported(AVAILABLE if available else 0), 2),
                 "kernel32.dll!GetModuleFileNameW": (path, 3),
                 "kernel32.dll!DeleteFileW": (imported(1, lambda mu: events.append(("delete", text(mu, arg(mu, 0), 2)))), 1)})

    def register(mu):
        events.append((text(mu, arg(mu, 0)), arg(mu, 1) & 0xFFFFFFFF))
        mu.reg_write(x86.UC_X86_REG_RAX, DVAR)
    hooks = ctx.hooks({"_Dvar_RegisterInt": register,
                       "_Dvar_RegisterString": lambda mu: events.append((text(mu, arg(mu, 0)), text(mu, arg(mu, 1)))),
                       "Dvar_GetInt": lambda mu: mu.reg_write(x86.UC_X86_REG_RAX, saved),
                       "Dvar_SetInt": lambda mu: events.append(("set", arg(mu, 1) & 0xFFFFFFFF))})

    def call(name):
        def setup(w):
            for address, value in memory.items():
                w.write(address, value)
            w.write(AVAILABLE, struct.pack("<I", available))
        got = ctx.m.call(ctx.enhanced(name), [], "void", setup, hooks)
        assert not (isinstance(got[0], str) and got[0]), got[0]
        memory.update({a: v if isinstance(v, bytes) else bytes([v]) for a, v in got[2].items()})
    call("Renderer_RegisterChoice")
    for _ in range(frames):
        call("Renderer_FrameDone")
    return events


def check_choice(ctx):
    mark = ("delete", "C:\\game\\t6_enhanced.starting")
    registered = lambda listed: [("r_renderer", 0), ("r_renderers", listed), ("r_rendererRunning", "0")]
    assert run(ctx, 0b011, 0, 30) == registered("0 1")
    assert run(ctx, 0b011, 0, 35) == registered("0 1") + [mark]
    assert run(ctx, 0b111, 1, 35) == registered("0 1 2") + [mark, ("set", 0)]
    assert run(ctx, 0, 1, 35) == registered("")


CHECKS = [check_choice]
