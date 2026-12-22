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
| compiled scripts | 4-byte slots in the bytecode | 8-byte, aligned to 8 | *not converted yet* |

Block 7 (`MemoryBlock` with `streamMem`) is read by neither: Load_Stream returns at once (14021857C).

`XModel.memUsage` differs too (it counts the model's memory) and is left as it was.

## How it is checked

- **Positions.** The x86 position of every load is tracked; blocks 1 to 7 must end at exactly the sizes in the x86
  XFile, and no reference may be left pointing at nothing.
- **Reading.** The Store's loaders read the result to its end and fill each block to the size it gives. True of
  TranZit and of the nine unreleased maps with their English zones.
- **Values.** `tests/assets/test_x86_to_store.py` (CI) converts Steam's TranZit and compares it with the Store's: 435
  assets of eight types whose data did not change (all 404 materials, the path nodes, lights, barriers...) are equal
  field for field. By hand, the world, collision, models, animations and effects differ only where the builds do:
  rounding in rebuilt collision trees, script string ids, and rebalanced weapons and effects.

## Not converted yet

- **The bytecode of compiled scripts** (`scriptparsetree`). A converted map's scripts would not run.
- **Menus** (`menufile`): the run stops at one. None of the nine maps has any.
- *Not checked*: a converted map running in the game.
