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

## What the loaders call outside the range

Calls from the loaders to code outside 1401F5000-140220000 (callgraph.tsv) are runtime work, not stream reading:
renderer object creation (Load_VertexBuffer 140738B30, Load_IndexBuffer 140738A80, the shader and vertex
declaration creators 140719C70 / 140719D10 / 140719F20, Store_CreateStateBits 140719AB0), Com_Error, I_stricmp,
Com_IsDedicatedServer and a few Store UI notifications. The translation replaces them with stand-ins of the same
behaviour on the loaded data, as MW2019's `stand_ins.py` does.

## Status

- Pipeline inputs (above): in place.
- Translation toolkit (`tools/assets/loaders/`) and the check against the exe's loaders: next.
