# Converting x86 zones to the Store's

`tools/assets/x86_to_store.py` turns a Steam or community PC fastfile into a Store fastfile (docs/roadmap.md, "The
unreleased Zombies maps"). Its docstring explains the method: the Store's translated loaders ask for every read, and
each is taken from the x86 stream and widened.

## What differs between the two

| what | x86 | Store | code |
|---|---|---|---|
| pointers | 4 bytes | 8 | every loader |
| `pathnode_constant_t.animscriptfunc` | int32 at +0x14 | 8 bytes at +0x18; everything after it moves by 8 | 1401FD840 |
| `GfxAabbTree.childrenOffset` | bytes, 0x28 per element | bytes, 0x30 per element | 14020E940 and what it calls |
| `FxEffectDef.totalSize` | the effect's own data in the x86 layout | in the x64 layout (0 when the zone only names it) | measured: right for every effect of TranZit's whose data the Store kept |
| `DB_InsertPointer`'s slot | 4 bytes, aligned to 4 | 8, aligned to 8 | 1401FD3B0 |
| other alignments | the constants in the loaders | the same constants | the block sizes below |
| compiled scripts | 4-byte addresses in the code | 8 bytes, still aligned to 4 | 140506A80, 140507090; see below |

Block 7 (`MemoryBlock` with `streamMem`) is read by neither: Load_Stream returns at once (14021857C).

`XModel.memUsage` differs too (it counts the model's memory) and is left as it was.

## Compiled scripts

`tools/assets/script_to_store.py` rewrites a GSC or CSC. The instructions and their numbers are the same in both. What
differs is every place that holds an address once the script is linked: the operand of a call (`CallBuiltin`,
`ScriptFunctionCall`...), of `GetFunction` and `GetAnimation`, and the empty word in front of each function. Each is 8
bytes in the Store, on a 4-byte boundary, and everything after it moves. So these are worked out again:

- jumps (16 bits, counted from the end of the operand; `JumpBack` is subtracted), `Switch`, and the case tables;
- the code addresses in the export, import, string and animation tree tables, and the tables' own places;
- the names those tables give, where they are stored behind the code (only scripts changed by the community do that);
- each function's checksum, which is the CRC-32 of its code.

String cases are fixed up in the upper half of their word, and both games shift it down before comparing (140514050).

The checksum also settles where a function's code ends, since the compiler leaves whatever was in its memory in the
padding. In the unreleased maps most checksums are those of the Xbox 360's big-endian code, and functions that were
changed later have none that holds. There the end is the first `End` or `Return` in the last word that no jump passes.

## Menu Lua

The menus' scripts are raw files of Havok Script bytecode (docs/assets/lui.md), whose header says how wide a size_t
is: 4 bytes on x86, 8 in the Store. `tools/assets/hks_to_store.py` widens the two values that are one, a function's
instruction count and a string's length, and pads the instructions to 4 bytes again.

## Adding and changing scripts

`convert` can also change scripts while it converts a zone, and add compiled ones behind the zone's own assets. The
added ones go through the same loaders, and take no part in the x86 positions that the references are worked out from.

## How it is checked

- **Positions.** The x86 position of every load is tracked; blocks 1 to 7 must end at exactly the sizes in the x86
  XFile, and no reference may be left pointing at nothing.
- **Reading.** The Store's loaders read the result to its end and fill each block to the size it gives. True of
  TranZit and of the nine unreleased maps with their English zones.
- **Values.** `tests/assets/test_x86_to_store.py` (CI) converts Steam's TranZit and compares it with the Store's: 435
  assets of eight types whose data did not change (all 404 materials, the path nodes, lights, barriers...) are equal
  field for field. By hand, the world, collision, models, animations and effects differ only where the builds do:
  rounding in rebuilt collision trees, script string ids, and rebalanced weapons and effects.
- **Copied assets.** `tests/assets/test_store_assets.py` (CI) puts assets of the Store's TranZit into another converted
  zone (tools/assets/store_assets.py). They are the original's field for field, shaders included.
- **Added scripts.** The same test adds a script to TranZit and changes one. The Store's loaders read both, and the 435
  assets are still equal.
- **Scripts.** `tests/assets/test_script_to_store.py` (CI) converts the 606 scripts Steam and the Store both have in
  four zones. 603 come out as the Store's byte for byte, apart from the source checksum and the padding; the source of
  the other 3 changed. All 11,258 Steam functions end where their checksums say.
- **Menu Lua.** `tests/assets/test_hks_to_store.py` (CI): of the 670 scripts both have in three zones, 650 come out
  as the Store's byte for byte. The other 20 are menus the Store build has a newer version of.
- **The unreleased maps' images.** The port's `.ipak` files are the version the Store reads. All of the pack's 58
  streamed images and the 843 of Nacht der Untoten's that its own file has decode at their sizes.
- **The unreleased maps' scripts.** All 585 convert, and convert back to what they were. 5,544 of their functions are
  proven by a checksum of either byte order. The rest were changed after they were compiled: every jump and
  table entry in them leads to an instruction, which is all that can be said without running them.

## Not converted yet

- **Menus** (`menufile`): the run stops at one. None of the nine maps has any.
