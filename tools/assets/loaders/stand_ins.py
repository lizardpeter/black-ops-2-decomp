"""What the Store loaders use that is not stream loading: addresses, the stream state DB_LoadXFile sets up, and the
stand-ins for calls outside the translated range (docs/assets/loader-translation.md).

Addresses are t6mp_msstore's. Names in comments are the server's (CoDMPServer_PC, db_load.cpp / db_stream.cpp), by
the identifications in records/names.tsv or, where marked, by matching the code shape against the server function.
"""

# DB_LoadXFile (1401F7D00): after the header checks it reads the XFile (0x28 bytes) and allocates the blocks, then
# reads the XAssetList (0x30 bytes) into 143C4AB40 and loads it. load.py does that tail itself (stream_state).
LOAD_XFILE = 0x1401F7D00
READ = 0x1401F7B70             # DB_LoadXFileData(dst, size): copies the next bytes of the inflated zone
# Load_XStringCustom(char **str): copies a null-terminated string from the read buffers to *str and advances the
# stream position by its length, terminator included. Reads the file buffers directly, like READ, so it is a stand-in.
READ_STRING = 0x1402185F0
PUSH_STREAM = 0x140218420      # DB_PushStreamPos(block)
POP_STREAM = 0x1402184B0       # DB_PopStreamPos()
LOAD_STREAM = 0x140218530      # Load_Stream(atStreamStart, ptr, size)
# The texture creator the image loaders call (1401FAFC0, twice): the image's texture field is at *TEXTURE_FIELD and
# its GfxImageLoadDef at **LOAD_DEF. It clears the field before creating the texture (Load_Texture, server 00A60F10:
# the field becomes the D3D texture), and the load def sits in the temp block the next asset reuses, so load.py
# keeps a copy of each load def as the call starts (ZoneLoad.load_defs).
CREATE_TEXTURE = 0x14073BCA0
TEXTURE_FIELD = 0x140E63A58
LOAD_DEF = 0x140E63AA8
LOAD_SCRIPT_STRINGS = 0x1401F8FB0   # Load_ScriptStringList (shape of the server's: its count at +0, list at +8)
LOAD_XSTRING_VAR = 0x1401F8F30      # loads the string pointer at varXString (140E63690)
LOAD_XASSET_HEADER = 0x14020FC10    # Load_XAssetHeader (records/names.tsv)
# DB_LinkXAssetEntry(XAssetEntry *newEntry, int allowOverride) -> XAssetEntry *: adds a loaded asset to the global
# asset pool (hash 143DD0580, entries of 0x18 at 143C6E220: XAsset {type, header} then the zone index and the next
# hash link at +0x12). Every one of the 48 type loaders calls it after loading, the way the server's DB_AddXAsset
# calls DB_LinkXAssetEntry (db_registry.cpp), and replaces its header pointer with the entry's. The header the
# loaders built lives in the temp block (block 0), which the next asset reuses, so the entry holds a copy of it in
# the type's pool, of the size DB_GetXAssetSizeHandler gives (SIZE_HANDLERS). The stand-in does the same for an
# asset no earlier zone loaded: a fresh entry and a copy of the header.
LINK_ASSET = 0x140212B30
SIZE_HANDLERS = 0x1408E7A20   # DB_GetXAssetSizeHandler: per type, a function returning its header size

# Stream state (the globals DB_LoadXFile sets before loading the asset list)
ASSET_LIST = 0x143C4AB40       # the XAssetList read from the zone
VAR_ASSET_LIST = 0x140E636A0   # varXAssetList
VAR_XSTRING = 0x140E63690      # varXString (the dependency strings)
VAR_XASSET = 0x140E636A8       # varXAsset
VAR_XASSET_HEADER = 0x140E638E8     # varXAssetHeader
BLOCKS_VAR = 0x140FA38C8       # g_streamBlocks: pointer to the XBlock array (16 bytes each: data, size)
BLOCK_POS = 0x1413D93F0        # g_streamPosArray[8]: the saved position of each block
STREAM_POS = 0x143DEA2C0       # g_streamPos: current position
STREAM_POS_INDEX = 0x140FA54D8      # g_streamPosIndex: current block
STREAM_STACK_DEPTH = 0x143DEA2C8    # g_streamPosStackIndex
STREAM_STACK = 0x143DEA2D0     # g_streamPosStack: {pos u64, block u32 at +8} x 16 bytes
DELAY_COUNT = 0x140F7DCBC      # g_streamDelayIndex
DELAY_ARRAY = 0x1413C93F0      # g_streamDelayArray: {ptr u64, size u32 at +8} x 16 bytes
ABORT = 0x143C6AE98            # set when a load is cancelled; stops the asset loop

