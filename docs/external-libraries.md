# External libraries

The Store exes statically link a set of open-source libraries. Their published source is in `external/`, at the versions
the exes contain, so nobody has to decompile them.

| Library | Version | Compiled in CI | Licence | How the version is known |
|---|---|---|---|---|
| [libvpx](../external/libvpx-1.1.0) | 1.1.0 | yes | BSD-3-Clause (libvpx), ISC (nestegg) | Version strings `WebM Project VP8 Decoder/Encoder v1.1.0`; 148 assembly routines found byte for byte |
| [libpng](../external/libpng-1.5.12) | 1.5.12 | yes | libpng | Version string `1.5.12` |
| [zlib](../external/zlib-1.2.3) | 1.2.3 | yes | Zlib | `inftrees.c`'s `lext` table ends in 201, 196, which only 1.2.3 has |
| [libjpeg](../external/libjpeg-6b) | 6b | yes | IJG | Version string `6b  27-Mar-1998`; all 123 messages |
| [speex](../external/speex-1.1.9) | 1.1.9 | yes | BSD-3-Clause | Version string `speex-1.1.9`; every codebook |
| [flac](../external/flac-1.2.1) | 1.2.1 | yes | BSD-3-Clause; include/share/alloc.h LGPL-2.1+ | Vendor string `reference libFLAC 1.2.1 20070917` |
| stb_image (not in `external/`) | 1.x | no | public domain | `load_jpeg_image_yuv` 1405FC0C0, a changed copy; the exact version isn't known |
| [libtomcrypt](../external/libtomcrypt-1.17) | 1.17 | yes | public domain | Source paths (`libs/libtomcrypt-1.17/src/...`); AES, Blowfish and Tiger tables |
| [libtommath](../external/libtommath-0.41) | 0.41 | yes | public domain | `libtommath-0.41` in the server PDB; prime table |
| [libHttpClient](../external/libHttpClient) | e169f59 (2024-03-05) | no | MIT | Best fit of every 2022-2024 commit's string literals: has all 174 linked strings and the fewest the exe lacks; March 2024, like the GDK in `.xbld` |
| [xbox-live-api](../external/xbox-live-api) | 8744d20 (GDK 2406) | no | MIT | **Nearest public revision, not exact.** The exe has build `2024.03.20240404.1`, never published; this one (GDK 2406) has all its strings, GDK 2310 lacks one |
| [rapidjson](../external/rapidjson) | bc90fbc (2023-08-02) | no | MIT | xbox-live-api's submodule at that revision; not checked against the exe |

## Status

- **The original versions aren't linked into the reconstruction yet.** The faithful build's library functions still
  resolve to the original exe. They don't count in `STATUS.md`.
- **Not behaviour-tested yet.** The check below proves which version the exe has. It doesn't prove the exe's copy is
  unmodified: that takes a differential test per function.
- **zlib is an edited copy in the game.** The server PDB lists `zlib/*.cpp` with the game's own allocator hooks and an
  `unzip.cpp`. `external/` has the original 1.2.3, with minizip in `contrib/`.
- **libHttpClient and xbox-live-api are source only.** They need the GDK's headers, and xbox-live-api also needs XAL,
  which isn't open source. The enhanced build blocks these services, so it doesn't need them.
- **libvpx's `nestegg`** comes with 1.1.0 but isn't in the exe: the game reads `.webm` files with a function of its own
  (140483BD0). Its writer (14048B700, 14048BEF0) looks built on `libmkv`.
- **FLAC 1.2.1's `include/share/alloc.h` is LGPL**, unlike the rest of libFLAC. The enhanced build's 1.5.0 has it under
  the BSD licence.

Not here because they have no public source: DemonWare, Havok Script, NVAPI and TXAA, Bink, XAL.

## Current releases in the enhanced build

The faithful build keeps the versions above. The enhanced build replaces them, one library at a time, with the current
release (`ENHANCED` in `tools/external/libraries.py`), compiled into the enhanced DLLs by `tools/build_recon.py`:

| Library | Original | Enhanced | Patch |
|---|---|---|---|
| [zlib](../external/zlib-1.4) | 1.2.3 | 1.4 | P0100, P0143 |
| [libpng](../external/libpng-1.6.59) (reading only) | 1.5.12 | 1.6.59 | P0101 |
| [Opus](../external/opus-1.6.1), instead of Speex | 1.1.9 | 1.6.1 | P0102 |
| [FLAC](../external/flac-1.5.0) (decoding only) | 1.2.1 | 1.5.0 | P0104 |
| [libtomcrypt](../external/libtomcrypt-1.18.2) (key exchange only) | 1.17 | 1.18.2 | P0140 |
| [libtommath](../external/libtommath-1.3.0), under it | 0.41 | 1.3.0 | P0140 |
| [libvpx](../external/libvpx-1.17.0) (VP8 only) | 1.1.0 | 1.17.0 | P0141 |
| [libjpeg-turbo](../external/libjpeg-turbo-3.2.2), instead of libjpeg | 6b | 3.2.2 | P0142 |
| libjpeg-turbo, instead of stb_image's JPEG reader | 1.x | 3.2.2 | P0142 |

**zlib (P0100).** Every caller in the exe has `inflateInit2_` and `inflateEnd` inlined, so it allocates and frees zlib
1.2.3's `inflate_state` itself. `enhanced/zlib/inflate.cpp` keeps the fields those callers use at the start of that
0x2548-byte allocation and puts zlib 1.4's smaller state behind them. The exe's zip reader and libpng call the new inflate.

**zlib's deflate (P0143).** Six places compress, through three functions with the settings built in (level 1, raw, 8 KB
window, least memory). `enhanced/zlib/deflate.cpp` replaces the three and keeps the settings.

**libpng (P0101).** The exe uses libpng for one thing, the menus' downloaded thumbnails. `enhanced/ui/ui_png_reader.cpp`
replaces the three functions around it and keeps the few libpng 1.5.12 structure fields the exe's thumbnail viewer
touches itself. The build reads only; its options are `external/config/libpng-1.6.59/t6.dfa`.

**Opus (P0102).** Speex's own authors replaced it with Opus. The build is the float one for SSE2, without the neural
`dnn/` parts; its options are `external/config/opus/config.h`. `enhanced/groupvoice/voice_codec.cpp` is all that calls it.
The packets are Opus's own, so voice works only between players on the enhanced build.

**FLAC (P0104).** The exe's stream code calls five libFLAC functions and nothing inside the library;
`enhanced/sound/flac_decoder.cpp` replaces four, and the exe's fifth, which reads the state, still fits.
`external/config/flac-1.5.0/` holds the options, a stand-in for `share/compat.h` without the Windows file headers, and
`stream_decoder_t6.c`, which compiles upstream's decoder and turns off its filling in of missing frames.

**libtomcrypt and libtommath (P0140).** Players' games agree on a session key through five libtomcrypt functions, which
`enhanced/demonware/ecc.cpp` replaces together. `external/config/libtom/` holds the options (the P-224 curve and what it
needs, nothing else), the random numbers from `bcrypt.dll`, and `ecc_t6.c`, which also checks a peer's key more strictly.
1.18.2 has an error of its own on Windows: two of its decoders add a length of up to four bytes to a position in 32 bits,
so a peer's key with a length near 4 GB passed the check and was read to the end of memory, where 1.17 refuses it.
`der_lengths.c` checks that length first; upstream's files are unmodified.
The exe's other uses stay: the Tiger hash and the AES and Blowfish ciphers of the YouTube login, whose code in 1.18.2 is
1.17's (only their self-tests changed), and the Yarrow generator, which nothing draws from now.

