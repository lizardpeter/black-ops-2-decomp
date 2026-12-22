# Store MP HUD resolution investigation

Confirmed from the previously reconstructed Store MP renderer registration at 14070E230:
- r_fontResolution (pointer 1427E71D0) defaults to 720, domain 720..1080, flags 0x40.
- r_resolution (pointer 1427E6F88) defaults to 720, domain 480..1080, flags 1. Do not conflate this with the actual DXGI display dimensions.
- ui_smallFont and ui_bigFont are scale thresholds, not texture resolution.

Reference x86 evidence: R_GetFontPathFromName (00A2AD60) formats fonts/%d/%s using r_fontResolution. The DB registry formats _%d%s for CODE_FAST_FILE_RES_NAME. UI_AssetCache (0070F...; see named function in reference pseudocode) registers the normal, bold, small, big, console, extra-small and extra-big font assets through that path. This suggests resolution-tiered assets, not a proof of which fastfiles the Store ships or chooses.

The new Store HUD evidence workflow scans the pinned MP executable for exact RIP references to the two resolution dvar pointer slots, HUD scale, capture scaling and relevant literal strings; it extracts enclosing function bodies. Direct references only; inlined/indirect alias analysis and asset inventory are separate. The capture flag 1427F1B60 is not evidence of a normal fixed HUD render target; it is used in the independently recovered capture path. No production changes. Do not extend the font dvar domain until assets and lookup behavior have been verified. No screenshot or live render capture yet.

## Store evidence and first faithful source batch

Run 45901118115 found 218 exact RIP references and 60 enclosing bodies. UI_AssetCache 1403FBAF0 registers tiered fonts and two Store UI materials (ui_blur, ui_line_graph). DB naming 140215300 formats _%d%s at 14021574D. Crucially 1407203B0 calls the integer dvar setter 14046CDF0 with source 0 and literal 720 at 140720506, then calls 140215300: the Store renderer initialization explicitly requests 720 regardless of display size. This is an exact call-site observation; other writes/overrides and runtime values require separate verification.

Six complete source candidates (501 original instructions): UI_AssetCache 1403FBAF0 (402), font resolution scale 1400D0050 (31), HudViewX 1400A9AB0 (21), HudViewY 1400A9B20 (21), VirtualFromRealHeight 1400D7110 (13), VirtualFromRealWidth 1400DDB40 (13). Preserve the original special-language shared font aliases and normal material registration order, type-aware dvar reads, signed placement index fallback, viewport and capture scaling. New focused replay requests 49,152 comparisons and Win64 COFF audit. These are not live bindings. No enhanced changes.

## Core glyph / measurement / selection

Run 45901652018 passed all 8192 UI_AssetCache cases, then failed resolution scale: Store helper returns 504 / resolution (720 * 0.7), not 720 / resolution. Corrected candidate; verify numerator and null default against the actual PE constants before claiming match.
Run 45901628819 extracted 33 bodies, including direct glyph lookup 14071A6E0 (46 instructions), font registration 14071A780 (5), R_TextWidth 14071A7A0 (168), UI_GetFontHandleDefault 1403FCD20 (77), UI_GetFontHandle 1403FCE40 (109). Five source candidates in src/gfx_d3d/r_font_store.cpp. Preserve direct ASCII glyph indexing, binary search from index 96, fallback index 14, unsigned advance byte, UTF-8 decoder, longest line measurement, formatting escapes and font icon sizing. R_TextWidth does not apply kerning itself. Font selection uses exact threshold comparisons including unordered float behavior and twice-applied HUD scale. No enhanced edits.

## Draw dispatch and inline icons

