# Store renderer reconstruction: built-in images

All three original Store PEs were SHA-256 checked against target.toml. The MP
matcher anchors the built-in image group to the named reference functions.
Read-only original PE disassembly established the Store-specific arguments.
A scan of all unwind entries in each original found one candidate per
constructor when only known relative call displacements were masked.
The three groups share identical normalized bodies and their call targets
resolve consistently within each executable.

| Function/group | MP VA | ZM VA | SP VA |
| --- | --- | --- | --- |
| Image_Generate2D (specialized) | 14076F650 | 14076D190 | 14061BC10 |
| Seven default loaders (stride 0x20) | 14076F6E0 | 14076D220 | 14061BCA0 |
| 23 distinct lightmap-intensity loaders (stride 0x70) | 14076F7C0 | 14076D300 | 14061BD80 |
| Image setup boundary (provisional name) | 1407776A0 | 1407751E0 | 14061CF90 |
| Image upload boundary (provisional name) | 140777440 | 140774F80 | 14061CD30 |

The retained Store Image_Generate2D accepts an image pointer and four
byte-valued color arguments, unlike the reference's general pixel-buffer
prototype. It sets up a 1x1x1 RGBA8 UNORM image (format 28, flags 3)
and uploads one pixel to face/mip zero. The 1x4 lightmap-intensity images
contain white RGB and floor(255/N) alpha in the first texel, followed by
three zero texels. Several registrations share the same original body.
The exact identity-normal texel is (128,128,255,128); linear gray is
(180,180,180,128). Preserve these values rather than assuming full alpha.

## Reproduction

On Linux x86-64 with g++ and the original files named t6mp.exe, t6zm.exe,
t6sp.exe in a local directory:

    python tests/verify_store_image_builtin.py /path/to/store/files

Executed successfully: 1054 comparisons per build, 3162 total. The replay
copies only the 31 small constructor bodies into local executable memory,
redirects their two GPU-facing callees to capture stubs, and compares
setup/upload arguments and all payload bytes against authored C++.
The source also compiles as a Windows x64 COFF object using clang.
This is not a full Windows hybrid link or GPU rendering test. No original
code bytes are committed. No function is marked matches in records/functions.tsv:
the separate test is not yet wired into the repository's standard differential
runner. No enhanced redirects are installed.

## Next backend boundaries

The setup callee writes 16-bit image width/height/depth at +0x18/+0x1A/+0x1C.
Its resource creation branches on flags 4 and 8 (cube / volume candidates,
respectively); 2D is the remaining branch. The upload callee uses the image's
view, obtains the underlying resource and descriptor, computes subresource
and row pitch, and calls the D3D11 context UpdateSubresource slot (+0x180).
The type-4 branch tail calls a separate upload path. Those GPU-facing bodies
are not reconstructed by this change.

In the MP regular upload branch, the observed DXGI-format switch calculates
pitch from max(1,width>>mip): formats 10,11,28,35,41 multiply by 4; 65 is
unchanged; 71 uses ceil(width/4)*8; 74,77 use ceil(width/4)*16; 85 doubles.
Other switch entries go to an early exit. This is the observed original
path, not a general format-size table (notably format 10). Equivalent
arithmetic and call slots are visible in the ZM and SP upload candidates;
full switch-table and resource-type parity remains to be validated.

Vulkan should reuse the built-in image payload semantics, but replace
the setup/upload implementation with native VkImage allocation, staging
and explicit transitions once the underlying resource contracts are recovered.
No Vulkan implementation or renderer migration is claimed here.

## Image memory accounting and resource creation

Two further functions have been reconstructed, with provisional Store ABI
names (not claims of recovered original source identifiers):

| Function | MP VA | ZM VA | SP VA |
| --- | --- | --- | --- |
| Store_ImageTrackMemory | 140776EA0 | 1407749E0 | 14061C790 |
| Store_ImageMipBytes | 140776FF0 | 140774B30 | 14061C8E0 |

Their contiguous code and full jump table match across the three originals
after normalizing only image-relative address operands. The mip-size
routine uses unsigned 32-bit arithmetic and returns zero for unsupported
formats. The caller reads picmip bytes at +0xC and +0xD and writes two
32-bit memory counters at +0x10 and +0x14. Flags 1, 2 and 4 respectively
bypass picmip, suppress the mip chain, and multiply total size by six.
The full record has not yet been recovered; the implementation touches
only the observed fields. These values are engine accounting values, not
actual Vulkan allocation sizes.

    python tests/verify_store_image_memory.py /path/to/store/files

