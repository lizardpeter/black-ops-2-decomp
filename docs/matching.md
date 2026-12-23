# Matching builds without symbols to the references

Two tools give functions in a build without symbols (the Store target, the Steam exe) the identity of reference
functions. Neither uses address position: the Store build is a different architecture, linked with LTCG.

## tools/match/match.py: content and call graph

`python tools/match/match.py <reference> <target> [--originals DIR] [--same-compiler]` writes
`analysis/<target>/match/functions.tsv` (generated) with method, confidence and evidence per pair. Inputs:
`analysis/<build>/functions.tsv` and `ghidra/callgraph.tsv` for both builds (the Ghidra workflow), and both original
exes (`tools/fetch_originals.py`, into `originals/` by default).

Stages, as in Ghosts:

1. **string**: a string referenced by exactly one function in each build.
2. **constant**: at least two distinctive immediates, each unique to one function on both sides.
3. **named**: a string tied to exactly one function by a registration (`Cmd_AddCommand("name", Func)`) or a
   `{name, ..., function}` table entry.
4. **callee / caller**: call-graph propagation from matched pairs, with structural checks.

The scan reads the PE machine type. x64 code reaches data RIP-relatively (`lea rcx, [rip+disp]`); x86 code by
absolute address, as an immediate (`push offset aName`) or a base-less memory operand. Both resolve to the same
strings and functions, so the x86 servers match the x64 Store build directly. Tables use the build's pointer size.

### Validation

`CoDMPServer_s_PC` (the PC server's ship configuration) is analysed blind (`ghidra_pdb = false`), matched against
`CoDMPServer_PC`, and scored with its own PDB/MAP:

    python tools/match/match.py CoDMPServer_PC CoDMPServer_s_PC --same-compiler
    python tools/match/validate.py CoDMPServer_PC CoDMPServer_s_PC

On the blind analysis published at 69fed58, with the stages below: **7,817 of 18,659 ship-build functions matched
(41.9%)** in nine propagation rounds, **98.3% precision** (7,620 correct, 133 wrong, 64 unverifiable; before the
single-caller check, 7,607 at 98.2%; before the inlining-aware stages, 6,933 at 98.3%). The `-or-caller` and
`-via-callee` rows are the single-caller pairs the hybrid link leaves out (below):

| method | correct | wrong | unverifiable | precision |
|---|---:|---:|---:|---:|
| string | 2,531 | 39 | 2 | 98.5% |
| string-or-caller | 129 | 6 | 0 | 95.6% |
| string-via-callee | 3 | 1 | 0 | 75.0% |
| named | 132 | 2 | 0 | 98.5% |
| global | 220 | 5 | 0 | 97.8% |
| global-or-caller | 27 | 0 | 0 | 100.0% |
| constant | 34 | 0 | 0 | 100.0% |
| constant-or-caller | 6 | 0 | 1 | 100.0% |
| callee | 1,933 | 43 | 19 | 97.8% |
| caller | 1,920 | 30 | 20 | 98.5% |
| order | 631 | 5 | 22 | 99.2% |
| votes | 54 | 2 | 0 | 96.4% |

Stages added for the Store build's link-time code generation:
- **Inlined strings.** One target function holding the unique strings of several reference functions is the one
  among them that calls the others (within three calls): it inlined them.
- **Named globals.** A global the return value of a call is stored into, with the call's one identifier-like string
  (`g = Dvar_RegisterBool("name", ..., "description")`), is the same variable in both builds. A function that is the
  only one referencing such a global, or the only one with a given set of two or more, is the same function.
- **Call order.** Within a matched pair, the calls between two calls to matched functions are the same calls in the
  same order, except what the target inlined: one unmatched callee on each side in a short gap pairs up when the two
  look alike (size, callee count; an inlined reference callee leaves its own callee in its place).
- **Hub votes.** Functions called from everywhere (never alone in a gap) pair when gaps of equal length across at
  least three callers pair them the same way, and most of each side's votes agree.
- **Single-caller anchors.** A function with one caller can be inlined into it whole, and then its strings,
  constants or globals anchor the caller's target function, which looks like it when the caller has no anchors of
  its own. The Store's `CL_UpdateAirburstMarkDistance` (346 bytes, inlining `CG_AirburstLazeCancelledByMovement`)
  was taken for the 140-byte laze check through the check's two globals. Sizes can't settle it, because the
  function itself grows by inlining its own callees (in the ship build the laze check is 340 bytes, with
  `Dvar_GetFloat` inlined twice). So an anchored pair whose reference function has one unmatched caller is labelled
  for what the anchor shows:
  - `<method>-or-caller` when the target fits both readings (the size of the function, of it with its callees, or
    of its caller with it);
  - `<method>-via-callee`, paired with the caller, when it is too large for the function even with its callees
    inlined and the right size for the caller with it.

  Neither is used by the hybrid link until reviewed into `records/names.tsv`.

That pair shares compiler and architecture, so it measures the method, not the harder x86-to-x64 case: Store matches
are reviewed before they become records.

### CoDMPServer_PC → t6mp_msstore (x86 → x64)

First run, on the Ghidra analyses published at 5d2be62: 2,973 of 18,495 target functions (16.1%). With the stages
above: **3,408 (18.4%)**: string 1,342, named 453, callee 496, caller 492, order 153, global 95, votes 29, constant
6; and 342 single-caller anchors left for review (string-or-caller 295, global-or-caller 34, string-via-callee 10,
constant-or-caller 2, global-via-callee 1). The Store build is harder than the ship build: most small functions are inlined, and it is a later source
revision without the servers' development output (`CL_MouseMove`'s `cl_showMouseRate` print is gone, so the
`Com_Printf` calls that anchor many server functions aren't there). Hand-identified Store functions go to
`records/names.tsv` with their evidence (structure, behaviour).

The hybrid link uses a generated pair only when its method rests on the function's own content (string, named,
constant, global: `tools/symbols.py` `ANCHORED`). Propagated pairs (callee, caller, order, votes) reach it through
`records/names.tsv` after review: in the Store build an inlined callee leaves another function in its place, and
propagation took the only remaining callee of the function it had taken for `CG_AirburstLazeCancelledByMovement`
(really `CL_UpdateAirburstMarkDistance`, above) for `Dvar_GetFloat`, which the Store inlines everywhere; that callee
is `CG_GetAirburstMarkDistance`.