Run 45901945491 passed 49,152 original-PE comparisons and the six-function Win64 COFF audit. Added three more complete source candidates: BlinkText 1403FF700 (68 instructions), UI_DrawTextPadding 1403FC6D0 (126), R_GetFontIconEntryInfo 140723450 (139). These preserve language-10 early return, one-time timer initialization, 800..999 ms special glyph substitution, original 1024-byte text buffer and replace loop, normalized scale, rounded physical coordinates, draw-command parameters, case-insensitive icon hashes, ordered alias table searches, and default material handling. Callees remain explicit. These three are not yet validated. The text-command allocator at 14071C880 and placement rect 1401F65E0 are distinct remaining bodies. No live redirects or enhanced modifications.

Run 45902003470 passed the six prior bodies plus 32,768 new core comparisons (default font, explicit font, glyph lookup and registration). R_TextWidth's first test disagreed solely on the incoming RCX value at the icon dependency. The original icon callee 140723450 never consumes RCX, and the original width routine does not restore the client index before calling it. Normalize that dead argument in the test, not the width result, icon name or height. All eleven prior candidates compiled as Win64 COFF. Added the three draw/icon candidates to the object audit; no new replay coverage for those three yet.

## GPU command generation and placement

Run 45902142788 passed 90,112 differential comparisons and compiled all fourteen existing candidates. Added AddBaseDrawTextCmd (14071C880), the original 0x11 text command producer, and ScrPlace_ApplyRect (1401F65E0). The command carries the font pointer at +0x20 and variable string at +0x74; capacity reserves 0x2000 bytes for critical commands. It stores cursor/padding/style flags, original UI3D command counters, dual-play half-height scale and packed color. It does not rasterize fonts. The placement implementation preserves all eleven alignment branches and capture tile offsets, including the original unusual align-4 multiplication. New bodies await replay; the command's color converter and native text backend still require extraction. No enhanced changes.

Run 45902380717 passed both new command and rectangle replays: 106496 successful cases across 13 bodies. COFF failed solely on absent std::strlen declaration in the shim; replace with original explicit length loop. Run 45902329749 extracted actual glyph callers, including 140732480 (1834 instructions), 140734690 (600), 140735340 (187), 1406AF8F0 (1373). New backend source candidates: 140732260 cursor (73), 140723340 icon size search (81), 1400F2040 packed color (117). The color shuffle table is runtime state, not a hardcoded RGBA order. Icon search uses signed hashes, first equal entry, duplicate heights and fallback. Cursor draws original glyph UVs and signed vertical offset; blink time is divided by 256, not a new animation. All three await differential testing; no live redirects.

Run 45902563530 passed all 24,576 backend replay cases and the 19-body Win64 object audit; cumulative 131,072 comparisons across 16 replayed functions. Four additional source candidates: wrap position 14071A9C0 (169), circular buffer text width 14071ABE0 (114), one inline replacement 1400F2A90 (95), beveled border 1403FC430 (128). Retain byte counts, legacy ^H/^I length fields and signed widths, wrapping whitespace checks, original [{...}] substitution delimiters and overflow exit, and two placement calls for border. New candidates are not validated. Scope remains Store MP.

Expanded run 45902848682 yielded 72 instruction bodies and 70 existing Ghidra pseudocode bodies; the latter are evidence, not new compiled reconstructions. Nine further source candidates: 14073D610 (25), 14072B8F0 (121), 14072BFE0 (134), 140735080 (144), 1403E9910 (67), 1407323B0 (37), 1407320E0 (79), 140731E00 (147), 14071D0D0 (70). Preserve 32-byte tess vertices, original index order, 16-bit vertex limit and 0x100000 index limit, technique selection, batch flush, exact UVs, named/legacy icon advances and atlas slice selection. The actual main text loop remains unreconstructed; these source bodies await compile and replay. No live redirection.

Five further original source candidates: world-space text loop 140735340 (187), viewport calculation 140766CC0 (71), shader viewport constants 140766DD0 (53), world transform 140764FC0 (78), vertex stream cache 14073D540 (63). Full world text loop preserves UTF-8, signed glyph offsets, glyph advance, per-character white RGB/alpha handling, and pre/post flush. The viewport source uses original SSE unordered comparison behavior; no new resolution scale. These five are not yet replayed. Fixed missing default material test symbol introduced by the quad command candidate.