Executed on Linux x86-64 with the original jump tables intact:
13,500 mip-byte comparisons and 8,000 whole-buffer accounting comparisons
per executable, 64,500 total. Windows x64 COFF object compilation also
passed. No GPU calls or service calls are involved. These tests are not
registered in the standard differential runner and do not assert full
engine integration.

The regular upload format-switch index table (76 entries) and all six
relative destination offsets are identical across MP/ZM/SP. The original
mip-size table differs from this upload-pitch table: formats 10 and 11
account for eight bytes per texel but the regular upload path uses four
bytes per width unit. Do not use the accounting or upload switch as a
universal Vulkan format-size table.

The setup callee's three resource creation destinations are also identified
by branch flags, the image type byte written at +8, and D3D11 device
vtable slots (verified in all three PEs):

| Candidate role | Image type | MP VA | ZM VA | SP VA |
| --- | --- | --- | --- | --- |
| Image_Create2DTexture_PC | 3 | 14073B7D0 | 140739300 | 1405DE8C0 |
| Image_Create3DTexture_PC | 4 | 14073B990 | 1407394C0 | 1405DEA80 |
| Image_CreateCubeTexture_PC | 5 | 14073BAA0 | 1407395D0 | 1405DEB90 |

Each uses CreateShaderResourceView (+0x38) following CreateTexture2D
(+0x28) or CreateTexture3D (+0x30). They have equal corresponding unwind
body lengths (437/258/248 bytes respectively) and the same type writes.
No full descriptor, error, or resource lifetime parity is claimed yet;
these are not bound by this commit.

Two propagated MP matcher labels also merit review: R_SetViewportStruct
at 1407645E0 initializes a 0x1B70-byte source-state object and copies
0xF30 bytes of input before resetting constant data, unlike the
reference's small viewport setter; R_GetClearColor at 140719390 performs
render-target/state operations and takes a second input, unlike the
reference's simple clear-color getter. Do not adopt the current generated
labels as verified ABI mappings. The generated analysis is unchanged.

The next native renderer work is descriptor extraction and exact texture
upload semantics, then render-target lifecycle, shader bindings and
command submission. Keep original memory accounting separate from Vulkan
device memory requirements and allocation alignment.

## Exact resource descriptor reconstruction

The three resource creation candidates have identical contiguous code
across MP/ZM/SP after relocating 15 verified RIP-relative global
references. Isolated replay captures the texture and SRV descriptors,
the initial-data pointer, writes to the image type/dimensions and
resource creation/view/release order. The retry flag is zero in this
test; failure/retry behavior is not reconstructed.

| Constructor | 2D | Volume | Cube |
| --- | --- | --- | --- |
| Image type | 3 | 4 | 5 |
| Texture descriptor size | 44 | 36 | 44 |
| Array layers | 1 | n/a | 6 |
| Usage | DEFAULT | DYNAMIC | DEFAULT |
| CPU access | 0 | WRITE | 0 |
| SRV dimension | 2D or 2DMS | 3D | CUBE |

2D flags 0x20000 and 0x40000 control attachment bind flags and
multisampling respectively. Formats 20/40/45 use typeless resource
formats 19/39/44 and SRV formats 21/41/46; format 27 uses SRV 28.
The other 2D formats keep their original format, and 3D/cube use
their given format without remapping. All dimensions are truncated to
16 bits, exactly as in the original. Mip count is passed through.
The cube path sets the texture-cube misc flag. The 3D path has an
unused sixth argument slot (caller setup leaves it unspecified).

The new Store_DescribeImage2D/3D/Cube helpers reproduce only the
descriptor and image-metadata construction portion, not the original
COM functions themselves. They intentionally have no executable symbol
binding or runtime redirect. Vulkan will use the recovered intent rather
than creating D3D11 descriptors or emulating COM.

    python tests/verify_store_image_descriptor.py /path/to/store/files