**libvpx (P0141).** The game calls nine libvpx functions, for its `.webm` movies and its video stream, and
`enhanced/webm/vpx_codec.cpp` replaces them together. 1.17.0 lays out its settings and pictures differently, so
`external/config/libvpx-1.17.0/vpx_t6.c` translates them; that folder also has the generated headers (its `options.h` says
from which options) and the few Windows declarations the library needs. Its x86 assembly is kept, so building the enhanced
DLLs needs `nasm`. Checked outside the game too, with the exe's own copy and this one running natively under Wine: 18 of
the game's 1280x720 movies (up to their first 2,000 frames, 23,200 in all) come out the same bit for bit, in about the same
time, and encoding takes 12 to 32 percent less time, with several threads as well.

**libjpeg-turbo (P0142).** It keeps libjpeg 6b's interface and results, and is the one still maintained of its successors.
The exe has libjpeg only to write screenshots, all of it inlined in one function, which
`enhanced/gfx_d3d/jpeg_buffer.cpp` replaces. Downloaded pictures went through a copy of stb_image 1.x that the game had
changed to give back brightness and color planes; `enhanced/webm/jpeg_picture.cpp` gets the same from libjpeg-turbo.
`external/config/libjpeg-turbo-3.2.2/` has the options (plain C, no SIMD: the pictures are small) and `t6_jpeg.c`, which
makes the library's calls and stops at the end of every buffer.

### Not replaced

- **The zip reader** (minizip's `unzip.c`, from 1404B6960) is the game's own changed copy, and its file system code copies
  and reads the reader's structures directly, so a new version can't take its place. It opens `.iwd` files; what it unpacks
  goes through zlib 1.4's inflate.
- **libHttpClient, xbox-live-api and rapidjson** serve Xbox Live, which the enhanced build blocks, and need parts of
  Microsoft's kit that aren't public.
- **LZO-Professional 2.02** is a commercial library with no public source or newer public version.
- **libmkv**, which came with libvpx 1.1.0, wrote the video stream's file headers; it was dropped from
  libvpx later, and has no newer version.

## How much of the exes is theirs

`tools/external/extent.py` finds the functions of the three Store exes that belong to these libraries and lists them in
`records/library.tsv`, each with the reason (`how`):

- `item`: it uses a string or table only that library has, or is one of its assembly routines, byte for byte;
- `between`: it lies between two of those, close together, with no function of the game or of XAL among them;
- `callee`: only that library's functions refer to it.

| Library | Multiplayer | Zombies | Campaign |
|---|---:|---:|---:|
| xbox-live-api | 504 | 676 | 584 |
| libHttpClient | 454 | 438 | 469 |
| libvpx | 489 | 287 | 114 |
| libpng | 89 | 69 | 0 |
| libtomcrypt | 65 | 76 | 6 |
| flac | 55 | 40 | 30 |
| libjpeg | 78 | 4 | 4 |
| libtommath | 62 | 0 | 0 |
| zlib | 14 | 25 | 18 |
| speex | 19 | 8 | 8 |
| **All** | **1,829** | **1,623** | **1,233** |

That is what can be shown, so the real share is somewhat higher. It says whose code a function is, not that the exe's copy
is upstream's unchanged: zlib is known to be edited. For xbox-live-api the source is the nearest public revision. `STATUS.md`
gives the total beside the reconstructed functions, never as part of them.

## Tools

- `tools/external/libraries.py`: each library's upstream commit, the files copied and the compile flags; the original
  versions (`LIBRARIES`) and the enhanced build's (`ENHANCED`).
- `tools/external/vendor.py`: copies them. `--check` compares every file with upstream's git blob id
  (`external/manifest.tsv`). Never edit these files; build configuration goes in `external/config/`.
- `tools/external/extent.py`: the functions that are the libraries' (above). CI checks that its evidence is still there.
- `tools/external/check.py`: builds the libraries with mingw-w64 and looks for their constant tables, strings and
  assembly in the three exes. The result is `records/external.tsv`, and CI fails if it changes. The libvpx rows give the
  address of each assembly routine.
