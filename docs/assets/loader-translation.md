# Translating the Store zone loaders

The Store zones are x64 (`docs/assets/zones.md`), so the importer's x86 readers can't read them. Rather than writing
each asset reader by hand, the readers are produced the way `lizardpeter/modern-warfare-2019-decomp` produces its own
(that repo's `docs/assets/loader-translation.md` has the full method): the Store exe's own loaders are decompiled,
the pseudocode is compiled to Python, and the result is checked byte for byte against the exe's loaders running on
the same zones.

## Inputs from the Ghidra pipeline

The translation needs two things the plain pseudocode does not carry:

- **Complete calls.** Without committed signatures the decompiler drops arguments that are still in a register from
  an earlier statement. `tools/ghidra/CommitSignatures.java` commits the decompiler's own prototypes for every
  function in the build's `commit_signatures` ranges (`target.toml`) before `Decompile.java` runs. For
  `t6mp_msstore` the range is 1401F5000-140220000: every function reachable from Load_XAssetHeader (14020FC10)
  through other loaders lies in 1401F6FE0-1402185F0 (275 functions).
- **Global types.** `Decompile.java` records the decompiler's type for every global a function touches and the
  element size of each pointer addition on a global; `publish.py` writes them above each function as `// global` and
  `// ptradd` lines.

A manual run of `.github/workflows/ghidra.yml` with `reuse_project` set decompiles again from the committed project
in `analysis/<build>/ghidra/` instead of analysing from scratch.

## Running them

`tools/assets/loaders/load.py <exe> <zone.ff>` loads a zone with the decompiled loaders. `compiler.py` and
`c_model.py` (from MW2019) parse each function's pseudocode with pycparser and compile it to Python closures, typed by
the `// global` lines; memory is backed by the exe image mapped at its base, since the loaders read tables from it
(e.g. the per-type name functions at 1408E7840). `load.py` does what DB_LoadXFile (1401F7D00) does once the XFile is
read: it allocates each block at the size the XFile gives, sets the stream globals the way DB_LoadXFile sets them,
reads the XAssetList, and runs Load_ScriptStringList, the dependency strings and Load_XAssetHeader per asset; then
reads the delay stream.

Only the stand-ins in `stand_ins.py` are Python. Each says what the function is and why its stand-in is faithful for
reading a zone:

- the two functions that read the file buffers: DB_LoadXFileData (1401F7B70) and Load_XStringCustom (1402185F0);
- the game's asset database: DB_LinkXAssetEntry (140212B30), DB_FindXAssetHeader (140212150, which Ghidra cannot
  decompile) and SL_GetStringOfSize (14050ABE0);
- runtime work started after loading: the sound thread's command list and bank queue, Com_IsDedicatedServer;
- locks, waits and qsort, called by name.

The renderer creation the loaders call (Load_VertexBuffer, Load_IndexBuffer, the shader, vertex declaration, state
and texture creators) is translated too: each checks a renderer dvar that is null in the exe image and takes its
no-renderer path, writing null handles. A call to anything else stops the run, naming the function.

`ZoneLoad` keeps the loaded assets (type, header address), the script strings by the ids the stand-in gave them, and
the assets the zone asked for by name but did not hold (`missing`).

## Checks

`tests/assets/test_loaders.py` (CI: check.yml) loads four Store zones (`weapons`, `code_post_gfx_mp`,
`common_patch_mp`, `mp_hijacked`; 30 asset types, 152 MB inflated) and requires that the loaders read each zone
exactly to its end, fill every block they write in order to exactly the size the XFile gives, and load the asset
list's assets in order. One misread field puts every later read out of step, so the totals catch a mistranslated
loader in anything the zones use. These zones also load exactly: `common_mp` (6,089 assets, 172 weapons, 206 MB),
`patch_mp`, `so_cmp_frontend`, `code_pre_gfx_mp`, `en_patch_mp` and five small ones.

MW2019 also compares every byte of memory with the exe's own loaders running in an emulator. That check is not
ported yet; the end-to-end totals above are what holds the translation to the exe until it is.

## Found while porting

