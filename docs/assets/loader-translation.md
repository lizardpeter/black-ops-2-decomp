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

- **resymc writes a pointer to an array as an array of pointers.** `unsigned char (*_1)[3]` (4 bytes on x86) came
  out of the PDB as `unsigned char* _1[3]` (12), and `int16_t (**mem_buffer)[64]` as `int16_t** mem_buffer[64]`: 18
  members, six of them in the animation structs (XAnimDynamicFrames, the quaternion and translation frames). The x64
  prediction could not lay out the animation translation types at all, and the views would have read four pointers
  where there is one. tools/pdb/extract.py now rewrites every member the PDB types as a pointer (to a pointer...) to
  an array in C's form (`fix_array_pointers`, from llvm-pdbutil's records, as it already fixes enum values), and
  layout64.py and layout.py parse that form; layout64.py's old guess (a member is a pointer when the next one starts
  4 bytes later), which missed unions and last members, is gone. Nine more types now lay out for x64, among them
  XAnimPartTrans (0x30) and XAnimPartQuat. layout.py also parses function-pointer members now (DevGraph).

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
  and fails on any such field not explained in `layout.py`. Every one found so far is explained, from the loader
  that reads it:
  - `STORE_ELEMENT_SIZES`: five element structs the Store makes larger with the same fields (`cbrush_t` 0x70 for a
    predicted 0x68, `GfxSurface` 0x60 for 0x58, `pathnode_t` 0xB0 for 0xA8: aligned to 16; `PhysConstraint` 0xC8
    for 0xC0 and `DynEntityClient` 0x18 for 0x14: longer at the end). Each loader's element size and the offsets it
    follows pointers at are cited there.
  - `STORE_OFFSETS`: `SndLoadedAssets` is packed to 4 in the Store (0x2C for 0x30), which moves the end of
    `SndBank` (0x12E0 for 0x12E8); `PhysConstraints` grows by its 16 inline constraints (0xC90).
  - Unions whose member another field chooses are read as the Store loaders choose them (`view.SPECIAL`): an effect
    element's visuals by its type and count (1401FE610, 1401FE530), a path tree node by its axis (1401FDB00).
  - Variable-length animation parts (`view.SPECIAL_POINTERS`): XAnimPartTrans and the delta quaternions, header then
    union by `size` then inline indices, as 1401F9770, 1401F9670, 1401F9440 and 1401F9300 load them
    (docs/assets/animations.md). Their headers are read by an inlined Load_Stream, so no stand-in records them.
  - `ZONE_VARIANTS`: structs the server PDB defines more than once, where `types.h` keeps a variant zones don't
    use. `EmblemSet` looked restructured (0x70 bytes of counts and pointers against the 0xE4C4 bytes of fixed arrays
    in `types.h`), but that is the runtime global `emblemData`; the server's own `Load_EmblemSet` (005470A0) loads the
    0x3C-byte variant of seven counts and pointers, which laid out for x64 is the Store's 0x70 with every pointer
    and count where the Store loader (140209040) reads it. Its backgrounds are likewise the 0x20 variant of
    `EmblemBackground` (no `mtxIndex`; 0x28 on x64, the Store's element size). `tests/assets/test_zone_variants.py`
    (CI) checks the layout against every read in the Store loader's pseudocode, since no uploaded zone holds an
    EmblemSet. One quirk is kept, as in the original: the background categories are loaded with `iconTypeCount`,
    not `bgCategoryCount`, in the Store and the server alike (records/bugs.tsv B0050).

  The 46 header sizes that agree, plus these, cover every type the Store loads, and every header now has named
  fields. Weapons, attachments, camos, models,
  materials, techsets, images, animations, effects, sounds, collision and the whole map check clean on all thirteen
  zones tried.
- Asset pointers become `{"asset", "name"}` (`"missing": true` for one the zone only names); arrays over 64 KB
  (vertices, indices, lightmaps) are described as `{"at", "count", "type"}` and read with `View.elements`.
- Other unions are read as their first member.
- **Coverage of the pointers the loaders loaded.** Of every pointer field the loaders filled outside the temp block,
  the views reach all but the asset list and the script string list in `common_patch_mp` (weapons, attachments,
  camos, models, animations). In `code_post_gfx_mp` about 860 more are in menus (item unions the views do not choose
  yet). Measured with a script, not a test yet.
- An empty array's pointer is only where the stream was, so it is `[]` and marks nothing as seen (it used to hide
  the next array at the same address as a `ref`).

## The generated readers: Python, and Rust for Forge