Executed successfully on Linux x86-64: 6,000 comparisons per executable
(18,000 total), covering 100 format values, four flag combinations,
five sample counts, random dimensions, mip levels and sample quality.
Original resource creation calls are mocked, so this includes invalid
descriptor combinations and does not establish actual GPU acceptance.
The previous 67,662 constructor and memory-accounting comparisons also
passed again. No actual GPU, full hybrid build or resource-error replay
has been performed. The source tree and generated analysis layout are
unchanged.

## Regular texture upload contract

Store_PlanImageUpload reproduces the decision and arguments of the
regular upload boundary (Store_ImageUploadData), not the actual device
call. The exact switch index and target tables match across all three
pinned originals, as does the body after normalizing image-relative
addresses and the five global references.

| Image type | Behavior |
| --- | --- |
| 3 (2D) | UpdateSubresource if format supported |
| 4 (3D) | Delegate to volume uploader, ignoring face argument |
| 5 (cube) | UpdateSubresource if format supported |

Width is read as uint16, shifted by the x86 masked mip count and
clamped to at least 1. The subresource index is face * actual resource
descriptor mip count + mip, with 32-bit wrap. Row-pitch cases are
10/11/28/35/41 = 4*width, 65 = width, 71 = 8*ceil(width/4),
74/77 = 16*ceil(width/4), 85 = 2*width. Other formats skip the GPU
call altogether. The original supplies a null destination box and zero
depth pitch, obtains/releases the resource from its SRV, and enters
and leaves the context critical section around the update.

The volume delegate is at MP 1407770F0, ZM 140774C30, SP 14061C9E0.
Its internal Map/Unmap and per-slice copying have not been reconstructed
yet. Do not use the regular 2D row-pitch table as a volume layout or
a universal Vulkan format table.

    python tests/verify_store_image_upload.py /path/to/store/files

Executed successfully on Linux x86-64: 18,900 comparisons per build
(56,700 total), including unsupported formats, boundary dimensions,
masked shifts, randomized face and descriptor mip counts, and volume
dispatch. Captured GPU arguments and ordering are compared with the
C++ upload plan; actual data transfer, locks and volume copy are
mocked. No runtime binding is installed. The descriptor helpers from
the previous commit also compiled successfully as Windows x64 COFF.

## Full upload bodies (regular and volume)

The earlier Store_PlanImageUpload helper is not a reconstruction of a
complete original function. This pass adds the full Store_ImageUploadData
and Store_ImageUploadVolume bodies in src/gfx_d3d/r_image_upload_native.cpp.
Both have void return; the volume ABI is (image, format, mip, pixels).
The ordinary path obtains/releases the view resource, reads the actual
resource mip count, locks the context, and calls UpdateSubresource.
The volume path maps each slice with WRITE_DISCARD, copies tightly packed
or padded rows, unmaps, advances the source, and releases the resource
after leaving the context lock. It reads the image mip count at +0x1E.
The volume source-slice size and row pitch use distinct format switches:
45,55,83 can advance the source without copying; 10,11,35 can copy rows
without advancing the slice source. Preserve this original behavior.
Unsupported volume formats still Map/Unmap. Original Map HRESULT is
ignored; failed maps are not safe to exercise and are not validated.

    python tests/verify_store_image_full_upload.py /path/to/store/files

Executed against SHA-256-pinned MP, ZM and SP originals on Linux x86-64:
15,000 full-path comparisons per build (45,000 total), with 100 formats,
five dimension triples, five mip indices and tight/padded mapped rows.
Mocked COM calls capture exact destination bytes including padding,
subresource numbers, pitch and call order. The real original dispatch
and both original jump tables execute. Successful Map is mocked, as are
GetResource, GetDesc, UpdateSubresource, lock, release and the CRT copy.
No GPU, complete Windows hybrid build or runtime integration is claimed.
These results supersede the upload-plan-only status. Descriptor-only
helpers and the original setup body remain incomplete.

For the standard reconstruction ledger, the full upload bodies remain
outside records/functions.tsv until the standard differential runner
supports this test. The symbol names are provisional Store ABI labels.

## Complete resource constructors and setup

This pass supersedes the descriptor-only status. The three resource
constructors and Store_ImageSetup now have full C++ bodies in
src/gfx_d3d/r_image_create.cpp. All four return void; the 3D constructor
has an unused sixth argument slot, retained for its Store ABI. Resource
creation and SRV creation each loop until the shared engine retry flag
is clear (not based on HRESULT), then release the temporary resource.
The original does not handle a failed final creation that leaves an
invalid resource pointer; this is not claimed safe.

