#!/usr/bin/env python3
"""Sound: the zones' alias banks (SndBank) and the sound asset bank files (.sabl, .sabs) that hold the audio. The
reference reader the Forge importer ports (docs/assets/sound.md has every rule and the code it comes from).

    python3 tools/assets/sound.py aliases <t6mp_msstore exe> <zone.ff> [--globals <code_post_gfx_mp.ff>]
    python3 tools/assets/sound.py bank <file.sabl|file.sabs> [--extract <dir>]

- `Bank(view, header).read()`: a SndBank as its aliases, each alias name with its variants, every column of the
  server's alias table (analysis/CoDMPServer_PC/sound/alias_fields.tsv, from SND_ALIAS_FIELDS) decoded from the
  packed fields, and the two asset bank files the zone links (`<zone>.<language>.sabl` for loaded sounds, `.sabs`
  for streamed and primed ones) with the checksum each must carry.
- `AssetBank`: a .sabl or .sabs file's header, entries and dependencies (SndAssetBankHeader, SndAssetBankEntry);
  `audio()` gives an entry as a file: 16-bit PCM wrapped as WAV, FLAC as stored.
"""
import hashlib
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(Path(__file__).resolve().parent))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'loaders'))
FIELDS_TSV = ROOT / 'analysis' / 'CoDMPServer_PC' / 'sound' / 'alias_fields.tsv'

BANK_MAGIC = 0x23585532        # '2UX#': SND_AssetBankValidateHeader (server 008B3CF0)
BANK_VERSION = 0xE
HEADER = '<IIIIIII4xqqq16s'    # SndAssetBankHeader up to checksumChecksum; dependencies at 0x48, 0x800 in all
ENTRY = '<IIIIBBBB'            # SndAssetBankEntry: id, size, offset, frameCount, frameRateIndex, channelCount,
                               # looping, format
# SND_AssetBankGetFrameRate (008B4100)
FRAME_RATES = [8000, 12000, 16000, 24000, 32000, 44100, 48000, 96000, 192000]
# SndAssetFormat (pdb/types.h)
FORMATS = ['pcms16', 'pcms24', 'pcms32', 'ieee', 'xma4', 'mp3', 'msadpcm', 'wma', 'flac', 'wiiuadpcm', 'mpc']
STORAGE_FILE = {'loaded': 'sabl', 'streamed': 'sabs', 'primed': 'sabs'}

# The scales the game applies to each packed column type (snd.cpp, server): ushort_dbspl volumes and sends
# `* 1.5259022e-05` (SND_GetBaseLevel 008ADE90, SND_GetLevels), cents `* 3.051851e-05` (a pitch ratio,
# SND_GetPitch 008ADBC0), distances `* 2.0` (SND_GetDistance, SND_UpdateVoice), norm_byte `* 0.003921569`
# (probability, occlusion: SND_PlaySoundAlias 008B2850, SND_SetVoiceStartInfo)
SCALES = {'ushort_dbspl': 1.5259022e-05, 'cents': 3.051851e-05, 'distance': 2.0, 'norm_byte': 0.003921569}


class SoundError(Exception):
    pass


def f32(x):
    return struct.unpack('<f', struct.pack('<f', x))[0]


def hash_name(s):
    """SND_HashName (008C5E00): h = 5381, h = h * 65599 + tolower(c), 0 becomes 1; an empty name is 0. Alias ids are
    the alias name's, asset ids the asset file name's (`assetFileName`, backslashes and case as stored)."""
    if not s:
        return 0
    h = 5381
    for c in s.encode('latin-1'):
        if 0x41 <= c <= 0x5A:
            c += 0x20
        h = (h * 65599 + c) & 0xFFFFFFFF
    return h or 1


def fields():
    """The alias columns: [{column, field, type, bits, shift, minimum, maximum, values}] (alias_fields.tsv)."""
    out = []
    for line in FIELDS_TSV.read_text().splitlines()[2:]:
        c = line.split('\t')
        out.append({'column': c[0], 'field': c[1], 'type': c[2], 'bits': int(c[3]) if c[3] else None,
                    'shift': int(c[4]) if c[4] else None,
                    'values': c[7].split(',') if c[7] and not c[7].startswith('(') else None})
    return out