- **`switch` with `default:` first.** The compiler ran `default:` whenever it came first in the source, whatever
  the value (Ghidra writes Load_Stream's `default:` first). The runtime block's memset then read from the file
  instead, which the map zone caught (block 1). Fixed here and in MW2019 (its docs/assets/loader-translation.md,
  "Fixed in the toolkit"; its generated loaders were never affected). `tests/assets/compiler_switch.py` (CI) checks
  the switch shapes in both repos.
- **Stack locals at their own offsets.** Ghidra names a stack local by its offset from the entry stack pointer
  (`local_28` at -0x28) and the C can depend on it: every type loader builds the XAsset it passes to
  DB_LinkXAssetEntry as `local_28[0] = type; local_20 = header; f(local_28, 0)`. The compiler kept `local_20` in a
  Python variable, so the link saw a null header. The loading totals could not show it (the stand-in's return value
  only replaced the header pointer); the views did, as all-zero assets. compiler.py now keeps every Ghidra stack
  local in memory at its offset (`frame_layout`). MW2019 has the same code; its byte-for-byte check passes, so its
  loaders do not rely on it (noted there).
- **The asset pool holds a copy of each header.** A header is loaded into the temp block (block 0), which the next
  asset reuses, so DB_LinkXAssetEntry's stand-in copies it into a pool, of the size the type's size handler returns
  (each is `mov eax, imm32; ret`, read from the image).

## Named views

`tools/assets/view.py <exe> <zone.ff> [--type weapon] [--name ar_standard_mp]` prints each asset as JSON with the
server PDB's field names, at the x64 offsets predicted for them (`tools/assets/layout.py`, from
`analysis/CoDMPServer_PC/pdb/types.h` and `pdb/layout_x64/`). For example `common_patch_mp`'s `pdw57_mp` reads clip
size 50, fire time 80 ms and damage 35/33/33/22/22/18 by range, with its view model as
`{"asset": "xmodel", "name": ",t6_wpn_smg_pdw57_view"}`.

- **Counts come from the loaders.** While loading, every 8-byte store into zone memory is remembered by value; when
  a Load_Stream allocates at a position, the field that was just given that position is the pointer it belongs to,
  and the size is recorded for that field (`ZoneLoad.field_sizes`; a header's fields move with it into the pool).
  A view divides that size by the element size. A pointer the loaders did not load (an alias into earlier data)
  falls back to the allocation that holds it, and checks nothing.
- **Layouts are checked by it.** A loaded size that is not a whole number of predicted elements means the Store's
  element differs from the prediction. `tests/assets/test_loaders.py` reads every asset of its four zones this way
  and fails on any such field not listed in `layout.STORE_DIFFERS`. Eight are listed: six fields whose Store elements
  differ in size, all in maps (`cbrush_t` 112 for a predicted 104, twice, `GfxSurface` 96 for 88, `pathnode_t` 176 for 168,
  `PhysConstraint` 200 for 192, `DynEntityClient` 24 for 20; the sizes are the measured allocations' divisors, to be
  confirmed from the loaders), and two unions whose member depends on another field (an effect element's visuals by
  its type, a path-tree node). Weapons, attachments, camos, models, materials, techsets, images, animations and the
  other types check clean on all thirteen zones tried.
- Asset pointers become `{"asset", "name"}` (`"missing": true` for one the zone only names); arrays over 64 KB
  (vertices, indices, lightmaps) are described as `{"at", "count", "type"}` and read with `View.elements`.
- Unions are read as their first member; the ones whose member depends on another field are among STORE_DIFFERS.
- Not yet laid out: PhysConstraints, SndBank and EmblemSet, whose Store header sizes differ from the prediction
  (`layout.STORE_SIZES`).

## Status

- Pipeline inputs, the compiler, the driver and the end-to-end check: done.
- Named views with loader-measured counts: done, checked on four zones in CI.
- Store layouts for the `STORE_DIFFERS` structs and the three unlaid-out headers, from their loaders: next.
- Generated Python source (MW2019's `generate.py`) and the byte-for-byte emulator check: not ported.