Setup writes truncated dimensions even when disabled. It reads a dvar
pointer (original name not yet recovered) with Dvar_GetBool semantics,
selects cube before volume before 2D, derives mip levels from bit 1,
and calls the reconstructed memory-accounting function using the original
untruncated dimensions. The unused volume argument is explicitly zero in
the authored body; no observable effect was found.

    python tests/verify_store_image_create.py /path/to/store/files

Executed on Linux x86-64 with the three SHA-256-pinned original PEs:
20,000 comparisons per build, 60,000 total. The four original bodies
execute together with mocked D3D11 COM calls, atoi and accounting
boundary; native and original image bytes, descriptor words, initial
data pointer, accounting arguments and order/count of calls are checked.
The test exercises null/bool/string dvars, 100 formats, ten flag sets,
random dimensions and multisample values, null/non-null initial data
and one to three calls per retry loop. Original bodies normalize
identically across builds after verified address relocation. The native
test uses a local equivalent copy of the existing descriptor helpers;
the checked-in test uses the repository helpers. Windows x64 COFF
compilation passed against the isolated test headers, not the complete
hybrid build. Actual GPU allocation and terminal COM failures remain
unvalidated. No enhanced redirects installed, no standard ledger
promotion before its runner supports these tests.

## Complete image release and render-target shutdown

| Function | MP | ZM | SP |
| --- | --- | --- | --- |
| Image_Release | 14073B6B0 | 1407391E0 | 1405DE7A0 |
| R_ShutdownRenderTargets (name from IW3/IW4) | 140753660 | 1407511A0 | 1405F9F80 |

Both complete bodies normalize identically across the three pinned
originals after relocation. Image_Release subtracts two unsigned
memory counters when the track byte is greater than one and not four,
releases the view if present, clears its pointer and both card-memory
fields only if the view existed, subtracts loaded bytes, and resets
loaded size and map type. The original retains a string conversion
call in the no-view, non-delayed, non-boolean dvar branch. Its result
is ignored. The reference identifies the dvar as r_loadForRenderer;
the exact Store registration is not verified here.

Shutdown iterates 72 32-byte records, releases color then depth view
then image when non-null, zeroes the complete record, releases three
additional images in fixed order, and zeros an eight-byte state field.
The original source name of shutdown and the semantic names of the
three additional images and state are not yet recovered.

    python tests/verify_store_render_release.py /path/to/store/files

Executed successfully on Linux x86-64: 5,120 isolated image-release
cases and 1,280 complete shutdown cases per executable, 19,200 total.
Tests compare original and authored complete image bytes, counters,
ordered release/conversion calls, and zeroed target records.
COM Release and atoi are mocked; no actual GPU, full hybrid build,
or runtime redirects are claimed. The standard ledger is unchanged
until its runner supports the separate replay tests. No original
instruction bytes are committed.

## Program image allocation and complete render-target setup

| Function | MP | ZM | SP |
| --- | --- | --- | --- |
| Image_AllocProg | 14073B740 | 140739270 | 1405DE830 |
| Store_ImageSetupRenderTarget | 140752470 | 14074FFB0 | 1405F8D90 |

Image_AllocProg returns a pointer to a 0x68-byte program-image record,
sets its category, semantic, name and track, and inserts it into the
2048-entry image hash table. The original hash is a signed-byte XOR
with a multiply-by-33 accumulator, then linear probing. A completely
full table overwrites the slot reached on the 2049th advance; this
original quirk is retained. Index bounds are assumed as in the original.

Store_ImageSetupRenderTarget merges the reference render-target image
setup with allocation and view creation. It truncates dimensions,
allocates the program image, applies name-specific flags for $scene,
$ssao_csz and $dof_scene_fp16, creates the resource through Store_ImageSetup,
then creates the color or depth view. Color views use a 20-byte
descriptor, depth views 24 bytes. Color format 27 remaps to 28;
the special target at array index 4 uses a multisampled view for
sample counts above one. Color creation repeats on the original
retry flag, depth creation does not. The temporary resource is
released and the target dimensions written. The exact Store source
name is provisional (the reference Image_SetupRenderTarget has a
different signature).

    python tests/verify_store_image_prog.py /path/to/store/files
    python tests/verify_store_render_target_create.py /path/to/store/files

