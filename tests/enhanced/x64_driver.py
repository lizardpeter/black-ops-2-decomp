"""A small C function compiled for Windows x64 and run in the emulator, to act as the exe's own caller of several
functions in one run (Machine.call clears memory between calls). Put it in place with Writer.code."""
import subprocess
import tempfile
from pathlib import Path

_built = {}


def build(source, function, limit=0x1000):
    """(position-independent code, offset of the function in it). The source has no globals and calls nothing by name."""
    code, entries = build_all(source, [function], limit)
    return code, entries[function]


def build_all(source, functions, limit=0x1000, at=0):
    """As build, with several functions to call or jump to: (code, {function: offset}). `at`: where the code will be,
    for a source with tables of its own functions."""
    functions = tuple(functions)
    if (source, functions) not in _built:
        with tempfile.TemporaryDirectory() as tmp:
            src, obj, dll = (Path(tmp) / n for n in ("d.c", "d.obj", "d.dll"))
            src.write_text(source)
            subprocess.run(["clang", "--target=x86_64-pc-windows-msvc", "-O1", "-ffreestanding", "-fno-builtin",
                            "-fno-stack-protector", "-w", "-c", str(src), "-o", str(obj)], check=True)
            subprocess.run(["lld-link", "/dll", "/noentry", "/nodefaultlib", "/merge:.rdata=.text",
                            *(f"/export:{f}" for f in functions),
                            f"/out:{dll}", str(obj)], check=True)
            import pefile
            pe = pefile.PE(str(dll))
            text = next(s for s in pe.sections if s.Name.startswith(b".text"))
            if at:
                pe.relocate_image(at - text.VirtualAddress)
            code = text.get_data()[:text.Misc_VirtualSize]
            _built[source, functions] = code, {e.name.decode(): e.address - text.VirtualAddress
                                                for e in pe.DIRECTORY_ENTRY_EXPORT.symbols}
    code, entries = _built[source, functions]
    assert len(code) <= limit, len(code)
    return code, entries
