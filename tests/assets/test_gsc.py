#!/usr/bin/env python3
"""tools/assets/gsc.py, the script compiler, on the game's own compiled scripts and on small ones written here.

    python tests/assets/test_gsc.py <download dir>

- The Store's scripts in the zones below are taken apart, function by function, into the tree the compiler's parser
  makes, and compiled again. The code must be the original's byte for byte (with the padding emptied, and the names'
  and functions' slots, which the game fills in, empty too), and so must the names and functions it uses and where.
  SKIPPED counts the functions that use what the compiler leaves out: animations and animation trees.
- Source: constructs written in two ways must give the same script, and wrong source must be refused.
- Editing: in every script of one zone a function is replaced (gsc.edit), and all others must stay as they were.
"""
import collections
import io
import struct
import sys
import zlib
from pathlib import Path

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parents[2] / 'tools' / 'assets')]
import fastfile  # noqa: E402
import gsc  # noqa: E402
import script_to_store as S  # noqa: E402
from test_script_to_store import ZONES, fetch, without_padding  # noqa: E402

BINARY = {v: k for k, v in gsc.BINARY.items()}
INSTRUCTIONS = {opcode: (name, count) for name, (opcode, count) in gsc.INSTRUCTIONS.items()}
VALUES = {0x02: 'undefined', 0x0F: 'self', 0x10: 'level', 0x11: 'game', 0x12: 'anim', 0x1E: 'array', 0x1F: 'self',
          0x0D: 'level', 0x0E: 'anim', 0x14: 'game'}
CALLS = {0x2E: (False, False), 0x30: (True, False), 0x32: (False, True), 0x34: (True, True)}
POINTERS = {0x2F: (False, False), 0x31: (True, False), 0x33: (False, True), 0x35: (True, True)}
# DIFFERENT: four write out a vector that the compiler puts in one instruction, with the same value, and two have a
# case label twice, whose order in the table does not show in the code
EQUAL, DIFFERENT, SKIPPED = 11252, 6, 160

# (a way to write something, another that must give the same code)
SAME = [
    ('x = 1; x += 2; x++;', 'x = 1; x = x + 2; x++;'),
    ('for ( i = 0; i < 4; i++ ) { foo( i ); }', 'i = 0;\nfor ( ; i < 4; i++ )\n\tfoo( i ); // the same'),
    ('if ( !isdefined( level.a ) ) return; else wait 1;', 'if ( !isdefined( level.a ) ) { return; } else { wait 1; }'),
    ('x = 2 * 3 + a * 5;', 'x = ( 2 * 3 ) + ( a * 5 );'),
    ('if ( a && b || c ) foo( 1 );', 'if ( ( a && b ) || c ) { foo( 1 ); }'),
    ('x = -5; z = ( 0, 0, 1 );', '/* all\nof it */ x = -5; z = (0,0,1);'),
    ('self thread foo( 1 ); level notify( "a", 2 );', 'self thread foo(1);level notify("a",2);'),
]
WRONG = ['x = ;', 'if ( x { }', 'x = "a', 'foo( 1 ) = 2;', 'for ( ;; ) {', 'break;']


class Skip(Exception):
    pass


