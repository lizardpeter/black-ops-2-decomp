# Zones: the fastfile container and the zone header

Reader: `tools/assets/fastfile.py` (container) and `tools/assets/zone.py` (zone header and asset list). Measured on
all 229 uploaded zones: 218 from the Store install (`zone/all`, `zone/english`) and 11 Season Pass maps.

## 1. File header

| offset | size | field | rule and source |
|---:|---:|---|---|
| 0x00 | 8 | magic | `TAff0100` signed and encrypted (Steam), `TAffu100` unsigned client (Store), `TAsvu100` unsigned server. Store `DB_LoadXFile` 1401F7D00 compares all three at 1401F7E2B–1401F7E67 (server `ValidateFileHeader` 005382E0); anything else: "Fastfile for zone '%s' is corrupt or unreadable." (140943AC0). A server zone on the client fails with "file not supported" (140943BC0). |
| 0x08 | 4 | version | 0x93 (147), little-endian. Store 1401F7E73. Older: "out of date (version %d, expecting %d)"; newer: "newer than client executable". The server also recognises the byte-swapped value as "the WRONG PLATFORM" (console zones are big-endian). |

Every uploaded Store and Season Pass zone is `TAffu100`, version 0x93.

## 2. Blocks

From offset 0x0C the file is a run of blocks, each a little-endian u32 length followed by that many bytes of raw
deflate (zlib window bits -15):

- Each block is inflated **on its own** into at most 0x8000 bytes (server `DB_DecompressIOStream` 005379F0: a fresh
  `inflateInit2(-15)`, `avail_out` 0x8000, `inflate(Z_FINISH)` must return `Z_STREAM_END`, fewer than 4 input bytes
  may be left over). Lengths are below 0x8000 (`AdvanceRead` 00537E60 asserts it).
- The game reads with four streams in turn (`g_NumStreams` = 4, `ValidateFileHeader`), but they take the blocks in
  file order, so the zone data is simply every block's output **concatenated in file order**.
- **Ring rule.** The file is streamed through a 512 KB ring (`g_load.ioBuffer`, 0x80000 bytes). A length is never read
  across the ring's end: when fewer than four bytes are left before a multiple of 0x80000 in the file, those bytes are
  skipped (they hold leftovers, not zeros) and the length is read at the boundary (`AdvanceRead`:
  `if (ioBuffer + 0x80000 < pos + 4) pos = ioBuffer`). Block *data* does cross the boundary (`DB_DecompressIOStream`
  inflates the two pieces). Measured: `la_1b.ff` has a length at file offset 0x6DFFFFE, read at 0x6E00000.
- A length of 0 ends the file; only zero bytes follow (checked on every zone).

## 3. XFile

The first 0x28 bytes of the zone data (server `DB_LoadXFile` 005385A0: `DB_LoadXFileData(file, 0x28)`):

| offset | field | rule |
|---:|---|---|
| 0x00 | `size` | bytes of zone data after the XFile; equals the inflated total minus 0x28 in every zone |
| 0x04 | `externalSize` | external (streamed) data size |
| 0x08 | `blockSize[8]` | the size of each XBlock the loader allocates (`DB_AllocXBlocks`) |

## 4. XAssetList (x64)

Next, the asset list, **in the x64 layout** (the server reads it as 0x18 bytes on x86, `DB_LoadXFileData(&g_varXAssetList, 0x18)`;
the Store's is 0x30):

| offset | field |
|---:|---|
| 0x00 | `stringList.count` (u32, 4 bytes padding) |
| 0x08 | `stringList.strings` (8-byte pointer) |
| 0x10 | `dependCount` (u32, padding) |
| 0x18 | `depends` (pointer) |
| 0x20 | `assetCount` (u32, padding) |
| 0x28 | `assets` (pointer) |

Pointers in the stream (server `Load_*Ptr`, e.g. `Load_LocalizeEntryPtr`): `0xFFFFFFFF` means the data follows inline,
`0xFFFFFFFE` inline and recorded for later references (`DB_InsertPointer`), 0 is null, and any other value refers to
something already loaded (`DB_ConvertOffsetToAlias`). In the Store zones the markers are the 32-bit values
zero-extended to 8 bytes (measured).

Then, measured on all 229 zones:

- the script-string pointer array (`count` × 8 bytes) and, for each `0xFFFFFFFF` entry, a null-terminated string;
- the dependency names the same way (no uploaded zone has any);
- the asset array, **unaligned** right after the strings: `assetCount` entries of 16 bytes, a u32 `XAssetType`, four
  bytes of padding left uninitialised (`CD CD CD CD`), and the 8-byte header pointer.

Each entry is loaded by `Load_XAsset` → `Load_XAssetHeader` (Store 14020FC10), which dispatches on the type to the
loaders listed in docs/assets.md. Decoding the assets themselves in the x64 layout is the next step.

## 5. Encrypted containers (Steam, community PC zones, Xbox 360)

Reader: `tools/assets/fastfile_encrypted.py` (test: `tests/assets/test_fastfile_encrypted.py`, on made-up zones). The
blocks are section 2's, with the ring rule, but each is Salsa20-encrypted first. The rules are from the Xbox 360 client:

| what | rule | CoDMP_X360 |
|---|---|---|
| authentication header | in `TAff0100` files, 300 bytes after the 12-byte header: `PHEEBs71`, 4 bytes, the zone's name (32), an RSA signature (256) | DB_AuthLoad_Init 82418B78 |
| IV table | 800 entries of 20 bytes, filled with the zone's name, each character four times, repeating | 82418B78 |
| a block's IV | block k of stream s (four streams in turn): the first 8 bytes of entry (4k + s) % 800 | DB_AuthLoad_GetIV 82418900 |
| table update | SHA-1 of the decrypted, still deflated block, XORed into entry (4(k + 1) + s) % 800 | DB_AuthLoad_AddChecksum 82418728 |

Console files are big-endian and version 146 (ValidateFileHeader 8241C5D8). Their asset types are the PC's with
`pixelshader` added after `material` and `texturelist` after `glasses` (the client's g_assetNames), so every later type
is numbered differently. The x86 and the Xbox 360 XAssetList have the same 0x18-byte layout.

`TAffu100` does not say whether a file is encrypted: the Store's are plain, community tools' x86 ones (OpenAssetTools)
are encrypted, without the authentication header, and take the file's name as the zone's. The PC key is
OpenAssetTools'; it was not located in the PC exes.

## 6. Steam (x86) and Store (x64) copies of the same map

Measured on `zm_transit` and `so_zclassic_zm_transit`, which are uploaded in both forms. They are separate builds of
the same content, not a re-layout: `zm_transit` lists 3,254 assets in Steam's and 3,265 in the Store's, in a different
order and with different script strings. A converter's output can therefore be compared asset by asset, by name, not
byte by byte.

Their shaders are compatible. Of `zm_transit`'s 3,218 Steam and 3,266 Store shaders, all are shader model 4.0 from the
same compiler (HLSL 9.29.952.3111), and the shared constant buffers have the same names, variable counts and sizes
(`PerSceneConsts` 113 / 2432 bytes, `dlights` 10 / 192, `PerObjectConsts` 54 / 1040). 3,139 names are in both, 739 of
them with identical code. *Not checked*: each variable's offset, and drawing with a Steam shader in the Store build.