These are generated identifications, not records: they become `records/names.tsv` rows (and `named` in STATUS.md)
once reviewed, starting with the subsystems being reconstructed.

## tools/match/behaviour.py: small leaves by behaviour

Short leaf functions often have no string, constant or call edge to anchor them. `python tools/match/behaviour.py <build> [name ...]` takes the reference server's original function as the oracle
(run on its differential case's inputs) and runs every candidate entry of the target (x64 `.pdata` starts, direct call targets, and 16-byte-aligned entries after `int3` padding: 37,499 in
`t6mp_msstore`) under Unicorn on probe inputs, and runs the full input set on survivors. Return values and buffers are compared, not
global writes (the builds' globals are at different addresses). Output: `analysis/<build>/match/behaviour.tsv`.

Results on `t6mp_msstore`:

| function | result |
|---|---|
| `LongSwap` | unique: `1407B51D0` (recorded, `matches`) |
| `I_strnicmp`, `I_strncpyz`, `I_atoui`, `I_CleanStr`, `I_itoa`, `I_DrawStrlen`, `Com_IsLegacyXModelName` | unique (recorded, `matches`): `140471B50`, `140471B00`, `140471A90`, `140471E50`, `140471F70`, `1403E9910`, `1404732C0` |
| `Info_RemoveKey` | unique, but wrong: `1404723A0` is `Info_RemoveKey_Big` (its oversize message and 8 KB key buffer say so), which behaves the same on every input short enough for both. Recorded under that name |
| `ShortNoSwap`, `Long64NoSwap` | ambiguous: identity functions, folded (ICF) with every other body that returns its argument |
| `ClampChar`, `ClampShort`, `Com_HashKey`, `ShortSwap`, `Long64Swap`, `ColorIndex`, `I_islower`, `I_isupper`, `I_isdigit`, `I_CleanChat`, `I_strncmp`, `I_stristr`, `I_stricmpwild`, `Info_Validate`, `OrientationConcatenate`, `OrientationInvert`, `CMD_GetAnalogButtonValue`, `Com_GetFilenameSubString`, `Com_GetExtensionSubString`, `Com_StripExtension` | none: inlined, or not leaves the search can run (`tolower` and `strchr` are imports, which the harness stubs) |

Behaviour establishes equivalence, not original identity, so such names are recorded with `medium` confidence unless
other evidence (a caller matched by match.py) confirms them. Sibling functions are the trap: a match only says the
target agrees on the inputs the case has, so a case should include inputs that tell a function from its siblings
(`Info_RemoveKey` and `_Big` differ only past 1,023 characters, where the oracle needs a faked `Com_Error`, which
behaviour.py doesn't install).

## tools/match/twins.py: the same code in the three Store builds

The Store's Multiplayer, Zombies and Campaign exes came from one source tree and one compiler, so most engine functions
are the same instructions in each, apart from the addresses inside them. `twins.py` pairs those functions by their
bytes with the addresses masked (once in each exe; never by position), then pairs the masked addresses operand by
operand, which names callees and globals: `--names` proposes `records/names.tsv` rows. A variable of which only fields
are referred to is `medium`: where it starts is inferred from Multiplayer's layout.

Without `--names` it proves which Multiplayer functions that `match` do so in the other build as well, without running
them again: the originals are the same code, everything they refer to corresponds, and the reconstruction compiles to
the same code using the same symbols. Its docstring has the conditions. `records/functions.tsv` cites it in the note.
What it refuses needs tests in that build: code that differs, a source file with a branch for the build, a structure
laid out differently (Campaign's `gfxMeshGlob` and `smodelLightGlob`), or a symbol not identified there.

A new Multiplayer function therefore usually counts three times: reconstruct and test it for `t6mp_msstore`, build
`t6mp_msstore`, `t6zm_msstore` and `t6sp_msstore`, and run `twins.py` for the other two.

## tools/match/similar.py: names where the code differs

`twins.py` needs the same code in both exes. `similar.py --build t6sp_msstore SYMBOLS...` places Store MP names where it
isn't: functions by how alike their instructions and references are, dvars by the name they are registered under, other
variables by the operand at the same place in paired functions. It prints `records/names.tsv` rows to review.

A name found this way says what a function is, not that Multiplayer's reconstruction fits it: Campaign's version may use
other structure layouts. Before `enhanced/` replaces such a function there, its code is read against Campaign's.