class Decompiler:
    def __init__(self, script, code, names):
        self.d, self.names, self.code = script.data, names, code
        self.index = {at: i for i, (at, *_) in enumerate(code)}
        self.index[code[-1][3]] = len(code)
        self.locals = []
        self.back = collections.defaultdict(list)       # position -> jumps back to it
        for i, (at, kind, operands, _) in enumerate(code):
            if self.d[at] == 0x3F and self.to(i) <= at:
                self.back[self.to(i)].append(i)

    def to(self, i):
        at, kind, operands, _ = self.code[i]
        return S.destination(self.d, self.d[at], operands[0], 4 if kind == 'switch' else 2)

    def goes(self, i):
        try:
            return self.index[self.to(i)]
        except KeyError:
            raise Skip('a jump into an instruction') from None

    def function(self):
        first = 1
        if self.d[self.code[0][0]] == 0x17:
            self.locals = [self.names[o][1] for o in self.code[0][2][1:]]
        end = len(self.code)
        if self.d[self.code[-1][0]] == 0x00:
            end -= 1
        return self.block(first, end, None, None, [])

    def block(self, i, end, leave, again, stack, skip_loop=None):
        """The statements in [i, end). `leave` and `again` are where break and continue go."""
        out, start = [], i
        while i < end:
            if not stack:
                start = i
                loops = [j for j in self.back[self.code[i][0]] if j < end and (skip_loop is None or j < skip_loop)
                         and again != i]
                if loops:
                    statement, i = self.loop(i, max(loops))
                    out.append(statement)
                    continue
            at, kind, operands, _ = self.code[i]
            opcode = self.d[at]
            if opcode in (0x3B, 0x3C):
                target, condition = self.goes(i), stack.pop()
                assert not stack
                if opcode == 0x3C:
                    condition = ('not', condition)
                last = target - 1
                if last > i and self.d[self.code[last][0]] == 0x3F and self.to(last) > self.code[last][0] \
                        and self.goes(last) not in (leave, again) and self.goes(last) <= end:
                    stop = self.goes(last)
                    out.append(('if', condition, self.block(i + 1, last, leave, again, []),
                                self.block(target, stop, leave, again, []) or [('block', [])]))
                    i = stop
                else:
                    if target > end:
                        raise Skip('an if past its block')
                    out.append(('if', condition, self.block(i + 1, target, leave, again, []), []))
                    i = target
                continue
            if opcode in (0x3D, 0x3E):
                target, right = self.goes(i), []
                left = stack.pop()
                assert not self.block(i + 1, target, None, None, right) and len(right) == 1
                stack.append(('binary', '&&' if opcode == 0x3D else '||', left, right[0]))
                i = target
                continue
            if opcode == 0x3F:
                target = self.goes(i)
                assert not stack
                if target == leave:
                    out.append(('break',))
                elif target == again:
                    out.append(('continue',))
                else:
                    raise Skip('a jump that is neither break nor continue')
                i += 1
                continue
            if opcode == 0x7B:
                target = self.goes(i)
                out.append(('developer', self.block(i + 1, target, leave, again, [])))
                i = target
                continue
            if opcode == 0x59:
                statement, i = self.switch(i, stack.pop())
                out.append(statement)
                continue
            statement = self.instruction(i, stack)
            if statement:
                if opcode == 0x55:                      # waittill: then what it gives
                    while self.d[self.code[i + 1][0]] == 0x24:
                        i += 1
                        statement[2].append(self.local(self.d[self.code[i][2][0]]))
                if opcode in (0x54, 0x55):
                    i += 1
                    assert self.d[self.code[i][0]] == 0x25
                assert not stack, (hex(at), stack)
                out.append(statement)
            i += 1
        assert start <= end
        return out

    def loop(self, top, last):
        """The loop from instruction `top` to the jump back `last`."""
        i, stack = top, []
        condition, inside = None, top
        # the first jump at the end of the first expression, if it leaves the loop
        while i < last:
            opcode = self.d[self.code[i][0]]
            if opcode in (0x3B, 0x3C):
                if self.goes(i) == last + 1 and len(stack) == 1:
                    condition, inside = (('not', stack[0]) if opcode == 0x3C else stack[0]), i + 1
                break
            if opcode in (0x3D, 0x3E):
                right, target = [], self.goes(i)
                if self.block(i + 1, target, None, None, right) or len(right) != 1:
                    break
                stack.append(('binary', '&&' if opcode == 0x3D else '||', stack.pop(), right[0]))
                i = target
                continue
            if opcode in (0x3F, 0x59, 0x7B) or self.instruction(i, stack):
                break
            i += 1
        # what `continue` leads to: the step, if something jumps to the last statement
        step, again = None, last
        begin = self.last_statement(inside, last)
        if begin is not None and begin > inside and any(
                self.d[self.code[j][0]] == 0x3F and self.goes(j) == begin for j in range(inside, begin)):
            step = self.block(begin, last, None, None, [])
            if len(step) == 1 and step[0][0] in ('assign', 'step', 'do'):
                step, again = step[0], begin
            else:
                step = None
        # a `continue` straight to the top makes it a `while`; or that is another loop, which starts there too
        if step is None and any(self.d[self.code[j][0]] == 0x3F and self.goes(j) == top for j in range(inside, last)):
            try:
                return ('loop', condition, self.block(inside, last, last + 1, top, []), gsc.TOP), last + 1
            except (Skip, AssertionError, IndexError):
                pass
        body = self.block(inside, again, last + 1, again, [], skip_loop=last)
        return ('loop', condition, body, step), last + 1

    def last_statement(self, first, last):
        """Where the last statement in [first, last) starts, if it has no jumps in it."""
        for i in range(last - 1, first - 1, -1):
            if self.code[i][1] in ('jump', 'switch', 'cases'):
                return None
            stack = []
            try:
                done = [j for j in range(i, last) if self.instruction(j, stack)]
            except (IndexError, AssertionError, Skip):
                continue
            if done == [last - 1] and not stack:
                return i
        return None

    def switch(self, i, value):
        table = next(j for j in range(i, len(self.code)) if self.code[j][1] == 'cases'
                     and self.code[j][2][0] == self.to(i))
        cases = []
        for entry in self.code[table][2][1:]:
            word = struct.unpack_from('<I', self.d, entry)[0]
            start = self.index[S.destination(self.d, None, entry + 4, 4)]
            if entry + 2 in self.names:
                label = ('string', self.names[entry + 2][1])
            else:
                label = None if not word else ('number', word - 0x800000 if word < 0xC00000 or 1 else 0)
            cases.append((start, label))
        cases.sort(key=lambda c: c[0])
        out = []
        for k, (start, label) in enumerate(cases):
            stop = cases[k + 1][0] if k + 1 < len(cases) else table
            out.append((label, self.block(start, stop, table + 1, self.around, [])))
        return ('switch', value, out), table + 1

    around = None

    def local(self, index):
        return ('variable', self.locals[len(self.locals) - 1 - index])

    def instruction(self, i, stack):
        """Do it to the stack of values, or give the statement that it ends."""
        at, kind, operands, end = self.code[i]
        d, opcode = self.d, self.d[at]

        def pops(count):
            return [stack.pop() for _ in range(count)]
        if opcode in VALUES:
            stack.append((VALUES[opcode],))
        elif opcode == 0x03:
            stack.append(('number', 0))
        elif opcode in (0x04, 0x05):
            stack.append(('number', d[at + 1] if opcode == 0x04 else -d[at + 1]))
        elif opcode in (0x06, 0x07):
            value = struct.unpack_from('<H', d, operands[0])[0]
            stack.append(('number', value if opcode == 0x06 else -value))
        elif opcode == 0x08:
            value = struct.unpack_from('<i', d, operands[0])[0]
            if value == -1:
                raise Skip('an animation tree')
            stack.append(('number', value))
        elif opcode == 0x09:
            stack.append(('number', struct.unpack_from('<f', d, operands[0])[0]))
        elif opcode in (0x0A, 0x0B):
            stack.append(('string' if opcode == 0x0A else 'localized', self.names[operands[0]][1]))
        elif opcode == 0x13:
            raise Skip('an animation')
        elif opcode == 0x15:
            stack.append(('function', *self.names[at][1:3]))
        elif opcode == 0x19:
            stack.append(self.local(d[at + 1]))
        elif opcode in (0x1A, 0x1C):
            base, index = pops(2)
            stack.append(('index', base, index))
        elif opcode in (0x20, 0x21):
            stack.append(('field', stack.pop(), self.names[operands[0]][1]))
        elif opcode == 0x22:
            return ('assign', ('field', stack.pop(), self.names[operands[0]][1]), ('undefined',))
        elif opcode == 0x1D:
            base, index = pops(2)
            return ('assign', ('index', base, index), ('undefined',))
        elif opcode == 0x27:
            stack.append(self.local(d[at + 1]))
        elif opcode == 0x28:
            target, value = pops(2)
            return ('assign', target, value)
        elif opcode in (0x41, 0x42):
            return ('step', '++' if opcode == 0x41 else '--', stack.pop())
        elif opcode == 0x2D:
            stack.append(('call starts',))
        elif opcode in CALLS or opcode in POINTERS:
            method, thread = (CALLS.get(opcode) or POINTERS.get(opcode))
            count = d[at + 1] if opcode in POINTERS else self.names[at][3]
            function = stack.pop() if opcode in POINTERS else None
            of = stack.pop() if method else None
            arguments = pops(count)
            assert stack.pop() == ('call starts',)
            if opcode in POINTERS:
                stack.append(('pointer', function, of, thread, arguments))
            else:
                stack.append(('call', *self.names[at][1:3], of, thread, arguments))
        elif opcode in INSTRUCTIONS:
            name, count = INSTRUCTIONS[opcode]
            stack.append(('call', '', name, None, False, pops(count)))
        elif opcode == 0x36:
            return ('do', stack.pop())
        elif opcode == 0x37:
            pass
        elif opcode in (0x39, 0x3A):
            stack.append(('not' if opcode == 0x39 else 'complement', stack.pop()))
        elif opcode in BINARY:
            right, left = pops(2)
            stack.append(('binary', BINARY[opcode], left, right))
        elif opcode == 0x53:
            stack.append(('size', stack.pop()))
        elif opcode == 0x5B:
            stack.append(('vector', *pops(3)))
        elif opcode == 0x5E:
            bits = d[at + 1]
            stack.append(('vector', *(('number', 1 if bits & 2 << s else -1 if bits & 1 << s else 0)
                                      for s in (4, 2, 0))))
        elif opcode == 0x5C:
            stack.append(('hash', struct.unpack_from('<I', d, operands[0])[0]))
        elif opcode == 0x00:
            return ('return', None)
        elif opcode == 0x01:
            return ('return', stack.pop())
        elif opcode == 0x2B:
            return ('wait', stack.pop())
        elif opcode == 0x2C:
            return ('waittillframeend',)
        elif opcode == 0x58:
            stack.append(('notify starts',))
        elif opcode == 0x56:
            of, arguments = stack.pop(), []
            while stack[-1] != ('notify starts',):
                arguments.append(stack.pop())
            stack.pop()
            return ('notify', of, arguments)
        elif opcode == 0x57:
            return ('endon', stack.pop(), pops(1))
        elif opcode == 0x55:
            return ('waittill', stack.pop(), pops(1))
        elif opcode == 0x54:
            of = stack.pop()
            return ('waittillmatch', of, pops(d[at + 1] + 1))
        else:
            raise Skip(f'instruction {opcode:02X}')
        return None


