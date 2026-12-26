# The dedicated servers' files (2013-03-11)

Treyarch's own server folders for PC, PS3, Wii U and Xbox 360: 760 files in R2, under
`bo2/exes/Call of Duty - Black Ops 2 (Server Files) [2013-03-11]/`. [server-files.tsv](server-files.tsv) lists every one
with its size, and the sha256 of the online WADs and hotfix zones. **The files themselves are not committed** (as
[dll-reconstruction.md](../dll-reconstruction.md) says); get them with

```sh
python3 tools/fetch_server_files.py wads ffotd                  # what is described here, 5.7 MB
python3 tools/fetch_server_files.py --list 'PC Server/*'        # see what there is
python3 tools/fetch_server_files.py 'PC Server/zone/dedicated/patch_mp.ff'
```

which puts them in the ignored `originals/server-files/`. No key is needed: the addresses are public, but they can't be
listed, which is what the inventory is for.

| What | Files | Size | |
|---|---:|---:|---|
| `*/wads/*.wad` | 366 | 4.6 MB | the online files Demonware gave out: 59 different ones |
| `*/zone/dedicated/*ffotd*.ff` | 71 | 1.0 MB | hotfix zones ("fast file of the day") |
| `*/zone/dedicated/*` | 289 | 759 MB | the servers' other zones |
| exes, PDBs, MAPs, DLLs | 32 | 457 MB | the exes, PDBs and MAPs used here are in `target.toml` |
| the Wii U server's config and a list of missing assets | 2 | 5 KB | |

## Online WADs

`online_tu<update>_<mp|zm|sp>_<language>.wad`; `tools/assets/wad.py FILE [OUT-DIR]` reads them, and its header has the
format. The PC server's folder has none.

| Entry | In | |
|---|---|---|
| `playlists_mp.info`, `playlists_zm.info`, `playlists_sp.info` | each mode's | the playlists |
| `codtv-mp.json`, `codtv-zm.json` | mp, zm | the COD TV menu tree |
| `leagues.info` | mp | divisions and leagues |
| `entitlements.info` | mp | what the Elite entitlements unlock (titles, icons, double XP) |
| `motd-mp-<language>.json` | mp | the message of the day |
| `message_encryption.dat` | mp | 1,280 bytes, not studied |

They are what the local service's own (`enhanced/demonware/local_playlists.cpp`, `local_motd.cpp`, `local_codtv.cpp`) can
be compared with.

### Messages of the day

| Title | motdVersion | Made | Languages |
|---|---:|---|---|
| Launch Day! (Japanese: a welcome) | 3 | 2012-11-04; Wii U 2013-01-02 | all 11 |
| Revolution Is Coming | 4 | 2013-02-27 (PS3), 2013-03-12 (Xbox 360) | English |
| BANHAMMER WARNING | 4 | same | French, German, Italian, Japanese, Polish, Russian, Spanish |
| Venha ver o Jogo de Liga! | 4 | same | Portuguese |

A WAD holds one message, the one of the day it was made, so the 2012 holiday one ("Happy Holidays!") is not here. The
pictures (`motd_dayone.png`, `season_pass_logo.png`, `elite_member.png`, `elite_founder.png`) were separate downloads
and are not here either.

The messages' texts are in the online server's library, `server/motd/` ([online-server.md](../online-server.md)).