Eight complete GPU dependency candidates: index upload 1407743E0 (84), vertex upload 140774700 (64), constant-buffer upload/draw 1407664D0 (64), vertex shader 140774530 (54), material pass 140774620 (53), code constants 140773B90 (82), stable arguments 140773CF0 (98), material arguments 140773EA0 (118). These are dependencies of the same Store tessellation flush; D3D calls, resource mapping, warnings and material state remain explicit external boundaries. Preserve dynamic buffer lock and mapping retry, cache keys, dirty flags, original pass offsets and code/material argument ordering. Not differential validated; no new GPU features.

Four further original body candidates: full tessellation flush 14073D680 (256 instructions), material registration 14071A4E0 (3), localization 1403FF450 (150), text field drawing 1401A43A0 (138). EndTessSurface preserves cached viewport/scissor, original target dimensions, clip bounds, dynamic index and vertex uploads, per-pass shader/argument setup and indexed submission; both counters clear at exit. This completes source candidates for the direct glyph quad-to-D3D submission chain, not live integration. Thirty new candidates in this larger pass. Still need replay coverage and the main 2D text loop.


## Extended Store renderer pass

The verified snapshot is 18fe3c5067321e875d0247ab39efb52d604f2409, workflow run 45905542195. The dedicated font/HUD job compiled 89 named Store function bodies into Win64 COFF objects. Its nine replay suites completed 401,408 original-PE comparisons, including the prior suites. These are controlled fixture comparisons (including mocked external dependencies), not proof of full branch or live-game equivalence.

This pass added 40 new source candidates, grouped as follows:

- `rb_text_loop_store.cpp`: DrawTeleType 140734690 (600 instructions); DrawText2D 140732480 (1834). Ordinary text and mixed formatting, icon, cursor, shadow and padding fixtures pass. Timed decode/fade/redaction, glow and jitter branches remain to be exhaustively replayed. Helpers inside these original functions do not count as separate recovered addresses.
- `r_text_command_variants_store.cpp`: 14071BF10, 14071DFB0, 14071CAA0, 14071CC10, 14071CD70, 14071C5F0, 14071C740, 14071DD30. Seven producer operations replayed; the stretch-picture path remains compile-only.
- `rb_text_dispatch_store.cpp`: 1407356A0, 140735840. Compile-only; original sine/cosine dependency returns packed SSE lanes.
- `lui_text_util_store.cpp`: 1403E9880, 14019E3B0, 1406F24D0, 1406AEFD0, 1406AE330, 1400F3370, 1406AEF40, 1406AA560. First six utility functions replayed; quad-cache submit/release remain compile-only.
- `r_material_target_store.cpp`: 14072B330, 140766F00, 140774090. Compile-only state and shader-argument candidates.
- `r_display_resources_store.cpp`: 140723A90, 14071E360, 14071E440, 1407206E0, 140724F40, 140724FE0, 140738C00, 140740BE0, 14073B740, 1407619E0. Six replay operations cover UI3D placement, swap-chain descriptor, video configuration, window mode, query reset and resource slot allocation. Fourth resource-slot argument is an XMM3 float, verified against the original instruction stream. Query creation, dynamic buffer initialization, render-target registry and sampler/texture reset remain compile-only.
- `r_matrix_display_store.cpp`: 140765F10, 1407660F0, 14071F190, 14071F3E0, 140720E00, 14071E160, 14071E200. Compile-only; matrix inversion and other callee/COM/thread boundaries remain explicit.

The renderer closure workflow 45904386342 separately extracted 283 unique original functions (40,721 instructions; 277 existing pseudocode bodies). These are dependency evidence, not additional newly reconstructed functions. The LUI main text path at 1406AF8F0 and its inline-icon cache path are still open. Full native linking, real GPU execution and live-game replacement are not verified; the broader Reconstruction checks workflow also has an independent freestanding x86 `cstdint` header failure in `live_anticheat.h`. No enhanced HUD behavior or runtime redirects were introduced.