def names(script):
    out = {}
    for (text, _, kind), places in script.strings:
        out.update(dict.fromkeys(places, (kind, script.text(text))))
    for (name, file, _, count, flags), places in script.imports:
        out.update(dict.fromkeys(places, (flags, script.text(file), script.text(name), count)))
    return out


def check_script(data, count):
    script = S.Script(data)
    named = names(script)
    exports = {x[1]: x for x in script.exports}
    for start, code in S.functions(script, 8):
        where = f'{script.text(script.name)}, {script.text(exports[start][2])}'
        try:
            d = Decompiler(script, code, named)
            tree = d.function()
        except (Skip, AssertionError, IndexError) as why:
            count[str(why) if isinstance(why, Skip) else 'not taken apart'] += 1
            continue
        ours = gsc.Code('', d.locals[:exports[start][3]], tree, d.locals)
        end = code[-1][3]
        original = bytearray(data[start:end])
        texts, calls = set(), set()
        entries = {e for _, kind, operands, _ in code if kind == 'cases' for e in operands[1:]}
        for at in range(start, end):
            if at in named and len(named[at]) == 2:
                original[at - start:at - start + 2] = bytes(2)
                if at - 2 in entries:                   # a string case: the lower half of its word is not used
                    original[at - start - 2:at - start] = bytes(2)
                texts.add((named[at][1], named[at][0], at - start))
        for at, kind, operands, stop in code:
            if kind in ('call', 'address') and data[at] != 0x13:
                original[operands[-1] - start:stop - start] = bytes(8)
                flags, file, name, parameters = named[at]
                calls.add((file, name, parameters, flags, at - start))
        if len(ours.out) < len(original):               # the compiler leaves out an end that is never reached
            ours.finish()
        if ours.out != original:
            i = next((i for i, (a, b) in enumerate(zip(ours.out, original)) if a != b),
                     min(len(ours.out), len(original)))
            count['DIFFERENT'] += 1
            if count['DIFFERENT'] < 12:
                print(f'{where}: {len(ours.out)} bytes, {len(original)} in the game, different at {start + i:X}: '
                      f'{ours.out[max(0, i - 4):i + 8].hex()} {original[max(0, i - 4):i + 8].hex()}')
            continue
        assert set(ours.strings) == texts, f'{where}: other names'
        assert {(*c[:3], c[3], c[4]) for c in ours.imports} == calls, f'{where}: other functions'
        count['equal'] += 1