BLOCK_COUNT = 8
BLOCK_STREAMED = (0, 5, 6)     # Load_Stream reads these from the file (db_stream_load.cpp)

# Where load.py puts the blocks and its own tables (not addresses the exe uses)
BLOCKS = 0x800000000
POOL = 0x600000000
STACK_TOP = 0x7F0000000000   # below the C stack and the string constants compiler.py places

# Translated: the loaders proper. Every call into these ranges runs the decompiled C; a call anywhere else must have
# a stand-in below, or the run stops naming the function, so an untranslated path is reported, never skipped.
TRANSLATED_RANGES = ((0x1401F5000, 0x140220000),)
# Translated too, outside the range: renderer creation the loaders call. Each first checks the dvar pointer at
# 1427E7070 (r_loadForRenderer's shape: a dvar that is null until the renderer registers it) and, with it null as in
# the exe image, takes the path a loader without a renderer takes: it writes null handles and creates nothing.
TRANSLATED_OUTSIDE = {
    0x140719AB0: "Store_CreateStateBits (records/names.tsv)",
    0x140719C70: "Load_CreateMaterialPixelShader (records/names.tsv)",
    0x140719D10: "Load_CreateMaterialVertexShader (records/names.tsv)",
    0x140719F20: "Load_BuildVertexDecl (records/names.tsv)",
    0x140738A80: "Load_IndexBuffer (records/names.tsv)",
    0x140738B30: "Load_VertexBuffer (records/names.tsv)",
    0x14073BCA0: "image: create the texture of a loaded image (called twice by 1401FAFC0); clears the texture "
                 "pointer (*140E63A58) first",
}

# Imports and Ghidra pseudo-calls the loaders make by name. Locks and waits guard data other threads share; a single
# reader has nothing to wait for, so they do nothing. qsort is the C runtime's (load.py runs the comparator).
NO_OPS = ('EnterCriticalSection', 'LeaveCriticalSection', 'Sleep', 'LOCK', 'UNLOCK')
THREAD_ID = 'GetCurrentThreadId'

# Calls to code outside the translated range that the loaders make, with what each stand-in returns. address: (what
# it is, value returned). Each was read before it was stubbed; none reads the zone stream.
RETURNS = {
    0x1400A9960: ("Com_IsDedicatedServer (records/names.tsv): this is the client", 0),
    0x140561F90: ("sound: queue a loaded sound bank for the sound thread (list at 14255CF98; called by the sound "
                  "loader 1401FA700 after loading)", 0),
    0x14056E140: ("sound: take a command from the sound thread's free list (1424E6DA8); the loaders that call it "
                  "(1401FA050, 1401FA920) send the loaded asset to the sound thread only when it returns one, so "
                  "returning null sends nothing", 0),
}

# DB_FindXAssetHeader(type, name, allowCreateDefault) -> header (shape and callers of the server's, db_registry.cpp;
# Ghidra cannot decompile the Store's: "Flow exceeded maximum allowable instructions"). The loaders use it to turn
# a name the zone stores into another asset's header, e.g. the effects an FX element spawns (1401FE530, type 0x21).
# The asset may live in any zone loaded before; the stand-in returns the header of an asset of that type and name
# this load linked, or else a placeholder: a zeroed header with the name at +0, as the game's default asset carries
# the requested name. load.py lists the placeholders (ZoneLoad.missing).
FIND_HEADER = 0x140212150

# SL_GetStringOfSize(str, user, len) -> script string id (shape of the server's, cscr_stringlist.cpp): the script
# string table is the game's, so its ids depend on what was loaded before. The stand-in numbers distinct strings
# from 1 in the order the zone asks for them; load.py keeps the strings by id.
SL_GET_STRING = 0x14050ABE0

# The comparator Load_StringTable's qsort uses (passed as LAB_140466E20 by 14020BA00; Ghidra made no function of it).
# Transcribed from its 0x4E bytes: it compares two cell indexes (int16) of the table being sorted (*14412FEB8) by
# the hash of each cell (StringTableCell, 16 bytes: string, then the hash at +8; the cells at table+0x10), signed,
# and when the hashes are equal by column (index % columnCount, the columnCount at table+8).
STRINGTABLE_COMPARE = 0x140466E20
STRINGTABLE_SORTING = 0x14412FEB8