def wav(pcm, rate, channels, bits=16):
    """A RIFF WAVE file around little-endian PCM."""
    block = channels * bits // 8
    fmt = struct.pack('<HHIIHH', 1, channels, rate, rate * block, block, bits)
    return (b'RIFF' + struct.pack('<I', 4 + 8 + len(fmt) + 8 + len(pcm)) + b'WAVE' + b'fmt ' +
            struct.pack('<I', len(fmt)) + fmt + b'data' + struct.pack('<I', len(pcm)) + pcm)


def flac_info(data):
    """A FLAC stream's STREAMINFO: (sample rate, channels, bits per sample, total samples), or None."""
    if data[:4] != b'fLaC' or data[4] & 0x7F != 0:
        return None
    x = int.from_bytes(data[18:26], 'big')
    return x >> 44, ((x >> 41) & 7) + 1, ((x >> 36) & 31) + 1, x & ((1 << 36) - 1)


class AssetBank:
    """A .sabl / .sabs file. `read(offset, size)` reads bytes of it (a file, or ranges over HTTP)."""

    def __init__(self, read, name=''):
        self.read, self.name = read, name
        h = read(0, 0x800)
        (self.magic, self.version, self.entry_size, self.checksum_size, self.dependency_size, self.entry_count,
         self.dependency_count, self.file_size, self.entry_offset, self.checksum_offset,
         checksum) = struct.unpack_from(HEADER, h, 0)
        self.checksum = checksum.hex()
        if self.magic != BANK_MAGIC or self.version != BANK_VERSION or self.entry_size != struct.calcsize(ENTRY):
            raise SoundError(f'{name}: magic {self.magic:#x}, version {self.version}, entry size {self.entry_size}')
        self.dependencies = []
        for i in range(self.dependency_count):
            s = h[0x48 + i * self.dependency_size:0x48 + (i + 1) * self.dependency_size].split(b'\0')[0]
            if s:
                self.dependencies.append(s.decode('latin-1'))
        raw = read(self.entry_offset, self.entry_size * self.entry_count) if self.entry_count else b''
        sums = read(self.checksum_offset, self.checksum_size * self.entry_count) if self.entry_count else b''
        self.entries = []
        for i in range(self.entry_count):
            eid, size, off, frames, rate, ch, loop, fmt = struct.unpack_from(ENTRY, raw, i * self.entry_size)
            self.entries.append({
                'id': eid, 'size': size, 'offset': off, 'frames': frames,
                'rate': FRAME_RATES[rate] if rate < len(FRAME_RATES) else None, 'channels': ch, 'looping': bool(loop),
                'format': FORMATS[fmt] if fmt < len(FORMATS) else fmt,
                'md5': sums[i * self.checksum_size:(i + 1) * self.checksum_size].hex()})
        self.by_id = {e['id']: e for e in self.entries}

    @classmethod
    def open(cls, path):
        f = open(path, 'rb')

        def read(o, n):
            f.seek(o)
            return f.read(n)
        return cls(read, Path(path).name)

    def summary(self):
        return {'file_size': self.file_size, 'checksum': self.checksum, 'dependencies': self.dependencies,
                'entries': self.entries}

    def data(self, e):
        return self.read(e['offset'], e['size'])

    def audio(self, e):
        """(extension, file bytes): 16-bit PCM as a WAV, FLAC as stored; the stored bytes for anything else."""
        d = self.data(e)
        if e['format'] == 'pcms16':
            return 'wav', wav(d, e['rate'], e['channels'])
        if e['format'] == 'flac':
            return 'flac', d
        return 'bin', d

    def check(self, entries=None):
        """[(problem, detail)]: the layout SND_AssetBankValidateHeader / ValidateEntry (008B3F50) require, each
        entry's data its MD5 (the checksum table), PCM sized frames * channels * 2, FLAC's STREAMINFO agreeing."""
        out = []
        if self.file_size and self.entry_offset >= self.file_size:
            out.append(('entry table outside the file', self.entry_offset))
        for e in entries if entries is not None else self.entries:
            if not e['id'] or not e['offset'] or not e['size'] or e['offset'] + e['size'] > self.file_size:
                out.append(('entry outside the file', e['id']))
                continue
            d = self.data(e)
            if hashlib.md5(d).hexdigest() != e['md5']:
                out.append(('entry data does not match its MD5', f'{e["id"]:08X}'))
            if e['format'] == 'pcms16' and e['size'] != e['frames'] * e['channels'] * 2:
                out.append(('PCM size is not frames * channels * 2', f'{e["id"]:08X}'))
            if e['format'] == 'flac' and flac_info(d) != (e['rate'], e['channels'], 16, e['frames']):
                out.append(('FLAC STREAMINFO differs from the entry', (f'{e["id"]:08X}', flac_info(d))))
        return out