## LUI, HUD client and startup closure expansion

Another 61 distinct original Store addresses now have source candidates (150 total in the dedicated Win64 audit manifest). This includes:

- LUI inline icon cache (1406AF590) and main text path (1406AF8F0), including wrapping, color escapes, direct glyphs and cached quads. The six LUI replay suites pass 6,144 comparisons; callbacks and external dependencies remain mocked. The previous section's open main-text path is therefore superseded.
- Eight text call sites (1401B3050, 1401B3130, 1403FCC10, 140426EB0, 1403A5D90, 1403FC930, 1400C9C80, 1400CADB0), three binding localization bodies (1403E8C90, 1403E8EF0, 1403E91A0), two localization formatting bodies (1403E8CC0, 1403E9320), and item text extents (140426F30). Compile-only except for evidence from the LUI fixtures; no independent exhaustive validation claimed.
- Six HUD math bodies (1400F3D70, 1400F4C00, 1400F4E90, 1400F5120, 1400F5510, 1400DE970). Original projection, clamp, fade, color and axis comparisons: 49,152 passing cases (45906243834).
- Five renderer state and image setup functions (1407645E0, 140764AC0, 14071BAC0, 14071D9F0, 1407776A0), six renderer resource initialization functions (14072AF10, 1407405B0, 14073C0F0, 140737230, 140725760, 14071E6E0), and three renderer startup/mesh/device resource bodies (14071B300, 14071EA30, 1407203B0). These are candidates with external dependency boundaries, not native D3D integration. In particular, original startup still sets the font resolution dvar to 720.
- Thirteen HKS registry and userdata functions (140662630, 140663840, 140663AD0, 14067F200, 140663BA0, 14067F290, 140663DC0, 1406812C0, 14067EF40, 14069BB00, 14069BD00, 140692970, 14069EA10). All 13 replay operations passed 13,312 comparisons in 45907194192. Only the undefined auxiliary value lane is normalized in the relevant fixtures.
- HUD enable, client slot lookup, color and chat prompt (1400A9960, 1400EA250, 1400DE7B0, 1400D2FF0), and original static work table assignments (14070C5A0). All five replay operations passed 5,120 cases in 45907434497; table comparison includes all fifty pointer and size entries.
- Seven HKS collection and metatable functions (140692140, 1406922C0, 14068F740, 14068F7D0, 14067EFC0, 1406939D0, 140693C10). The 147-function compilation audit passed at 03b0610. The subsequent GC replay passed its first operation, then faulted at the unbound original copy-thunk boundary; the fixture now binds 140870AA2 explicitly. Await the new run before marking the suite passed.

Last fully green expanded replay checkpoint: 45907434497, 140 compiled candidates, 475,136 cumulative comparisons (401,408 prior plus 49,152 HUD math, 6,144 LUI, 13,312 registry, 5,120 HUD client/table). The seven additional GC and metatable candidates compiled independently in 45907514213. The latest 150-candidate manifest and GC replay correction await CI confirmation. None of these audit counts imply live replacement, full linking, other executable variants, or an enhanced renderer. All changes are confined to the faithful Store replay paths.


## Font asset database, string and renderer-target closure

Run 45907766728 verified all 150 prior Win64 bodies, including seven GC replay operations (7,168 cases).

This pass adds 28 distinct original addresses, producing a 178-function audit manifest:

