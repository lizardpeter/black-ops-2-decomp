# Working in black-ops-2-decomp

Decompilation of Call of Duty: Black Ops II (T6). The final target is the **Microsoft Store build** (x64, `kind =
"retail"` in `target.toml`), multiplayer (`t6mp_msstore`) first. The PC and console-host dedicated servers (x86, full
PDBs) are the references; the 2015 Steam `t6mp.exe` (x86) is a `related` helper. The layout and method follow
`lizardpeter/ghosts-decomp` and `lizardpeter/black-ops-3-decomp`; this repo owns its copy of the tools.

## The one rule: generated vs authored

| Kind | Where | Who writes it |
|---|---|---|
| **Generated** | `analysis/<build>/`, `STATUS.md` | Only the scripts in `tools/` (and the Ghidra workflow). Never hand-edit. |
| **Authored** | `src/`, `include/`, `enhanced/`, `reconstructed_dlls/`, `tests/`, `docs/`, `records/` | People and agents. |
| **Upstream** | `external/` (except `external/config/`) | Copied by `tools/external/vendor.py`. Never edit; CI compares every file with upstream's. |

If a generated file is wrong, fix the script that wrote it and re-run. Don't patch the output.

| Path | Responsibility |
|---|---|
| `target.toml` | Every original build: kind, architecture, R2 keys, SHA-256, PDB identity, `analyze` flag |
| `analysis/<build>/` | PE inventory (`pe.json`, x64 `pdata.tsv`), PDB/MAP tables (`pdb/`, `map/`), Ghidra exports (`ghidra/`, saved project split under 100 MB), `functions.tsv`, `pseudocode/`, `disasm/`, `match/`, `logs/` |
| `src/`, `include/` | Faithful behaviour, including original quirks |
| `enhanced/` | Overrides for intentional improvements, same layout as `src/`; a function defined there replaces the faithful one in the enhanced build |
| `runtime/` | What puts the enhanced build into the game: the loader (`runtime/loader`, `XINPUT1_4.dll`); built with `tools/build_runtime.py` (docs/enhanced-build.md) |
| `records/` | `functions.tsv` (status), `names.tsv` (identifications in builds without symbols), `bugs.tsv`, `patches.tsv`, `library.tsv` (functions from `external/`'s libraries) |
| `tests/differential/` | Reconstructions against the original code under Unicorn, x86 or x64 (`harness.py`, `run.py`, cases in `test_*.py`) |
| `tests/replay/` | Store reconstructions against the original natively: the mapped exe and the `src/` files built for the host, side by side (`replay.py`, `run.py`, `verify_*.py` with their `*_probe.cpp`) |
| `tools/assets/`, `tests/assets/`, `docs/assets*` | Asset formats for the Forge importer: reference readers, their tests, and the per-kind docs (`docs/assets.md` has the rules and the inventory) |
| `tools/` | Fetching, inventory, PDB extraction, Ghidra scripts, matching, the hybrid-link build (`build_recon.py`, `symbols.py`, `recon/`), status and graph generation |
| `enhanced/gfx_vk/`, `tools/shaders/`, `tests/vulkan/` | The Vulkan renderer (docs/vulkan-renderer.md): its code (built only with `tools/build_recon.py --vulkan`), the shader tools (extraction from zones, census, the reference interpreter `sm4.py`) and the host tests that run on a Vulkan device. `analysis/<build>/d3d/` (every Direct3D call in the exe, `tools/inventory/store_d3d_calls.py`) and `analysis/<build>/shaders/` are generated |
| `external/`, `tools/external/` | The open-source libraries linked into the Store exes, at the versions the exes contain (docs/external-libraries.md). Don't reconstruct a library function in `src/`: link the library's |
| `reconstructed_dlls/`, `tools/dlls/` | Authored, evidence-based source reconstructions of the original XCurl/Bink code, with hash-pinned fetch/inventory utilities; no vendor binary blobs or unverified drop-in replacements (see `docs/dll-reconstruction.md`) |

## Addresses

Upper-case hexadecimal without `0x`, zero-padded to at least eight digits: x86 builds at 0x00400000 read `0078DCF0`,
x64 builds at 0x140000000 read `1407B51D0`. Every tool uses that form. Server addresses apply to the server build only.

## Builds

- **Store (target):** `t6mp_msstore`, `t6zm_msstore`, `t6sp_msstore`. VS2019 16.11, LTCG, GDK, no Arxan, no Steam,
  no relocations. See `docs/store-build.md`.
- **References:** `CoDMPServer_PC` (PDB + MAP, primary) and its ship build `CoDMPServer_s_PC` (analysed blind: the
  matcher's ground truth), plus the Xbox 360, PS3 and Wii U host servers (PDBs). VS2010, x86. See `docs/builds.md`.
- **Client references:** `CoDMP_X360`, `CoDMP_rd_X360`: the Xbox 360 game client (PowerPC, XEX2, MAP only), for names
  and source files of client code the servers lack. See `docs/builds.md`.
- **Related:** `t6mp`, the 2015 Steam exe, fully analysed.

## Function status ladder

`located → named → typed → decompiled → compiles → matches → integrated`

- `located`: entry and size known (`.pdata` gives every non-leaf x64 function; Ghidra the rest)
- `named`: original name known (PDB/MAP, or a recorded identification in `records/names.tsv`)
- `typed`: original prototype known
- `decompiled` / `compiles`: authored source exists / builds in CI
- `matches`: passes `tests/differential/run.py --build <build>` against that build's original code, or, for the Store
  build, the native replay tests (`tests/replay/run.py`, see `tests/replay/replay.py`), which run the same `src/` file
  beside the original in one process. For Store Zombies and Campaign, a function that is the same code as a Store MP
  one that `matches` is carried over by `tools/match/twins.py`, which proves it from the two exes and the two builds'
  object files (`docs/matching.md`). Optimised builds
  won't byte-match; the test compares behaviour. CI fails if `records/functions.tsv` claims `matches` for a function
  that doesn't pass.
- `integrated`: linked into the runnable reconstruction

`STATUS.md` and the `re_t6` graph import set are computed from `analysis/` and `records/` (`python tools/status.py`,
`python tools/graph/sync.py`). Don't track progress anywhere else.

## Identifications

Every cross-build identification in `records/names.tsv` records its method, evidence and confidence. Never match on
address position across differently linked builds. Methods: `string`, `constant`, `named`, `callee`, `caller`
(`tools/match/match.py`), `behaviour+differential` (`tools/match/behaviour.py`, for small leaves with no anchor),
`semantic+differential` (by reading). See `docs/matching.md`.

## Faithful and enhanced

`src/` is original behaviour, bugs included. The enhanced build (`tools/build_recon.py --enhanced`) compiles
`enhanced/` with `src/`; a function defined in `enhanced/` replaces the faithful one, and each change is recorded in
`records/patches.tsv`. Planned improvements live in `docs/roadmap.md`. Never fix a bug in `src/`; record it in
`records/bugs.tsv` (the enhanced build's fix queue: anything in the original worth fixing or improving, not only
outright bugs) and fix it in `enhanced/`.

## Rules for every change

These apply to every agent and every patch. Work that skips them is merged only after it's fixed.

1. **Named fields, not raw offsets.** Read a structure through its fields. Name them from the server PDB
   (`analysis/CoDMPServer_PC/pdb/types.h`) and lay them out at the build's own offsets, checked by `static_assert`
   (e.g. `GfxCmdBufState` in `include/gfx_d3d/r_state_store.h`). Pad what isn't known yet; don't invent field names.
   Extend an existing definition instead of adding a second one; raw offsets are for structures with no mapped layout
   yet, and say so beside them.
2. **File what you reproduce.** Anything odd that a faithful reconstruction keeps (a missing check, a busy wait, a
   limit, behaviour that differs from the server) gets a row in `records/bugs.tsv` in the same patch, and a comment at
   the code pointing to it.
3. **Say when a name is made up.** In `records/names.tsv`, a name with no symbol behind it starts its note with
   `name made up` and names the server function it corresponds to, if any. Confidence is about the identification,
   not the name.
4. **CI runs every test.** A new test script is added to a workflow in the same patch (`check.yml`, or
   `store-replay.yml` for `tests/verify_store_*.py` scripts that replay all three Store exes). A record can't cite a
   test that CI doesn't run.
5. **Compile host builds of `src/` with `-ffp-contract=off`.** The Store code rounds after every multiply and add;
   a compiler allowed to fuse them (GCC on an x86-64-v3 baseline, as on current CI runners) gives results one ulp
   off. Every native replay script passes the flag.
6. **Small patches on the latest `main`.** One subsystem per patch, based on current `main`, with `STATUS.md`
   regenerated (`python tools/status.py`).

## Building and testing

The toolchain is LLVM/Clang 23 from apt.llvm.org (clang, lld, llvm tools), first on `PATH` in every workflow
(`.github/actions/llvm`); build with the same locally (`/usr/lib/llvm-23/bin` first on `PATH`).
The enhanced build also needs `nasm`, which that action installs too.

`tools/build_recon.py --build <id>` compiles every `.cpp` under `src/` into one Windows DLL for the build's
architecture, hybrid-linked against its original exe: anything not reconstructed yet resolves to the original
(`tools/symbols.py`). `tests/differential/run.py --build <id>` runs each exported function and the original on the
same inputs in one emulator. Write source as C++ with the original prototypes: the server MAP's decorated names
check them. Asserts use `t6_assert.h` with the original line numbers; they compile in only for builds with
`asserts = true` (CoDMPServer_PC). See `docs/verification.md`.

## Originals

Game files are never committed. They live in R2 under the keys in `target.toml`, and every tool verifies the SHA-256
(`python tools/fetch_originals.py <build> originals`). Helpers for reading the bucket are not part of this repo.

## Ghidra pipeline

`.github/workflows/ghidra.yml` runs on push when `target.toml` or the pipeline changes, for builds with
`analyze = true` (or the builds named in a manual run). It extracts PDB/MAP tables (`tools/pdb/extract.py`), imports
each build (with its PDB unless `ghidra_pdb = false`), exports, decompiles in shards and commits `analysis/<build>/`.
Set `analyze` back to `false` once a build's analysis is committed.

`pdb/types.h` holds one definition per type name, but the PDBs define some structs more than once with different
layouts (translation units built with different limits: 75 in CoDMPServer_PC, e.g. `DxGlobals` at 115584 and
228224 bytes, `r_globals_t` five ways). `pdb/type-variants.txt` lists every variant's members and the globals
declared with each; for those types take offsets from the variant the global uses (`dx` uses the 228224-byte one),
and check them against the exe's own accesses. `pdb/layout_x64/` predicts from types.h, so it inherits the same
choice (its `DxGlobals` is the small one).
