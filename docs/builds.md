# Build provenance

The target is the Microsoft Store build (docs/store-build.md). This page covers the reference and related builds.

| Build | Role | PE timestamp (UTC) | CodeView record |
|---|---|---|---|
| `t6mp_msstore` | Store multiplayer, x64: **final target** | 2024-12-10 22:23:11 | `t6mp_msstore.pdb`, `ABBFB2F5-97CF-4E1D-8D20-67833D167727`, age 3 |
| `CoDMPServer_PC` | PC dedicated server, Release: primary reference (PDB + MAP) | 2013-03-11 23:15:45 | `c:\t6\game\pc\CoDMPServer_PC.pdb`, `3C12954B-A78E-4C6E-B4E8-5A8FD595F0DB`, age 51 |
| `CoDMPServer_s_PC` | PC dedicated server, ReleaseShip (PDB + MAP): matcher ground truth, analysed blind | 2013-03-11 23:21:34 | `c:\t6\game\pc\CoDMPServer_s_PC.pdb`, `A9CA5DF4-97BA-42DE-A071-C8F69DBA6EC8`, age 52 |
| `CoDMPServer_XBOX`, `_s_XBOX` | Xbox 360 host server, Release / ship (PDB) | 2013-03-13 01:49:15 / 02:04:03 | `D:\t6\tu8\game\pc\CoDMPServer.pdb` / `CoDMPServer_s.pdb` |
| `CoDMPServer_PS3`, `_s_PS3` | PS3 host server, Release / ship (PDB) | 2013-03-05 21:35:28 / 21:31:26 | `D:\t6\game\pc\CoDMPServer.pdb` / `CoDMPServer_s.pdb` |
| `CoDMPServer_WIIU`, `_s_WIIU` | Wii U host server, Release / ship (PDB) | 2013-01-22 02:51:38 / 21:28:43 | `c:\t6\game\pc\CoDMPServer.pdb` / `CoDMPServer_s.pdb` |
| `CoDMP_X360`, `CoDMP_rd_X360` | Xbox 360 game client, devkit XEX2, release / "rd" (MAP, no PDB) | 2013-09-06 16:35:05 / 2013-09-05 20:05:54 | none (MAP only) |
| `t6mp` | Steam multiplayer (2015), related | 2015-01-30 01:23:23 | `t6mp.pdb`, `DE575CD6-25F4-4C45-81EB-60450E0D2A61`, age 1 |

All servers are Windows x86 exes from the "Server Files [2013-03-11]" drop in R2 (`bo2/exes/`), each with its full
private PDB; only the PC pair also has linker MAPs. The console-host servers ran matches for each console and differ in
platform code; the Xbox 360 host is the newest (title update 8 tree, `D:\t6\tu8`). The PC pair's hashes and identities
agree with `lizardpeter/bo2-pc-server-decompile`'s `config/reference_builds.json`.

## Xbox 360 clients (references with the client's code named)

`CoDMP_X360` and `CoDMP_rd_X360` are the Xbox 360 game client from a 2013-09-07 drop
(`bo2/exes/[X360] Call of Duty Black Ops II [2013-09-07] (PE+MAP)/`), each with its linker MAP. Unlike the servers they
hold the client: the 2013 `CoDMP.map` names about 37,000 functions in 1,831 objects, among them LUI (`LUI_CoD*.obj`,
`LUI_CustomElements_Console.obj`), the gamer profile, `cl_scrn_mp`, `cg_main` and Live/Demonware. The code is
big-endian PowerPC (Xenon), so it serves identification (names and source files for Store functions), never
verification.

- **Container.** The files are XEX2 (development-kit key, basic compression), despite the `.exe` name.
  `tools/fetch_originals.py` keeps the download as `<build>.xex` and writes the PE image to `<build>.exe` with
  `tools/unpack/xex.py`, checking it against `unpacked_sha256`. The image is in memory layout; the unpacker points
  each section header at its address.
- **Analysis.** `tools/pdb/extract.py` writes `map/publics.tsv`; Ghidra imports the image as
  `PowerPC:BE:64:Xenon-32addr` (`ghidra_processor`: the PE loader has no language for machine 0x1F2) and
  `tools/ghidra/ApplyMapNames.java` makes and names every MAP function before analysis.