- Zone names and loading: 140215300, 1403C2D80, 140217160. All three operations passed 24,576 original-PE comparisons.
- HKS stack and table APIs: 140218C80, 140218DE0, 140218EA0, 140681180. Four additional operations passed 4,096 comparisons.
- Asset registry and string tables: 140211B80, 140211D80, 140466470, 1404669C0. All four operations passed 16,384 comparisons after correcting overlapping CRT thunk writes and the fixture's 60-entry dispatch table bounds.
- Zone completion: 140213410. Compile-only, preserves 32-bit state and 0x4c-byte zone record stride; synchronization and asset finalization remain external.
- HKS string insertion and interning wrapper: 140126780, 140697A70. Original hash/stack insertion exercised through the intern callback.
- Dvar display and formatting: 14046A6A0, 1403C2E30, 140472000, 140471EC0. Compile-only; the latter two expose explicit va_list adapters rather than a verified native variadic link.
- Interned-string lookup and two rank/name lookups: 14050A9B0, 1401A7800, 1401BBFE0. The string lookup and HKS string insertion passed 16,384 combined comparisons, including chain mutation and lengths 0–127. The rank functions are compile-only.
- Render-target initialization: 140752AA0. Compile-only at 45916656119; preserves swap-chain/depth-view creation, aliased views and references, shadow sizes, render-target slice order and the separate fixed 720-height postprocess pyramid. The relative-target helper is an explicit external adapter, not a validated linked implementation.
- Binding text and cached tag helpers: 1401A51F0, 1401BF5A0, 1401BF600, 1401BF710, 140106C50, 1400E96B0. Source candidates; additional replay fixture submitted at bb2935259a2f6b1b46eec4b1bd217b6a3b796eeb.

Original executed zone-name examples from run 45916570677: `code_post_gfx_720_mp`, `code_post_gfx_1080_mp`, and (synthetic input) `code_post_gfx_2160_mp`. Only the resolution-dependent slot changes. The original startup explicitly sets the font resolution to 720. Constructing a filename does not establish that an asset with that name exists on disk. The font asset selection and the render-target pyramid are independent.

Verified green checkpoint: 45916656119, 172 Win64 source bodies and 543,744 cumulative differential comparisons. These counts include earlier suites and controlled external mocks; the 178-candidate manifest and latest text-dependency test are tracked separately until their CI results are inspected. No enhanced changes or runtime redirects. Remaining issues include live linkage, external database/COM dependencies, larger loader and shader paths, and independent verification of actual shipped atlas sizes.

## Which font assets the Store build ships

Read from the Store copy's fast files (`zone/`; Store fast files are `TAffu100`, version 0x93, unencrypted: after a
0x24-byte header, blocks of a u32 length and raw deflate data):

- The renderer forces `r_fontResolution` to 720 at 140720501 (`MOV EDX,0x2D0` into the integer setter 14046CDF0),
  just before DB_Init's names (140215300) are built, while `r_resolution` gets the value at [RSI+0x24].
- The game's fonts are in the localized `zone/<language>/<lang>_code_post_gfx_mp.ff` (and `..._code_post_gfx.ff`):
  only `fonts/720/*` (normalFont, boldFont, smallFont, bigFont, extraSmallFont, extraBigFont, italicFont,
  smallItalicFont, consoleFont) with one atlas, `gamefonts_pc_720` (and its glow). No 1080 set exists.
- The fonts' pixel heights at that tier: normalFont 30, smallFont 25, bigFont 48, consoleFont 16. They are drawn
  scaled to the screen, so at 2160p a normalFont glyph is enlarged about three times: the soft text at 4K.
- `code_post_gfx_720_zm.ff` and `code_post_gfx_1080_zm.ff` exist but are 2752-byte stubs with no assets;
  there is no `code_post_gfx_<res>_mp.ff` at all.

So lifting the 720 doesn't help by itself: sharper text needs fonts rendered at the screen's size, either new
higher-resolution atlases at a tier the code already supports (and beyond 1080, a wider `r_fontResolution` domain),
or an enhanced text path that rasterizes glyphs at the output resolution. The enhanced build does the first without
new files (P0120, docs/enhanced-build.md): it makes the texture again from the game's own letters.