def check_game(folder):
    count = collections.Counter()
    for name, (_, store_sha, *_) in ZONES.items():
        store = fetch(f'DUMP/zone/all/{name}.ff', store_sha, folder / f'store_{name}.ff')
        for data in S.in_zone(fastfile.read_zone(io.BytesIO(store))[1], 8).values():
            check_script(without_padding(bytes(data)), count)
    print(dict(count))
    return count


def compiled(body):
    return gsc.compile_script('foo( x )\n{\n}\n\nbar( a, b, c )\n{\n' + body + '\n}\n', 'scripts/zm/test.gsc')


def check_source():
    for one, other in SAME:
        assert compiled(one).bytes() == compiled(other).bytes(), f'{one!r} and {other!r} differ'
    for body in WRONG:
        try:
            compiled(body)
        except gsc.CompileError:
            continue
        raise AssertionError(f'{body!r} compiled')
    source = 'a()\n{\n}\n\nb( x )\n{\n\tmaps/mp/_c::d( x );\n}\n'
    script = S.Script(gsc.compile_script(source, 't.gsc').bytes({'a'}))
    assert [(script.text(e[2]), e[3], e[4] & 2) for e in script.exports] == [('a', 0, 2), ('b', 1, 0)]
    assert includes(script) == ['maps/mp/_c'], includes(script)
    return len(SAME) + len(WRONG)


