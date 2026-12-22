# Map glitches

Things that look wrong in the maps themselves (their scripts and placed models), as opposed to the exe's bugs in
`records/bugs.tsv`. Nothing here is fixed yet.

## TODO: Origins (zm_tomb), the staircase the gramophone opens

Reported: some models or textures don't move when the floor opens, and stay there. Which ones is not confirmed; a
screenshot or clip would settle it.

What the map does (Steam `zm_tomb.ff`; the Store's isn't uploaded, so it is not checked against it):

- `maps/mp/zm_tomb_main_quest.gsc` `run_gramophone_door`: `chamber_blocker()` moves the rubble away, then the floor,
  one brush model (`chamber_entrance`, `*8`, a round slab from z 8 to 40 around the origin), moves down 260 units in
  10 seconds and is deleted.
- The spiral staircase is part of the world, under the slab from the start. Its top landing is at z 36, 4 units
  below the slab's top.

What stays behind, all static models (indices in `GfxWorld.dpvs.smodelDrawInsts`):

| Model | Index | Before | After |
|---|---|---|---|
| `p6_zm_tm_tripod` (-38, 94, 40), with its `p6_zm_tm_scope` | 12611, 11886 | on the slab | hovers 4 units over the landing |
| crates, barrel, pickaxe, trolley at x -20, y 72 to 191 | 353, 416, 2224, 7213, 12557 | sunk 4 units into the slab | on the landing |
| four `p6_zm_tm_speaker` and one crate | 11911, 11912, 11919, 11920, 358 | on the slab's edge | one corner of each over the pit |

Ruled out: `chamber_blocker()` gets every `junk_nml_chamber` entity and moves only the first, but the map has one.

Candidates:

- [ ] The tripod and scope: lower both by 4 units when the map loads (they then sit on the landing, and before the
  floor opens they are sunk as far as the props beside them).
- [ ] Not looked at: bodies, blood and bullet marks, and dropped items lying on the slab when it moves. Those would be
  the exe's (physics bodies asleep on a brush model, marks on it), not the map's.