class Names:
    """The names the alias table fills at run time (curves, pans, volume groups, snapshot groups) and the futz
    patches, from the SndDriverGlobals asset (code_post_gfx_mp); without it, indices stay numbers."""

    def __init__(self, view=None):
        self.curves = self.pans = self.groups = self.duck_groups = []
        self.futz = {}
        if view is None:
            return
        for _, _, h, _ in view.assets('snddriverglobals'):
            g = view.asset('snddriverglobals', h)
            lst = lambda k: g[k] if isinstance(g[k], list) else ([g[k]] if g[k] else [])
            self.curves = [x['name'] for x in lst('curves')]
            self.pans = [x['name'] for x in lst('pans')]
            self.groups = [x['name'] for x in lst('groups')]
            self.duck_groups = [x['name'] for x in lst('duckGroups')]
            self.futz = {x['id']: x['name'] for x in lst('futzes')}

    def runtime(self, column):
        if column == 'VolumeGroup':
            return self.groups
        if column.endswith('Curve'):
            return self.curves
        if column == 'Pan':
            return self.pans
        if column == 'SnapshotGroup':
            return self.duck_groups
        return None


class Bank:
    """A SndBank (the `sound` asset) read from a zone's view."""

    def __init__(self, view, header, names=None):
        self.v, self.h = view, header
        self.d = view.asset('sound', header, 4)
        self.names = names or Names()
        self.fields = fields()

    def alias_lists(self):
        al = self.d['alias']
        n = self.d['aliasCount']
        if not n:
            return []
        if isinstance(al, dict) and 'at' in al:
            return list(self.v.elements(('struct', 'SndAliasList'), int(al['at'], 16), n, 3))
        return al if isinstance(al, list) else [al]

    def files(self):
        """The asset bank files the bank links: {kind: {file, checksum}} (SndRuntimeAssetBank zone and language,
        linkTimeChecksum: SND_AssetBankValidateHeader compares it with the file's checksumChecksum)."""
        out = {}
        for k, ext in (('streamAssetBank', 'sabs'), ('loadAssetBank', 'sabl')):
            b = self.d[k]
            out[ext] = {'file': f'{b["zone"]}.{b["language"]}.{ext}', 'checksum': bytes(b['linkTimeChecksum']).hex()}
        return out

    def decode(self, a, ducks, alias_names):
        """One alias variant: its strings and ids, then every column of the alias table from the packed fields."""
        out = {'name': a['name'], 'id': a['id'], 'secondary': a['secondaryname'], 'subtitle': a['subtitle'],
               'asset_id': a['assetId'] or None, 'file': a['assetFileName']}
        used = {'flags0': 0, 'flags1': 0}
        for f in self.fields:
            raw = a[f['field']]
            t, col = f['type'], f['column']
            names = f['values'] or self.names.runtime(col)
            if t in ('enum_bits', 'flag_bits'):
                mask = (1 << f['bits']) - 1
                used[f['field']] |= mask << f['shift']
                x = (raw >> f['shift']) & mask
                if t == 'flag_bits':
                    val = [names[i] for i in range(f['bits']) if x >> i & 1]
                elif names and names[:2] == ['False', 'True']:
                    val = bool(x)
                else:
                    val = names[x] if names and x < len(names) else x
            elif t == 'enum_byte':
                val = names[raw] if names and raw < len(names) else raw
            elif t in SCALES:
                val = f32(raw * f32(SCALES[t]))
            elif t == 'hash':
                if not raw:
                    val = None
                elif f['field'] == 'duck':
                    val = ducks.get(raw, raw)
                elif f['field'] == 'futzPatch':
                    val = self.names.futz.get(raw, raw)
                elif f['field'] == 'stopOnPlay':
                    val = alias_names.get(raw, raw)
                else:
                    val = raw
            else:
                val = raw
            out[col] = val
        # bits no column sets: flags1 bit 1 is SND_AliasHasPlayed's run-time mark (008AA830)
        for k in ('flags0', 'flags1'):
            rest = a[k] & ~used[k] & 0xFFFFFFFF
            if rest:
                out[f'{k}_other'] = rest
        return out

    def read(self):
        lists = self.alias_lists()
        ducks = self.d.get('ducks') or []
        ducks = {x['id']: x['name'] for x in (ducks if isinstance(ducks, list) else [ducks])}
        alias_names = {l['id']: l['name'] for l in lists}
        aliases = []
        for l in lists:
            heads = l['head'] if isinstance(l['head'], list) else [l['head']]
            aliases.append({'name': l['name'], 'id': l['id'], 'sequence': l['sequence'],
                            'variants': [self.decode(a, ducks, alias_names) for a in heads]})
        return {'name': self.d['name'], 'files': self.files(), 'aliases': aliases}

    def check(self, read):
        """[(problem, detail)] for a read bank: names hash to their ids (SND_HashName), file names to their asset
        ids, every alias reachable through aliasIndex the way SND_BankAliasLookup (008B4DA0) walks it."""
        out = []
        lists = self.alias_lists()
        idx = self.d['aliasIndex'] or []
        n = len(lists)
        for i, l in enumerate(lists):
            s, seen = l['id'] % n, 0
            while s != 0xFFFF and idx[s]['value'] != i and seen <= n:
                s, seen = idx[s]['next'], seen + 1
            if s == 0xFFFF or seen > n:
                out.append(('alias not reachable through aliasIndex', l['name']))
        for al in read['aliases']:
            if hash_name(al['name']) != al['id']:
                out.append(('alias id is not the hash of its name', al['name']))
            for x in al['variants']:
                if x['name'] != al['name'] or x['id'] != al['id']:
                    out.append(('variant named differently from its list', (al['name'], x['name'])))
                if x['file'] and hash_name(x['file']) != x['asset_id']:
                    out.append(('asset id is not the hash of its file name', x['file']))
        return out