def includes(script):
    return [script.text(i) for i in script.words(script.include_offset, script.include_count)]


def by_function(script):
    """function -> its code with the slots and names emptied, and what it names, by the place in it."""
    named, out = names(script), {}
    exports = {e[1]: script.text(e[2]) for e in script.exports}
    for start, code in S.functions(script, 8):
        end = code[-1][3]
        inside = {at - start: n for at, n in named.items() if start <= at < end}
        text = bytearray(script.data[start:end])
        for at, name in inside.items():
            if len(name) == 2:
                text[at:at + 2] = bytes(2)
        out[exports[start]] = bytes(text), inside
    return out


def check_edit(folder):
    _, store_sha, *_ = ZONES['patch_zm']
    store = fetch('DUMP/zone/all/patch_zm.ff', store_sha, folder / 'store_patch_zm.ff')
    count = 0
    for name, data in S.in_zone(fastfile.read_zone(io.BytesIO(store))[1], 8).items():
        script = S.Script(data)
        if not script.exports:
            continue
        assert gsc.edit(data) == data, f'{name}: changed by nothing'
        first = script.text(script.exports[0][2])
        edited = S.Script(gsc.edit(data, ['scripts/zm/more'], {first: ('scripts/zm/new', 'instead')}))
        before, after = by_function(script), by_function(edited)
        before.pop(first)
        code, inside = after.pop(first)
        assert before == after, f'{name}: other functions changed'
        calls = [n for n in inside.values() if len(n) == 4]
        assert calls == [(2, 'scripts/zm/new', 'instead', script.exports[0][3])], (name, calls)
        export = next(e for e in edited.exports if edited.text(e[2]) == first)
        assert export[0] == zlib.crc32(edited.data[export[1]:export[1] + len(code)]), f'{name}: checksum'
        assert includes(edited) == includes(script) + ['scripts/zm/more', 'scripts/zm/new'], name
        count += 1
    return count


def main(folder):
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    print(f'script compiler: {check_source()} samples of source')
    count = check_game(folder)
    equal, different = count.pop('equal'), count.pop('DIFFERENT')
    assert (equal, different, sum(count.values())) == (EQUAL, DIFFERENT, SKIPPED), (equal, different, count)
    print(f'script compiler: {equal} functions of the game compiled to the same code, {SKIPPED} skipped')
    print(f'script compiler: {check_edit(folder)} scripts of the game edited')


if __name__ == '__main__':
    main(sys.argv[1])
