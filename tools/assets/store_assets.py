"""Assets of one Store zone, to put into another (x86_to_store.Converter's `copies`).

The unreleased Zombies maps name a few assets and expect them in the zones that are always loaded. On Steam
common_zm has them; the Store's is built differently and has them in TranZit's zones, so on those maps they are missing
and the game draws its default for them, a plain white picture. They are copied from the player's own TranZit zones.

The zone is read with the game's loaders (loaders/load.py). An asset is then written the way every asset is converted:
the loaders ask for each part, and get it from where it is in the zone that was read, with every pointer "in place".
Assets it refers to stay references by name.
"""
import struct

import load
from view import HEADER_STRUCTS
from zone import ASSET_TYPES


class Source(load.ZoneLoad):
    """A Store zone in memory. find(kind, name) is the header of an asset, one inside another included."""

    def __init__(self, data, backing):
        super().__init__(data, backing)
        self.read_at, self.as_read = {}, {}
        self.names = None

    def _read(self, M, args):
        # the loaders change some headers (images'), so each is kept as the file has it
        start, result = self.pos, super()._read(M, args)
        self.read_at[args[0]] = start, self.pos
        return result

    def _link(self, M, args):
        header = self._r(args[0], '<I4xQ')[1]
        entry = super()._link(M, args)
        start, end = self.read_at[header]
        self.as_read[self.linked[-1][1]] = self.data[start:end]
        return entry

    def find(self, kind, name, name_offset):
        if self.names is None:
            self.names = {}
        if kind not in self.names:
            t = ASSET_TYPES.index(kind)
            self.names[kind] = {self._cstr(self._r(h + name_offset, '<Q')[0]).decode('latin1'): h
                                for lt, h in self.linked if lt == t}
        header = self.names[kind].get(name)
        if header is None:
            raise KeyError(f'the zone has no {kind} {name}')
        return header

    def bytes_at(self, address, size):
        """What the file has for what was loaded at `address`."""
        if address in self.as_read:
            return self.as_read[address][:size]
        return self.mem.read(address, size)


def name_offset(layouts, kind):
    """Where an asset's header has its name (a Material's is in the struct it starts with)."""
    struct_name, base = HEADER_STRUCTS[kind], 0
    while True:
        fields = layouts.struct(struct_name).fields
        for f in fields:
            if f.type == ('ptr', ('int', 1, True)):
                return base + f.offset
        if fields[0].type[0] != 'struct':
            raise ValueError(f'{kind} has no name')
        struct_name, base = fields[0].type[1], base + fields[0].offset