Executed on Linux x86-64 against all three pinned Store originals:
4,608 allocator comparisons and 12,800 complete target-setup comparisons
per executable (52,224 combined). The allocator test executes its entire
original body and compares image records, return identity and the hash
table; the target test captures allocation, resource setup and COM
calls and compares descriptor contents, flags, target metadata and
ordering. All corresponding normalized instruction bodies match.
Actual GPU allocation, combined end-to-end Windows hybrid execution and
terminal resource failure are not validated. No enhanced redirect or
standard differential ledger promotion is introduced.

## Paired color/depth targets and extra-camera lifecycle

| Function | MP | ZM | SP |
| --- | --- | --- | --- |
| Store_InitSizedTargetWithDepth | 140752660 | 1407501A0 | 1405F8F80 |
| R_InitExtraCamRenderTargets | 140753700 | 140751240 | 1405FA020 |
| R_ShutdownExtraCamRenderTargets | 140753840 | 140751380 | 1405FA160 |

All three return void. The first retains the seven-slot Store call ABI
with unused fourth and sixth slots. Color dimensions are signed-clamped
to at least one, then narrowed to 16 bits; the dedicated depth resource
uses the original untruncated width and height. Both creation calls
repeat on the shared retry flag, then the temporary resource is released.
The initializer updates a 24-byte settings record and creates six pairs
at target indices 19–24, with program image indices 29–34 and formats
28,41,28,28,28,28. Teardown clears the enabled byte, releases both views
and the image for each target, then zeros each complete target record.

    python tests/verify_store_extra_cam.py /path/to/store/files

Executed on Linux x86-64 with pinned MP/ZM/SP binaries and GNU objdump:
6,144 comparisons per build, 18,432 total. The original bodies match
after relocating only enumerated references. The initializer executes
the actual original paired-target helper; the test captures its color
setup boundary, COM creation/release and image release. It checks all
72 records, settings, call arguments and order, including signed and
truncated dimensions and one to three retries. No actual GPU execution,
terminal COM failure, or full Windows hybrid build is claimed.
The standard differential ledger is unchanged.

## Static and dynamic vertex/index buffer lifecycle

| Function | MP | ZM | SP |
| --- | --- | --- | --- |
| Load_IndexBuffer | 140738A80 | 140736630 | 1405DF580 |
| Load_VertexBuffer | 140738B30 | 1407366E0 | 1405DF630 |
| R_InitDynamicVertexBufferState | 140738C00 | 1407367B0 | 1405DF700 |
| R_InitSkinnedVertexBuffers | 140738CB0 | 140736860 | 1405DF7B0 |
| R_ShutdownSkinnedVertexBuffers | 140738D30 | 1407368E0 | 1405DF830 |

All five return void. The static index loader multiplies the element
count by two, uses immutable usage and index binding, and leaves the
output unchanged when loading is disabled. The vertex loader uses the
byte count directly, immutable usage and vertex binding, and clears
the output when loading is disabled or input data is null. The dynamic
state uses a 24-byte record (used, total, buffer, verts) and a two-slot
Store ABI, creates a CPU-write dynamic vertex buffer when enabled, and
clears verts regardless of the gate. Skinned initialization iterates two
states, computes bytes from maxSkinnedVerts at definition offset 8
times 32, allocates backing memory and calls a nonreturning failure
handler if allocation fails. That general allocator and fatal handler
are still original-engine boundaries, not reconstructed here.
Shutdown releases non-null buffers and VirtualFree's their backing
memory using MEM_RELEASE, preserving other state fields. The original
retry loop clears the buffer before repeating; a nonzero retry flag
after release would dereference null. This original quirk is retained
but not executed by the test.

    python tests/verify_store_buffer.py /path/to/store/files

Executed against the three SHA-256-pinned originals: 23,520 cases per
build, 70,560 total. The test compares complete state records, exact
D3D buffer and initial-data descriptors, output pointers, event order,
signed/overflowing sizes, null data, disabled/boolean/string dvars,
one to three creation retries, and both allocation-failure branches.
COM, virtual memory and the fatal handler are mocked; fatal control
flow is tested by escaping the isolated invocation. Terminal COM
failure, real GPU allocation, real virtual allocation and full
Windows hybrid integration are not verified. The Win32 import
declaration for VirtualFree is added to the reconstruction SDK shim.
No runtime redirects or standard ledger promotions are introduced.