def resolve(read, banks):
    """Each variant's audio: the first bank (the zone's own, then the .sabs dependencies in order) of the kind its
    Storage names whose entries hold its asset id. `banks`: {file name: AssetBank}. Returns {problem: count}."""
    missing = {}
    for al in read['aliases']:
        for x in al['variants']:
            if not x['asset_id']:
                continue
            ext = STORAGE_FILE.get(x['Storage'])
            hit = None
            for name, b in banks.items():
                if ext and name.endswith(ext) and x['asset_id'] in b.by_id:
                    hit = name
                    break
            x['bank'] = hit
            if not hit:
                missing[x['Storage']] = missing.get(x['Storage'], 0) + 1
    return missing


def main():
    import json
    args = sys.argv[1:]
    if args[0] == 'bank':
        b = AssetBank.open(args[1])
        print(json.dumps(b.summary()))
        if '--extract' in args:
            out = Path(args[args.index('--extract') + 1])
            out.mkdir(parents=True, exist_ok=True)
            for e in b.entries:
                ext, data = b.audio(e)
                (out / f'{e["id"]:08X}.{ext}').write_bytes(data)
        return
    import fastfile
    import load
    from view import View
    backing = load.image(args[1])

    def view(path):
        with open(path, 'rb') as f:
            _, data = fastfile.read_zone(f)
        return View(load.ZoneLoad(data, backing).run())
    names = Names(view(args[args.index('--globals') + 1])) if '--globals' in args else Names()
    v = view(args[2])
    for _, _, h, _ in v.assets('sound'):
        print(json.dumps(Bank(v, h, names).read()))


if __name__ == '__main__':
    main()