- **The Xenon language** (`tools/ghidra/xenon/make_language.py`, installed into Ghidra by the workflow). No stock
  Ghidra language decodes the Xenon's VMX128 vector instructions (128 vector registers, opcodes 4 to 6): with
  `PowerPC:BE:64:A2ALT-32addr`, 33,699 of the client's 47,127 VMX128 instructions didn't decode and most of the rest
  decoded as later Power ISA instructions the Xenon doesn't have. The generated language is the stock 64-bit
  PowerPC with AltiVec, its opcodes 4 to 6 reduced to the Xenon's AltiVec set (from Xenia's opcode table; later Power
  ISA additions and other families' extensions there have patterns that would win over VMX128's), plus the 75 VMX128
  instructions with Xenia's encodings and operand roles. Loads and stores (the unaligned left/right forms too),
  logic, select, splats, merges, octet shifts, word permutes, rotate-and-insert and the compares' CR6 update have real
  p-code; the arithmetic is named operations, with AltiVec's names where AltiVec has the operation, as the stock
  language does. Two stock problems are replaced too: `vaddubm`, `vadduhm` and `vsubuhm` are written lane by lane
  with dozens of operand subtables, which overflows the sleigh parser on every encoding (13,855 words in the client
  were undecodable for that alone), so the language defines them on whole registers with real p-code; and the
  non-128 unaligned loads and stores (`lvlx` to `stvrxl`, opcode 31) are added, with the e500 `stvepx`/`stvepxl`
  that sit on two of their encodings left out. `tests/xenon/check_language.py` (CI) checks it against Xenia on the
  2013 client: every VMX128 instruction (47,127) and 300 random encodings of each of the 75 decode as Xenia decodes
  them, as do the replaced constructors' words (14,076) and 200 random encodings of each; the other 2,720,900 words
  decode as the stock language does; and the real p-code, run by an interpreter on random inputs, matches Xenia's
  semantics.
- **Also in R2, not pinned yet:** the same drop's `default_mp.xex`, `CoDSP*`, `CoDMP_fast`, `CoDMP_PixProfile` and
  their MAPs, and a 2012-10-02 drop (`(MAP+XDB)`) whose `.xdb` files are PDBs covering only the Xbox SDK libraries,
  not the game.

## Steam t6mp (related build)

The Steam exe and the PC server were downloaded from R2, hashed, and inspected as PE32 with a preferred image base of `00400000` and linker version 10.00. The downloaded server PDB's GUID and age agree with the executable. The retail executable is the 2015 object in R2. Its hash and CodeView identity identify this specific build.

The server linker MAP supplies symbol names and object files. The retail PE inventory records imports and sections.

| Routine | Server VA | Retail VA |
|---|---|---|
| `ClampChar` | `00761340` | `007043C0` |
| `ClampShort` | `00761360` | `00645340` |
| `Com_HashKey` | `0076B690` | `006F5A40` |
| `ColorIndex` | `0078DB60` | `004017C0` |
| `I_islower` | `0078DF00` | `00444010` |
| `I_isdigit` | `0078DF40` | `006580F0` |

The retail routines use stack-pointer-relative arguments in place of the server's frame-pointer-relative arguments. The matching evidence is the control flow and constants in each body, followed by differential execution of the pinned retail bytes. Both library variants run the same checks against both original builds.

## Retail function entry inventory

`analysis/t6mp/direct-entries.tsv` inventories decoded direct calls within the retail `.text` section to 16-byte-aligned instruction boundaries immediately after `INT3` padding. Each row includes the number of decoded call sites. The scan can miss indirectly reached functions and entries with other alignment or padding. It supplies candidate starts for comparison with the Ghidra inventory.

Regenerate the table with GNU `objdump` and the installed differential test requirements.

```sh
python tools/inventory/retail_calls.py originals/t6mp.exe
python tools/status.py
```

`analysis/t6mp/inventory.tsv` records the Ghidra 12.1.4 function entry addresses and body sizes for the pinned retail executable. The analysis used two CPUs, a 6,200 MiB Java heap, and disabled the x86 Constant Reference Analyzer. The saved project supports independent export and decompilation passes.

Ghidra recovered 24,565 functions. Of those, 18,593 overlap the direct-call scan and 5,972 are additional entries. The 735 direct-call candidates outside the Ghidra inventory remain available for review. All six differentially verified retail routines appear in both tables.

## Retail pseudocode

The Ghidra export in [`analysis/t6mp/pseudocode/`](../analysis/t6mp/pseudocode/) uses the same layout as Ghosts and BO3. Functions without a source-file assignment are grouped by 64 KiB address block under `_unattributed/`. The [function table](../analysis/t6mp/functions.tsv) records the decompiler outcome for every inventory entry.

| Outcome | Functions |
|---|---:|
| Generated C pseudocode | 24,392 |
| Thunks recorded with their targets | 168 |
| Decompiler errors | 5 |

The five failures are marked at their addresses in the generated files. Export validation found exactly one decompiler result for every non-thunk function. These files contain generated analysis. Verified reconstructions are tracked independently in [STATUS.md](../STATUS.md).