## Render-target switching, clears and view state

| Function | MP | ZM | SP |
| --- | --- | --- | --- |
| Store_ResetWorldMatrix | 140764F20 | 140762A60 | 14060AC80 |
| Store_Set3DView | 140764FC0 | 140762B00 | 14060AD20 |
| R_SetRenderTarget | 140766F00 | 140764A40 | 14060CD20 |
| Store_ClearScreen | 1407670F0 | 140764C30 | 14060CF10 |

All four complete bodies return void (no caller-consumed return).
Three names are provisional. The target-switch reference is
R_SetRenderTarget; Store passes the two-pointer context indirectly.
The clear body merges the reference's clear wrapper/internal path
and does not read a viewport argument. Mask bit 4 clears color if its
view exists; mask bits 0/1 clear depth/stencil even if the depth view
is null. Switching the current target is a no-op. Otherwise the
shader-image cache is scanned, aliases are unbound via PSSetShaderResources,
and color/depth attachments are compared by view identity. A changed
color view resets viewport bounds and depth range; a changed color
or depth view triggers OMSetRenderTargets and RSSetViewports. The
target ID, view mode and viewport-dirty byte are then updated.
The matrix reset increments seven 16-bit versions, copies identity,
and subtracts camera-relative origin. The view setter copies 0x150
bytes and calls that reset after interpreting the flag with UCOMISS/JE
(including unordered values).

    python tests/verify_store_state.py /path/to/store/files

Executed successfully on Linux x86-64: 18,432 comparisons per build,
55,296 total. The test checks full source/state byte snapshots and
mocked COM arguments, including target equality, alias removal,
attachment changes, viewport state, clear masks and view-mode changes.
All four normalized bodies and the original identity matrix agree
across the SHA-256-pinned MP/ZM/SP executables. The current tests use
valid target indices and bounded slot counts, and do not assert actual
GPU behavior, a full command-buffer layout or a Windows hybrid build.
No runtime redirects or standard-ledger promotions are introduced.

## Pipeline state objects, shader creation, sampler cache, pass setup, dynamic uploads and command-buffer submission

| Function | MP | ZM | SP |
| --- | --- | --- | --- |
| R_InitDynamicMesh | 14071B200 | 140718DB0 | 1405C2CA0 |
| RB_UploadDynamicBuffers | 140736BA0 | 140734750 | 1405D7680 |
| Load_CreateMaterialPixelShader | 140719C70 | 140717820 | 1405C07E0 |
| Load_CreateMaterialVertexShader | 140719D10 | 1407178C0 | 1405C0880 |
| Store_CreateStateBits | 140719AB0 | 140717660 | 1405C0620 |
| R_HW_CreateBlendState | 1407665C0 | 140764100 | 14060C320 |
| R_HW_CreateDepthStencilState | 1407666D0 | 140764210 | 14060C430 |
| R_ChangeDepthRange | 14072B110 | 140728CC0 | 1405CC1E0 |
| R_ClearAllStreamSources | 140766400 | 140763F40 | 14060C160 |
| R_ShutdownCmdBufState | 140717650 | 140715200 | 1405BE240 |
| R_DrawIndexedPrimitive | 1407664D0 | 140764010 | 14060C230 |
| R_Resolve | 14072C680 | 14072A230 | 1405CD740 |
| Store_SetState | 14072B330 | 140728EE0 | 1405CC400 |
| Store_SetStreamSource | 14073D540 | 14073B070 | 1405DFEB0 |
| R_HW_ForceSamplerState | 14072AF10 | 140728AC0 | 1405CBFE0 |
| R_UpdateVertexDecl | 140774530 | 140772070 | 140615CC0 |
| R_SetupPass | 140774620 | 140772160 | 140615DB0 |
| R_SetIndexDataIndexCount | 1407743E0 | 140771F20 | 140615BA0 |
| Store_SetVertexData | 140774700 | 140772240 | 140615E90 |