As in MW2019 (its docs/assets/loader-translation.md, "The generated reader" and "The Rust reader"), the same typed
reading of the C is also written out once as source, ported from that repo with two BO2 changes: Ghidra's stack locals
sit at their own offsets (`compiler.frame_layout`, above), and what the C model cannot express is generated to fail
only if it runs, as compiler.py compiles it (Load_Stream's `case 7` reads a jump table as data; block 7 never
allocates).

- `tools/assets/loaders/generate.py` writes **analysis/t6mp_msstore/assets/loaders_gen.py**: the 219 functions
  reachable from what load.py calls (DB_LoadXFile's tail: the stream stack, Load_Stream, the script strings, the
  dependency strings, Load_XAssetHeader) inside the translated ranges, none left untranslated. Calls to the
  stand-ins go through a hook table by address, and by name for the imports (locks, waits, qsort). `load.py` now
  uses it by default (`ZoneLoad(..., generated=False)` keeps the closures): the four CI zones load in 17 s instead
  of 47.
- `tools/assets/loaders/generate_rust.py` writes **analysis/t6mp_msstore/assets/loaders_gen.rs**, the same functions
  as Rust, value for value the same as the Python (integers i128, floats f64), with stand_ins.py's addresses and the
  asset type names as constants. **`tools/assets/rust/t6zone`** is the hand-written rest, the crate the Forge
  importer copies with the generated file: `fastfile.rs` (the `TAffu100` container, fastfile.py), `pe.rs` (the exe
  mapped at its base), `rt.rs` (runtime.py and load.py's WatchedMem) and `zone.rs` (load.py: DB_LoadXFile's tail
  and every stand-in, with the asset list, linked headers, script strings, missing names, allocations and the
  loader-measured field sizes the views count elements by). `t6zone <exe> <zone.ff>` loads one zone.
- **Strings the reference places at compile time.** compiler.py places a function's string constants when it
  compiles the function, even in a call whose arguments the generated code drops (an untranslated callee:
  Com_PrintError's message in 14073BCA0). The generators record which, by compiling each function with compiler.py,
  and place the same ones on the function's first call, so even that page matches.

`tests/assets/loaders_gen_check.py` (CI: check.yml) loads each zone with the closures, the generated Python and the
Rust reader, and requires the same bytes read, blocks used, assets, linked headers, script strings, field sizes,
allocations and missing names (Python), and the same CRC-32 of every 64 KiB memory page the load touched (all
three). It also fails if the committed generated files are not what the generators write now. On the four CI zones
every page agrees; so do `common_mp` (206 MB, 6,089 assets: about 23 s in Python, 4 s in Rust with the
page dump) and `patch_mp`, checked once by hand. The closures themselves are held to the zones by
tests/assets/test_loaders.py.

## The views in Rust

`tools/assets/generate_layouts_rust.py` writes **analysis/t6mp_msstore/assets/layouts_gen.rs**: what layout.py
answers about every struct the views can reach (358 of them, from the asset headers and the special readers), with
the Store's corrections and the loader-variant layouts already applied, as tables: each struct's kind, x64 size and
fields (name, offset, type, bit field), and one table of types (724), so equal types share one id as the views
require (they key what they have seen by type). `src/view.rs` in t6zone is view.py in Rust over those tables, with
the same special readers (effect visuals, path tree nodes, the animation delta parts), and `t6zone view <exe>
<zone.ff> [--type] [--name] [--depth]` prints the same JSON lines as view.py. The importer reads assets by field
name through it (`View::asset`, `Value::get`) rather than by offset.

`tests/assets/views_check.py` (CI) reads every asset of the four CI zones both ways and requires the same value,
field for field (parsed JSON; NaN equal to NaN), and that layouts_gen.rs is current. Also identical by hand on
`common_mp` (6,089 assets: 45 s in Python, 7 s in Rust) and `patch_mp`.

## Status

- Pipeline inputs, the compiler, the driver and the end-to-end check: done.
- Named views with loader-measured counts: done, checked on four zones in CI; every layout difference found is
  explained from the Store loaders.
- EmblemSet: named (the loader's PDB variant), checked against the Store loader in CI; no uploaded zone holds one.
- Generated Python and Rust readers: done, identical to the closures page for page in CI.
- Named views in Rust: done (below), identical to view.py on every asset in CI.
- Next: the per-kind readers on top for the importer: models, animations, materials, images, maps.
- The byte-for-byte emulator check against the exe's own loaders (MW2019's loaders_check.py): not ported.
