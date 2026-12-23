# Compiling scripts

`tools/assets/gsc.py` compiles GSC and CSC source to the form the Store build's scripts have in a zone (GSC_OBJ, "80
GSC"). The game has no compiler of its own: it only links compiled scripts. This is an offline tool, and what it makes
is loaded by the game's own code like any other script.

    python tools/assets/gsc.py <source> <output> [name in the game]

`docs/assets/x86-to-store.md` has the format and how a script made for x86 becomes one of the Store's.

## What it takes

The language as the community's scripts use it: functions, `#include`, `if`, `while`, `for`, `switch`, `thread`,
methods, pointers (`::name`, `[[ f ]]()`), the events, vectors, developer blocks (`/# #/`).

- **Two functions of Plutonium's** are not the game's, and are worked out while compiling. `getfunction( file, name )`
  becomes a pointer to that function if the map or `patch_zm` has it, and `undefined` if not. `replacefunc( old, new )`
  is taken out of the code and reported, and `gsc.edit` does it: the old function's entry in its own script leads to a
  few new instructions that call the new one with the same parameters.
- **`mapname`** is known when a script is compiled for a map, so tests of it are decided then, and what they rule out
  is not compiled. That is also what keeps names of other maps' scripts out, which would stop the game at the link.
- **`println`**, which only a developer build has, is left out.
- **Animations** (`%name`, `#using_animtree`) are not supported. None of the scripts it is for use them.

## Scripts that start by themselves

A script is loaded because one that is loaded includes it (GscObjLink, Store 140508220 in Zombies). A function marked
in the export table (flag 2) is run for every loaded script right after the level script's `main`
(Scr_AutoExecFunctions). So a script that nothing calls needs an include somewhere and one marked function.

One limit to know: the game holds 13,499 different names over all loaded server and client scripts, and stops if there
are more. The exe sets up 2,580 and TranZit comes to 11,790. With the port's scripts the unreleased maps have 10,171
(Nacht der Untoten) to 11,294 (Shangri-La).

## How it is checked

`tests/assets/test_gsc.py` (CI) takes the official scripts of the Store's zones apart into the compiler's syntax tree
and compiles them again:

- 11,252 functions come out as the original's code byte for byte, with the same names and calls in the same places.
- 6 differ. Four write out a vector that the compiler puts into one instruction, with the same value; two have the same
  case label twice.
- 160 are skipped: those with animations, and shapes of code that the test's decompiler does not take apart.
- One function is replaced in each of the 198 scripts of `patch_zm` that have any; all their others stay as they were.