These nineteen functions form the core D3D11-to-Vulkan hardware boundaries
for the renderer: dynamic mesh allocation (`R_InitDynamicMesh`), render-thread
buffer upload (`RB_UploadDynamicBuffers`), dynamic ring-buffer index and
32-byte-stride vertex uploads (`R_SetIndexDataIndexCount` and
`Store_SetVertexData`), shader creation from fastfile DXBC bytecode
(`Load_CreateMaterialPixelShader` and `Load_CreateMaterialVertexShader`),
decoding the engine's 64-bit `stateBits[2]` into blend, depth-stencil and
rasterizer state descriptors (`R_HW_CreateBlendState`,
`R_HW_CreateDepthStencilState` and `Store_CreateStateBits`, which inlines
`R_HW_CreateRasterizerState` and reads `varGfxStateBits` directly), cached
256-entry sampler creation and binding (`R_HW_ForceSamplerState`), pass and
pipeline binding (`Store_SetState`, `Store_SetStreamSource`,
`R_UpdateVertexDecl` with inlined `R_SetVertexShader`, and `R_SetupPass` with
inlined `R_SetPixelShader`), viewport depth-range updates
(`R_ChangeDepthRange`), stream and resource unbinding
(`R_ClearAllStreamSources` and `R_ShutdownCmdBufState`), constant-buffer
flushing with indexed triangle submission (`R_DrawIndexedPrimitive`), and
MSAA or single-sample render-target resolution (`R_Resolve`).

All normalized instruction bodies and read-only lookup tables
(`s_cullTable`, `s_blendTable`, `s_blendOpTable`, `s_depthTestTable`,
`s_stencilOpTable`, `s_stencilFuncTable`, `s_constantBufferSize`,
`s_filterTable`, `s_mipFilterTable`) match across the SHA-256-pinned MP, ZM
and SP executables (`RB_UploadDynamicBuffers`, `R_SetIndexDataIndexCount` and
`Store_SetVertexData` in SP call out-of-line `R_LockVertexBuffer` at
`1405DF500`, which is inlined in MP and ZM).

    python tests/verify_store_buffer.py /path/to/store/files
    python tests/verify_store_pipeline_state.py /path/to/store/files
    python tests/verify_store_state.py /path/to/store/files

CI runs these, with every other three-exe `tests/verify_store_*.py` script, in
`.github/workflows/store-replay.yml`.

The command-buffer state is read through named fields: `GfxCmdBufState`,
`GfxCmdBufPrimState` (`include/gfx_d3d/r_state_store.h`) and `Material`,
`MaterialTechnique`, `MaterialPass`, `MaterialVertexDeclaration`
(`include/gfx_d3d/r_pipeline_state_store.h`), with the server PDB's names at the
Store's offsets (checked by `static_assert`), and the state descriptions are the
D3D11 structures. The depth range is reversed: `depthRangeNear` is the larger
viewport depth, so the scene draws in [0, 0.984375] and the view model and the
"full" range in [0.984375, 1], as on the server. `Store_SetVertexData` has no
capacity check (`records/bugs.tsv` B0030).

The second batch adds the shader-argument path (code, material and literal
constants, code and material samplers, per-object arguments), the view and
matrix state (`R_BeginView`, the `R_Derive*` matrices, `R_GetCodeMatrix`,
viewports, 2D), `R_InitCmdBufState`, `R_DrawCall`, vertex-declaration building and
release, reflection probes, BSP streams and the static-model draws, with
`GfxCmdBufSourceState` mapped. `tests/verify_store_state.py` replays its state
functions on all three exes; the rest are checked on MP by the differential tests,
and their ZM and SP copies have the same instruction sequences. Found on the way:
technique-set release dereferences a cleared pointer when the device retries
(B0031), material constant and texture lookups have no end-of-table check (B0032),
and multi-row code pixel constants leave stale cache tags (B0033).

Executed on Linux x86-64 against all three pinned Store originals:
30,240 buffer and dynamic-mesh comparisons per build (90,720 total),
28,560 pipeline-state, shader, sampler, pass, stream, draw and resolve
comparisons per build (85,680 total), and 18,432 render-target and view-state
comparisons per build (55,296 total), plus Unicorn differential verification
against `t6mp_msstore` in `tests/differential/test_rb_backend.py` and
`tests/differential/test_r_state.py` (70 passed, 0 failed in `gfx_d3d`).
