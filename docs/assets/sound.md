# Sound (`sound`, `SndBank`) and the sound asset bank files (`.sabl`, `.sabs`)

What a zone's sound bank holds and where its audio is. The reference reader is `tools/assets/sound.py`
(`Bank.read()`, `AssetBank`); the Rust one, for the Forge importer, is `tools/assets/rust/t6zone/src/sound.rs`
(`t6zone sound <exe> <zone.ff> [--globals <code_post_gfx_mp.ff>]`, `t6zone sab <file> [--extract <dir>]`),
checked identical in CI (`tests/assets/test_sound.py`). Server addresses are CoDMPServer_PC's: its sound code
(`sound/snd*.cpp`) has full symbols, and the server keeps the alias parse table the tools used
(`SND_ALIAS_FIELDS`).

## Aliases

A zone's `sound` asset (SndBank) is a bank of **alias lists**: `alias` (`aliasCount` SndAliasList: name, id, `head`,
`count` variants, `sequence`), each list `count` SndAlias variants, one of which plays (SND_PickSoundAliasFromList
008ACC50). An alias names its audio by `assetFileName` (as the tools wrote it, e.g.
`raw\sound\amb\...\boat_side_creak_l.SL55.pc.snd`) and `assetId`.

- **Ids are hashes** (SND_HashName 008C5E00): `h = 5381; h = h * 65599 + tolower(c)` over the bytes, 0 becoming 1,
  an empty name 0. An alias's `id` is its name's hash, its `assetId` its file name's (backslashes and case as
  stored). Measured: every alias and asset id in the test zones.
- **Lookup**: `aliasIndex` (`aliasCount` {value, next} u16 pairs) is a hash table: SND_BankAliasLookup (008B4DA0)
  starts at slot `id % aliasCount`, takes `alias[slot.value]`, and follows `slot.next` until 0xFFFF. Every alias of
  the test zones is reachable that way.

### Columns

The tools pack an alias's spreadsheet columns into SndAlias's fields; the server keeps the table that says how
(SND_ALIAS_FIELDS, SndCsvParseEntry at 00C9F980: column name, SndAlias offset, SndCsvParseEntryType, minimum,
maximum, value names). `tools/assets/snd_fields.py` writes it out as `analysis/CoDMPServer_PC/sound/alias_fields.tsv`
(56 columns; CI checks it against the exe), and the readers decode every column from it:

| type | columns | value |
|---|---|---|
| `enum_bits`, `flag_bits` | the flags in `flags0` and `flags1` | `(flags >> shift) & (2^bits - 1)`: the table's `minimum` is the bit count, `maximum` the shift; the value names are the table's (`Storage`: unknown, loaded, streamed, primed; `Bus`; `LimitType`; `FluxType`; `RandomizeType` a set of flag bits ...) |
| `ushort_dbspl` | VolMin, VolMax, ReverbSend, CenterSend, EnvelopPercent | linear gain `u16 * 1.5259022e-05` (SND_GetBaseLevel 008ADE90, SND_GetLevels); the dB SPL the spreadsheet holds is `20 log10(gain) + 100` (SND_LinearToDbSpl 008C5DA0) |
| `cents` | PitchMin, PitchMax | pitch ratio `u16 * 3.051851e-05` (SND_GetPitch 008ADBC0) |
| `distance` | DistMin, DistMaxDry, DistMaxWet, EnvelopMin, EnvelopMax | units, `u16 * 2` (SND_GetDistance, SND_UpdateVoice) |
| `norm_byte` | Probability, OcclusionLevel, PriorityThresholdMin/Max | `byte * 0.003921569` (1/255: SND_PlaySoundAlias 008B2850, SND_SetVoiceStartInfo) |
| `hash` | Duck, FutzPatch, StopOnPlay, ContextType, ContextValue | an id: the bank's duck, the driver globals' futz patch, another alias; 0 for none |
| `enum_byte`, and the curve and volume group bits | Pan, SnapshotGroup, Dry/WetMin/MaxCurve, VolumeGroup | an index into the SndDriverGlobals asset's `pans`, `duckGroups`, `curves`, `groups` (filled at run time in the server's table; `code_post_gfx_mp` has the asset, `--globals` gives the readers the names) |
| `byte`, `short`, `ushort` | priorities, limit counts, FadeIn, FadeOut, DopplerScale, StartDelay, FluxTime | as stored |

Measured: no bit of `flags0` or `flags1` outside the table's columns is set in the test zones (flags1 bit 1 is
SND_AliasHasPlayed's run-time mark, 008AA830).

## Asset bank files

Each SndBank links two files by its `streamAssetBank` and `loadAssetBank` (SndRuntimeAssetBank: zone, language):
`<zone>.<language>.sabl` holds the **loaded** sounds, `<zone>.<language>.sabs` the **streamed** and **primed**
ones, in the install's `sound/` folder (R2 `bo2/DUMP/sound/`). The zone stores the checksum each must carry
(`linkTimeChecksum`; SND_AssetBankValidateHeader 008B3CF0 compares it with the file's `checksumChecksum`): measured,
every linked file matches.

- **Header** (SndAssetBankHeader, 0x800 bytes): magic `2UX#` (0x23585532), version 14, entrySize 20, checksumSize
  16, dependencySize 64, entryCount, dependencyCount, fileSize, entryOffset, checksumOffset, checksumChecksum, then
  the dependencies: names of other asset bank files (a .sabs lists itself first, then the files its zone's aliases
  also draw on: `mpl_hijacked.all.sabs` names `mpl_common`, `mpl_code_post_gfx` and `cmn_root`).
- **Entries** (SndAssetBankEntry, at entryOffset): id (the asset id), size, offset, frameCount, frameRateIndex
  (8000, 12000, 16000, 24000, 32000, 44100, 48000, 96000, 192000 Hz: SND_AssetBankGetFrameRate 008B4100),
  channelCount, looping, format (SndAssetFormat). The game sorts them by id and binary-searches
  (SND_AssetBankFindEntry 008B4060).
- **Checksums** (at checksumOffset): an MD5 of each entry's data, in entry order (measured: all of mp_hijacked's).
- **Audio**: measured on the Store's files, `.sabl` entries are 16-bit PCM (format 0, size `frames * channels * 2`)
  and `.sabs` entries whole FLAC streams (format 8) whose STREAMINFO agrees with the entry. `AssetBank.audio()`
  gives an entry as a WAV or as the FLAC file.

An alias's audio is the entry with its `assetId` in the file its `Storage` names: the zone's own, or one of the
files the `.sabs` lists as dependencies (both `.sabl` and `.sabs` of each). Measured: every alias with an asset id
in `code_post_gfx_mp`, `common_mp`, `patch_mp` and `mp_hijacked` resolves (mp_hijacked: 12,391 variants, most in
`cmn_root.all.sabl`).

## Not yet

How the game mixes a playing alias (the curves' evaluation Snd_CurveEval 008C6630 and Snd_DistanceCurveEval,
panning, occlusion, ducks and the snapshot groups), the radverb and duck tables, `sound_patch` (SndPatch), the
language banks (`*.english.sabs`: voice), and the other formats the enum names (none measured in the Store files).
