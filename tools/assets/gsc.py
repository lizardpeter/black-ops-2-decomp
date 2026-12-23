#!/usr/bin/env python3
"""Compile a GSC or CSC script's source to the Microsoft Store build's compiled form.

    gsc.py SCRIPT.gsc OUT.gsc [asset name]

The game has no compiler (the retail builds read compiled scripts only), so this is one: the language as Treyarch's
scripts use it, and the code their compiler writes for it. tests/assets/test_gsc.py takes the game's own scripts
apart and compiles them again to the same bytes. docs/assets/gsc.md has the format and what is left out.

Three functions the PC community's client adds to the game are worked out here instead, since the game lacks them:
- getfunction("file", "name") is a reference to that function, or undefined when `resolve` says there is none;
- replacefunc(function, ::own, ...) is taken out and listed in Compiled.replaced, for edit() to put into effect;
- println, which the retail game only allows in developer blocks, is left out.
`constants` gives dvars a fixed value (a script made for one map: {"mapname": "zm_prototype"}); conditions on it are
decided, and what they rule out is left out.
"""
import re
import struct
import sys
import zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import script_to_store as S  # noqa: E402

FUNCTION, CALL, THREAD, METHOD, METHOD_THREAD = 1, 2, 3, 4, 5      # what an import is used as (IMPORT_ITEM.flags)
DEVELOPER = 0x10                                                  # added to those: used in a developer block
AUTOEXEC = 2                                                      # EXPORT_ITEM.flags: run once the level has started
LITERAL, NAME = 0, 1                                              # STRINGTABLE_ITEM.type
SLOT = 8

KEYWORDS = {"if", "else", "while", "for", "do", "switch", "case", "default", "break", "continue", "return", "wait",
            "waittillframeend", "thread", "self", "level", "game", "anim", "undefined", "true", "false"}
# Calls that are instructions of their own: name -> (opcode, arguments)
INSTRUCTIONS = {
    "isdefined": (0x5F, 1), "vectorscale": (0x60, 2), "anglestoup": (0x61, 1), "anglestoright": (0x62, 1),
    "anglestoforward": (0x63, 1), "angleclamp180": (0x64, 1), "vectortoangles": (0x65, 1), "abs": (0x66, 1),
    "gettime": (0x67, 0), "getdvar": (0x68, 1), "getdvarint": (0x69, 1), "getdvarfloat": (0x6A, 1),
    "getdvarvector": (0x6B, 1), "getfirstarraykey": (0x70, 1), "getnextarraykey": (0x71, 2),
}
BINARY = {"|": 0x43, "^": 0x44, "&": 0x45, "==": 0x46, "!=": 0x47, "<": 0x48, ">": 0x49, "<=": 0x4A, ">=": 0x4B,
          "<<": 0x4C, ">>": 0x4D, "+": 0x4E, "-": 0x4F, "*": 0x50, "/": 0x51, "%": 0x52}
PRECEDENCE = [("||",), ("&&",), ("|",), ("^",), ("&",), ("==", "!="), ("<", ">", "<=", ">="), ("<<", ">>"),
              ("+", "-"), ("*", "/", "%")]
TOKEN = re.compile(r"""\s+|//[^\n]*|/\*.*?\*/|(?P<string>"(?:\\.|[^"\\])*")|(?P<number>\d+\.\d*|\.\d+|\d+)
    |(?P<op2>/\#|\#/)|(?P<name>[A-Za-z_][\w]*(?:[\\/][\w]+)*)|(?P<op>\[\[|::|\+\+|--|<<=|>>=|[-+*/%|&^=!<>]=|&&|\|\||<<|>>|[-+*/%|&^=!<>~?:;,.(){}\[\]\#])
    """, re.X | re.S)
ESCAPES = {"n": "\n", "r": "\r", "t": "\t", '"': '"', "\\": "\\"}


# A loop's step: a statement, None, or for a `while` this, since its `continue` goes straight to the condition
TOP = ("top",)


class CompileError(Exception):
    pass


def tokens(source):
    out, at = [], 0
    while at < len(source):
        m = TOKEN.match(source, at)
        if not m:
            raise CompileError(f"line {source.count(chr(10), 0, at) + 1}: {source[at:at + 20]!r}")
        if m.lastgroup:
            text = m[m.lastgroup]
            if m.lastgroup == "name":
                text = text.replace("\\", "/").lower()
            elif m.lastgroup == "string":
                text = re.sub(r"\\(.)", lambda e: ESCAPES.get(e[1], e[1]), text[1:-1], flags=re.S)
            out.append(("op" if m.lastgroup == "op2" else m.lastgroup, text, source.count("\n", 0, at) + 1))
        at = m.end()
    out.append(("end", "", source.count("\n") + 1))
    return out


class Parser:
    """Source to a tree of tuples; the first item says what each is."""

    def __init__(self, source):
        self.tokens, self.at = tokens(source), 0

    def peek(self, *texts):
        kind, text, _ = self.tokens[self.at]
        return kind in ("op", "name") and text in texts

    def take(self, text=None, kind=None):
        k, t, line = self.tokens[self.at]
        if (text is not None and (k not in ("op", "name") or t != text)) or (kind and k != kind):
            raise CompileError(f"line {line}: {t!r} where {text or kind} should be")
        self.at += 1
        return t

    def accept(self, text):
        if self.peek(text):
            self.at += 1
            return True
        return False

    def script(self):
        """(included files, [(name, parameters, statements)])"""
        includes, functions = [], []
        while self.tokens[self.at][0] != "end":
            if self.accept("#"):
                if self.take(kind="name") != "include":
                    raise CompileError(f"line {self.tokens[self.at][2]}: only #include is supported")
                includes.append(self.take(kind="name"))
                self.take(";")
                continue
            name, parameters = self.take(kind="name"), []
            self.take("(")
            while not self.accept(")"):
                parameters.append(self.take(kind="name"))
                if not self.peek(")"):
                    self.take(",")
            functions.append((name, parameters, self.block()))
        return includes, functions

    def block(self):
        self.take("{")
        out = []
        while not self.accept("}"):
            out.append(self.statement())
        return out

    def body(self):
        return self.block() if self.peek("{") else [self.statement()]

    def statement(self):
        if self.peek("{"):
            return ("block", self.block())
        if self.accept(";"):
            return ("block", [])
        if self.accept("/#"):
            body = []
            while not self.accept("#/"):
                body.append(self.statement())
            return ("developer", body)
        if self.accept("if"):
            self.take("(")
            condition = self.expression()
            self.take(")")
            then = self.body()
            return ("if", condition, then, self.body() if self.accept("else") else [])
        if self.accept("while"):
            self.take("(")
            condition = self.expression()
            self.take(")")
            return ("loop", condition, self.body(), TOP)
        if self.accept("for"):
            self.take("(")
            start = None if self.peek(";") else self.simple()
            self.take(";")
            condition = None if self.peek(";") else self.expression()
            self.take(";")
            step = None if self.peek(")") else self.simple()
            self.take(")")
            loop = ("loop", condition, self.body(), step)
            return ("block", [start, loop]) if start else loop
        if self.accept("switch"):
            self.take("(")
            value = self.expression()
            self.take(")")
            self.take("{")
            cases = []
            while not self.accept("}"):
                if self.accept("default"):
                    cases.append((None, []))
                    self.take(":")
                elif self.accept("case"):
                    cases.append((self.expression(), []))
                    self.take(":")
                elif not cases:
                    raise CompileError(f"line {self.tokens[self.at][2]}: a statement in front of the first case")
                else:
                    cases[-1][1].append(self.statement())
            return ("switch", value, cases)
        for word in ("break", "continue", "waittillframeend"):
            if self.accept(word):
                self.take(";")
                return (word,)
        if self.accept("return"):
            value = None if self.peek(";") else self.expression()
            self.take(";")
            return ("return", value)
        if self.accept("wait"):
            value = self.expression()
            self.take(";")
            return ("wait", value)
        out = self.simple()
        self.take(";")
        return out

    def simple(self):
        """An assignment, an increment or a call."""
        value = self.unary()
        for op in ("++", "--"):
            if self.accept(op):
                return ("step", op, value)
        if self.accept("="):
            return ("assign", value, self.expression())
        kind, text, line = self.tokens[self.at]
        if kind == "op" and text[-1] == "=" and text[:-1] in BINARY:
            self.at += 1
            return ("assign", value, ("binary", text[:-1], value, self.expression()))
        if value[0] in ("notify", "waittill", "waittillmatch", "endon"):
            return value
        if value[0] not in ("call", "pointer"):
            raise CompileError(f"line {line}: a statement that does nothing")
        return ("do", value)

    def expression(self, level=0):
        if level == len(PRECEDENCE):
            return self.unary()
        left = self.expression(level + 1)
        while self.tokens[self.at][0] == "op" and self.tokens[self.at][1] in PRECEDENCE[level]:
            op = self.take()
            left = ("binary", op, left, self.expression(level + 1))
        return left

    def unary(self):
        if self.accept("!"):
            return ("not", self.unary())
        if self.accept("~"):
            return ("complement", self.unary())
        if self.accept("-"):
            value = self.unary()
            return ("number", -value[1]) if value[0] == "number" else ("binary", "-", ("number", 0), value)
        return self.calls(self.postfix(self.primary()))

    def calls(self, value):
        """`value` as the object of the calls that follow it."""
        while True:
            thread = self.accept("thread")
            if self.peek("[["):
                value = self.postfix(self.pointer(value, thread))
                continue
            kind, text, line = self.tokens[self.at]
            if kind == "name" and text not in KEYWORDS:
                self.at += 1
                if not thread and text in ("notify", "waittill", "waittillmatch", "endon") and self.peek("("):
                    return (text, value, self.arguments())
                value = self.postfix(self.call(text, value, thread))
            elif thread:
                raise CompileError(f"line {line}: thread and no function")
            else:
                return value

    def call(self, name, of, thread):
        file = ""
        if self.accept("::"):
            file, name = name, self.take(kind="name")
        return ("call", file, name, of, thread, self.arguments())

    def pointer(self, of, thread):
        self.take("[[")
        function = self.expression()
        self.take("]")
        self.take("]")
        return ("pointer", function, of, thread, self.arguments())

    def arguments(self):
        self.take("(")
        out = []
        while not self.accept(")"):
            out.append(self.expression())
            if not self.peek(")"):
                self.take(",")
        return out

    def postfix(self, value):
        while True:
            if self.accept("."):
                name = self.take(kind="name")
                value = ("size", value) if name == "size" else ("field", value, name)
            elif self.peek("["):
                self.at += 1
                value = ("index", value, self.expression())
                self.take("]")
            else:
                return value

    def primary(self):
        kind, text, line = self.tokens[self.at]
        self.at += 1
        if kind == "number":
            return ("number", float(text) if "." in text else int(text))
        if kind == "string":
            return ("string", text)
        if kind == "op":
            if text == "&":
                return ("localized", self.take(kind="string"))
            if text == "::":
                return ("function", "", self.take(kind="name"))
            if text == "[[":
                self.at -= 1
                return self.pointer(None, False)
            if text == "[":
                self.take("]")
                return ("array",)
            if text == "(":
                value = self.expression()
                if self.accept(","):
                    y = self.expression()
                    self.take(",")
                    value = ("vector", value, y, self.expression())
                self.take(")")
                return value
        if kind == "name":
            if text in ("self", "level", "game", "anim", "undefined"):
                return (text,)
            if text in ("true", "false"):
                return ("number", int(text == "true"))
            if text == "thread":
                if self.peek("[["):
                    return self.pointer(None, True)
                return self.call(self.take(kind="name"), None, True)
            if text not in KEYWORDS:
                if self.peek("("):
                    return self.call(text, None, False)
                if self.accept("::"):
                    name = self.take(kind="name")
                    if self.peek("("):
                        return ("call", text, name, None, False, self.arguments())
                    return ("function", text, name)
                return ("variable", text)
        raise CompileError(f"line {line}: {text!r} is not a value")


# --- what can be known before the script runs ---
def assigned(statements):
    """The local variables that the statements may set."""
    out = set()
    for s in statements:
        if s[0] in ("assign", "step"):
            target = s[1] if s[0] == "assign" else s[2]
            while target[0] in ("field", "index"):
                target = target[1]
            if target[0] == "variable":
                out.add(target[1])
        elif s[0] == "waittill":
            out |= {a[1] for a in s[2][1:]}
        elif s[0] in ("block", "developer"):
            out |= assigned(s[1])
        elif s[0] == "if":
            out |= assigned(s[2]) | assigned(s[3])
        elif s[0] == "loop":
            out |= assigned(s[2]) | (assigned([s[3]]) if s[3] not in (None, TOP) else set())
        elif s[0] == "switch":
            for _, body in s[2]:
                out |= assigned(body)
    return out


class Folder:
    """Decides what depends only on `constants`, and handles the three functions the game lacks."""
    CONSTANT = ("number", "string", "undefined", "function")

    def __init__(self, constants, resolve):
        self.constants, self.resolve, self.replaced = constants, resolve, []

    @staticmethod
    def truth(e):
        """True or False for a value known to be one, else None."""
        return bool(e[1]) if e[0] == "number" else None

    def fold(self, e, known):
        kind = e[0]
        if kind == "variable":
            return known.get(e[1], e)
        if kind == "binary":
            op, a, b = e[1], self.fold(e[2], known), self.fold(e[3], known)
            if op in ("&&", "||"):
                t = self.truth(a)
                if t is not None:
                    decided = t == (op == "||")
                    return ("number", int(t)) if decided else b
                return ("binary", op, a, b)
            if a[0] == b[0] == "string" and op in ("==", "!=", "+"):
                if op == "+":
                    return ("string", a[1] + b[1])
                return ("number", int((a[1].lower() == b[1].lower()) == (op == "==")))
            return ("binary", op, a, b)
        if kind == "not":
            a = self.fold(e[1], known)
            t = self.truth(a)
            return ("not", a) if t is None else ("number", int(not t))
        if kind == "call":
            _, file, name, of, thread, arguments = e
            arguments = [self.fold(a, known) for a in arguments]
            if not file and of is None and not thread:
                if name == "getdvar" and len(arguments) == 1 and arguments[0][0] == "string":
                    if arguments[0][1].lower() in self.constants:
                        return ("string", self.constants[arguments[0][1].lower()])
                if name == "isdefined" and len(arguments) == 1 and arguments[0][0] in self.CONSTANT:
                    return ("number", int(arguments[0][0] != "undefined"))
                if name == "getfunction":
                    if len(arguments) != 2 or any(a[0] != "string" for a in arguments):
                        raise CompileError("getfunction of names that are not known in advance")
                    path, function = (a[1].replace("\\", "/").lower() for a in arguments)
                    return ("function", path, function) if self.resolve(path, function) else ("undefined",)
            return ("call", file, name, self.of(of, known), thread, arguments)
        if kind == "pointer":
            return ("pointer", self.fold(e[1], known), self.of(e[2], known), e[3],
                    [self.fold(a, known) for a in e[4]])
        if kind in ("field", "size", "complement"):
            return (kind, self.fold(e[1], known), *e[2:])
        if kind in ("index", "vector"):
            return (kind, *(self.fold(a, known) for a in e[1:]))
        return e

    def of(self, e, known):
        return None if e is None else self.fold(e, known)

    def target(self, e, known):
        """What is assigned to: the variable itself stays, whatever is known about it."""
        if e[0] == "field":
            return ("field", self.target(e[1], known), e[2])
        if e[0] == "index":
            return ("index", self.target(e[1], known), self.fold(e[2], known))
        return e

    def statements(self, body, known):
        out = []
        for s in body:
            s = self.statement(s, known)
            if s is None:
                continue
            out.append(s)
            if self.leaves(s):
                break
        return out

    @classmethod
    def leaves(cls, s):
        """Whether nothing behind the statement runs."""
        return s[0] in ("return", "break", "continue") or (s[0] == "block" and cls.leaves(s[1][-1]))

    def nested(self, body, known):
        inner = self.statements(body, dict(known))
        for name in assigned(inner):
            known.pop(name, None)
        return inner

    def statement(self, s, known):
        kind = s[0]
        if kind in ("block", "developer"):
            body = self.statements(s[1], known)
            return (kind, body) if body else None
        if kind == "assign":
            value, target = self.fold(s[2], known), self.target(s[1], known)
            if target[0] == "variable":
                if value[0] in self.CONSTANT:
                    known[target[1]] = value
                else:
                    known.pop(target[1], None)
            return ("assign", target, value)
        if kind == "step":
            for name in assigned([s]):
                known.pop(name, None)
            return ("step", s[1], self.target(s[2], known))
        if kind == "do":
            call = self.fold(s[1], known)
            if call[0] == "call" and not call[1] and call[3] is None:
                if call[2] == "println":
                    return None
                if call[2] == "replacefunc":
                    old, new = call[5][:2]
                    if old[0] != "function" or new[0] != "function" or new[1]:
                        raise CompileError("replacefunc of a function that is not known in advance")
                    self.replaced.append((old[1], old[2], new[2]))
                    return None
            if call[0] in self.CONSTANT:
                return None
            return ("do", call)
        if kind == "if":
            condition = self.fold(s[1], known)
            t = self.truth(condition)
            if t is not None:
                return self.statement(("block", s[2] if t else s[3]), known)
            before = dict(known)
            then = self.statements(s[2], dict(before))
            otherwise = self.statements(s[3], dict(before))
            for name in assigned(then) | assigned(otherwise):
                known.pop(name, None)
            return ("if", condition, then, otherwise)
        if kind == "loop":
            for name in assigned([s]):
                known.pop(name, None)
            condition = self.of(s[1], known)
            if condition and self.truth(condition) is False:
                return None
            body = self.nested(s[2], known)
            return ("loop", condition, body, self.statement(s[3], known) if s[3] not in (None, TOP) else s[3])
        if kind == "switch":
            for name in assigned([s]):
                known.pop(name, None)
            return ("switch", self.fold(s[1], known), [(c, self.nested(b, known)) for c, b in s[2]])
        if kind in ("return", "wait"):
            return (kind, self.of(s[1], known))
        if kind == "waittill":
            for name in assigned([s]):
                known.pop(name, None)
            return (kind, self.fold(s[1], known), [self.fold(s[2][0], known)] + s[2][1:])
        if kind in ("notify", "waittillmatch", "endon"):
            return (kind, self.fold(s[1], known), [self.fold(a, known) for a in s[2]])
        return s


# --- code ---
class Code:
    """One function's code. Positions count from the function's start, which is on a 4-byte boundary."""

    def __init__(self, name, parameters, body, order=()):
        self.name, self.parameters = name, parameters
        self.out, self.strings, self.imports, self.jumps = bytearray(), [], [], []
        self.leave, self.again, self.developer = [], [], 0
        self.locals = list(parameters)
        for name_ in list(order) + self.variables(body):
            if name_ not in self.locals:
                self.locals.append(name_)
        if len(self.locals) > 255:
            raise CompileError(f"{name}: too many local variables")
        if self.locals:
            self.op(0x17, len(self.locals))
            for variable in self.locals:
                self.align(2)
                self.string(variable, NAME)
        else:
            self.op(0x26)
        self.block(body)

    def variables(self, node):
        """Every local variable, in the order the source has them."""
        out = []
        if isinstance(node, tuple) and node and node[0] == "variable":
            return [node[1]]
        if isinstance(node, tuple) and node and node[0] in ("string", "localized", "function"):
            return []
        if isinstance(node, (tuple, list)):
            for child in node:
                out += self.variables(child)
        return out

    def finish(self):
        self.op(0x00)
        return self

    # writing
    def op(self, opcode, *operand):
        self.out += bytes((opcode, *operand))

    def align(self, to):
        self.out += bytes(-len(self.out) % to)

    def string(self, text, kind):
        self.strings.append((text, kind, len(self.out)))
        self.out += bytes(2)

    def short(self, opcode, text, kind):
        self.op(opcode)
        self.align(2)
        self.string(text, kind)

    def jump(self, opcode):
        """A jump to be aimed later: where its distance is."""
        self.op(opcode)
        self.align(2)
        self.out += bytes(2)
        return len(self.out) - 2

    def aim(self, at, to=None):
        distance = (len(self.out) if to is None else to) - (at + 2)
        if not -0x8000 <= distance < 0x8000:
            raise CompileError(f"{self.name}: a jump is too long")
        struct.pack_into("<h", self.out, at, distance)

    def link(self, opcode, file, name, count, use):
        """A call or function reference. The game fills in the address, and the count from the import."""
        at = len(self.out)
        self.op(opcode, *([] if use == FUNCTION else [0]))
        self.align(4)
        self.out += bytes(SLOT)
        self.imports.append((file, name, count, use | self.developer, at))

    # values
    def number(self, value):
        if isinstance(value, float):
            self.op(0x09)
            self.align(4)
            self.out += struct.pack("<f", value)
        elif value == 0:
            self.op(0x03)
        elif 0 < abs(value) < 0x100:
            self.op(0x04 if value > 0 else 0x05, abs(value))
        elif abs(value) < 0x8000:
            self.op(0x06 if value > 0 else 0x07)
            self.align(2)
            self.out += struct.pack("<H", abs(value))
        else:
            self.op(0x08)
            self.align(4)
            self.out += struct.pack("<i", value)

    def index(self, name):
        return len(self.locals) - 1 - self.locals.index(name)

    def value(self, e):
        kind = e[0]
        if kind == "number":
            self.number(e[1])
        elif kind == "hash":
            self.op(0x5C)
            self.align(4)
            self.out += struct.pack("<I", e[1])
        elif kind == "string":
            self.short(0x0A, e[1], LITERAL)
        elif kind == "localized":
            self.short(0x0B, e[1], LITERAL)
        elif kind in ("undefined", "self", "level", "game", "anim", "array"):
            self.op({"undefined": 0x02, "self": 0x0F, "level": 0x10, "game": 0x11, "anim": 0x12, "array": 0x1E}[kind])
        elif kind == "variable":
            self.op(0x19, self.index(e[1]))
        elif kind == "function":
            self.link(0x15, e[1], e[2], 0, FUNCTION)
        elif kind == "field":
            self.object(e[1])
            self.short(0x20, e[2], NAME)
        elif kind == "index":
            self.value(e[2])
            self.value(e[1])
            self.op(0x1A)
        elif kind == "size":
            self.value(e[1])
            self.op(0x53)
        elif kind == "vector":
            if all(v[0] == "number" and v[1] in (0, 1, -1) for v in e[1:]):
                bits = [(0, 0), (1, 32), (-1, 16)], [(0, 0), (1, 8), (-1, 4)], [(0, 0), (1, 2), (-1, 1)]
                self.op(0x5E, sum(dict(b)[int(v[1])] for b, v in zip(bits, e[1:])))
            else:
                for v in reversed(e[1:]):
                    self.value(v)
                self.op(0x5B)
        elif kind == "not":
            self.value(e[1])
            self.op(0x39)
        elif kind == "complement":
            self.value(e[1])
            self.op(0x3A)
        elif kind == "binary" and e[1] in ("&&", "||"):
            self.value(e[2])
            at = self.jump(0x3D if e[1] == "&&" else 0x3E)
            self.value(e[3])
            self.aim(at)
        elif kind == "binary":
            self.value(e[2])
            self.value(e[3])
            self.op(BINARY[e[1]])
        elif kind == "call":
            self.call(e)
        elif kind == "pointer":
            _, function, of, thread, arguments = e
            self.op(0x2D)
            self.pushed(arguments)
            if of is not None:
                self.value(of)
            self.value(function)
            self.op((0x33 if thread else 0x2F) if of is None else (0x35 if thread else 0x31), len(arguments))
        else:
            raise CompileError(f"{self.name}: {kind} is not a value")

    def pushed(self, arguments):
        """The last argument goes first."""
        for a in reversed(arguments):
            self.value(a)

    def call(self, e):
        _, file, name, of, thread, arguments = e
        if not file and of is None and not thread and name in INSTRUCTIONS:
            opcode, count = INSTRUCTIONS[name]
            if len(arguments) != count:
                raise CompileError(f"{self.name}: {name} takes {count}")
            self.pushed(arguments)
            self.op(opcode)
            return
        self.op(0x2D)
        self.pushed(arguments)
        if of is not None:
            self.value(of)
        use = (THREAD if thread else CALL) if of is None else (METHOD_THREAD if thread else METHOD)
        self.link({CALL: 0x2E, METHOD: 0x30, THREAD: 0x32, METHOD_THREAD: 0x34}[use], file, name, len(arguments), use)

    def object(self, e):
        """A value whose fields are used."""
        if e[0] in ("self", "level", "anim"):
            self.op({"self": 0x1F, "level": 0x0D, "anim": 0x0E}[e[0]])
        else:
            self.value(e)
            self.op(0x37)

    def reference(self, e):
        """Where an assignment goes."""
        if e[0] == "variable":
            self.op(0x27, self.index(e[1]))
        elif e[0] == "field":
            self.object(e[1])
            self.short(0x21, e[2], NAME)
        elif e[0] == "index":
            self.value(e[2])
            self.reference(e[1])
            self.op(0x1C)
        elif e[0] == "game":
            self.op(0x14)
        else:
            raise CompileError(f"{self.name}: {e[0]} can not be assigned to")

    # statements
    def block(self, body):
        for s in body:
            self.statement(s)

    def unless(self, condition):
        """A jump taken when the condition does not hold."""
        if condition[0] == "not":
            self.value(condition[1])
            return self.jump(0x3C)
        self.value(condition)
        return self.jump(0x3B)

    def statement(self, s):
        kind = s[0]
        if kind == "block":
            self.block(s[1])
        elif kind == "developer":
            at, outer = self.jump(0x7B), self.developer
            self.developer = DEVELOPER
            self.block(s[1])
            self.developer = outer
            self.aim(at)
        elif kind == "assign":
            _, target, value = s
            if value == ("undefined",) and target[0] == "field":
                self.object(target[1])
                self.short(0x22, target[2], NAME)
            elif value == ("undefined",) and target[0] == "index":
                self.value(target[2])
                self.reference(target[1])
                self.op(0x1D)
            else:
                self.value(value)
                self.reference(target)
                self.op(0x28)
        elif kind == "step":
            self.reference(s[2])
            self.op(0x41 if s[1] == "++" else 0x42)
        elif kind == "do":
            self.value(s[1])
            self.op(0x36)
        elif kind == "return":
            if s[1] is None:
                self.op(0x00)
            else:
                self.value(s[1])
                self.op(0x01)
        elif kind == "wait":
            self.value(s[1])
            self.op(0x2B)
        elif kind == "waittillframeend":
            self.op(0x2C)
        elif kind == "notify":
            self.op(0x58)
            self.pushed(s[2])
            self.value(s[1])
            self.op(0x56)
        elif kind == "endon":
            self.pushed(s[2])
            self.value(s[1])
            self.op(0x57)
        elif kind == "waittill":
            self.value(s[2][0])
            self.value(s[1])
            self.op(0x55)
            for variable in s[2][1:]:
                if variable[0] != "variable":
                    raise CompileError(f"{self.name}: waittill gives values to variables only")
                self.op(0x24, self.index(variable[1]))
            self.op(0x25)
        elif kind == "waittillmatch":
            self.pushed(s[2])
            self.value(s[1])
            self.op(0x54, len(s[2]) - 1)
            self.op(0x25)
        elif kind == "if":
            otherwise = self.unless(s[1])
            self.block(s[2])
            if s[3]:
                end = self.jump(0x3F)
                self.aim(otherwise)
                self.block(s[3])
                self.aim(end)
            else:
                self.aim(otherwise)
        elif kind == "loop":
            self.loop(s)
        elif kind == "switch":
            self.switch(s)
        elif kind in ("break", "continue"):
            jumps = self.leave if kind == "break" else self.again
            if not jumps:
                raise CompileError(f"{self.name}: {kind} outside a loop")
            jumps[-1].append(self.jump(0x3F))
        else:
            raise CompileError(f"{self.name}: {kind}")

    def loop(self, s):
        _, condition, body, step = s
        top = len(self.out)
        end = self.unless(condition) if condition else None
        self.leave.append([])
        self.again.append([])
        self.block(body)
        for at in self.again.pop():
            self.aim(at, top if step == TOP else None)
        if step not in (None, TOP):
            self.statement(step)
        self.aim(self.jump(0x3F), top)
        if end is not None:
            self.aim(end)
        for at in self.leave.pop():
            self.aim(at)

    def switch(self, s):
        _, value, cases = s
        self.value(value)
        self.op(0x59)
        self.align(4)
        operand = len(self.out)
        self.out += bytes(4)
        self.leave.append([])
        starts = []
        for label, body in cases:
            starts.append((label, len(self.out)))
            self.block(body)
        self.op(0x5A)
        self.align(4)
        struct.pack_into("<i", self.out, operand, len(self.out) - (operand + 4))
        self.out += struct.pack("<I", len(cases))
        # in order, as the original compiler has them; the game needs the default last
        for label, start in sorted(starts, key=lambda c: (c[0] is None, c[0] and (c[0][0], c[0][1]))):
            if label is None:
                word = 0
            elif label[0] == "number" and isinstance(label[1], int):
                word = 0x800000 + label[1] & 0xFFFFFF
            elif label[0] == "string":
                self.strings.append((label[1], LITERAL, len(self.out) + 2))
                word = 0
            else:
                raise CompileError(f"{self.name}: a case has to be an integer or a string")
            self.out += struct.pack("<Ii", word, start - (len(self.out) + 8))
        for at in self.leave.pop():
            self.aim(at)


# --- files ---
class Compiled:
    """name: the asset's; functions: [Code]; replaced: [(file, function, own function)]."""

    def __init__(self, name, includes, functions, replaced=()):
        self.name, self.includes, self.functions, self.replaced = name, includes, functions, list(replaced)

    def bytes(self, autoexec=()):
        text = Text(bytes(S.HEADER.size))
        name = text.offset(self.name)
        includes = [text.offset(f) for f in self.includes]
        tables = Tables(text)
        for code in self.functions:
            tables.declare(code, code.name in autoexec)
        header = {"magic": S.MAGIC, "source_crc": 0, "name": name, "flags": 0, "pad": 0}
        return tables.write(header, includes)


class Text:
    """The strings of a file, behind `data`; each is stored once."""

    def __init__(self, data):
        self.data, self.known = bytearray(data), {}

    def offset(self, text):
        if text not in self.known:
            self.known[text] = len(self.data)
            self.data += text.encode("latin1") + b"\0"
        return self.known[text]


class Tables:
    """What a file's functions need: their code and the export, import and string tables."""

    def __init__(self, text):
        self.text, self.functions = text, []
        self.exports, self.imports, self.strings = [], {}, {}

    def declare(self, code, autoexec=False):
        if autoexec and code.parameters:
            raise CompileError(f"{code.name}: a function the game starts takes no parameters")
        self.functions.append(code)
        self.exports.append((self.text.offset(code.name), len(code.parameters), AUTOEXEC if autoexec else 0))
        for file, name, count, use, _ in code.imports:
            self.imports.setdefault((self.text.offset(name), self.text.offset(file), count, use), [])
        for text, kind, _ in code.strings:
            self.strings.setdefault((self.text.offset(text), kind), [])

    def write(self, header, includes):
        """The file: header and text, the includes, the code, then the tables."""
        out = self.text.data
        out += bytes(-len(out) % 4)
        header["include_offset"], header["include_count"] = len(out), len(includes)
        out += struct.pack(f"<{len(includes)}I", *includes)
        header["cseg_offset"] = len(out)
        exports = []
        code = self.place(len(out), exports)
        header["cseg_size"] = len(code)
        out += code
        header["exports_offset"], header["exports_count"] = len(out), len(exports)
        out += b"".join(exports)
        header["imports_offset"], header["imports_count"] = len(out), len(self.imports)
        out += import_table(self.imports)
        header["animtree_offset"], header["animtree_count"] = len(out), 0
        strings = string_table(self.strings)
        header["stringtablefixup_offset"], header["stringtablefixup_count"] = len(out), len(strings)
        out += b"".join(strings)
        header["fixup_offset"] = header["profile_offset"] = len(out)
        header["fixup_count"] = header["profile_count"] = 0
        pack_header(out, header)
        return bytes(out)

    def place(self, base, exports):
        """The functions' code for `base`, with their exports and every place that the tables name."""
        out = bytearray()
        for code, (name, count, flags) in zip(self.functions, self.exports):
            out += bytes(-(base + len(out)) % 4 + SLOT)         # an empty word is in front of each function
            start = base + len(out)
            out += code.out
            exports.append(struct.pack("<IIHBB", zlib.crc32(bytes(code.out)), start, name, count, flags))
            for file, name_, parameters, use, at in code.imports:
                self.imports[self.text.offset(name_), self.text.offset(file), parameters, use].append(start + at)
            for text, kind, at in code.strings:
                self.strings[self.text.offset(text), kind].append(start + at)
        return out


def import_table(imports):
    return b"".join(struct.pack("<HHHBB", name, file, len(at), count, use) + struct.pack(f"<{len(at)}I", *at)
                    for (name, file, count, use), at in imports.items())


def string_table(strings):
    """One entry for each string, or more where it is used over 255 times."""
    return [struct.pack("<HBB", text, len(at[i:i + 255]), kind) + struct.pack(f"<{len(at[i:i + 255])}I", *at[i:i + 255])
            for (text, kind), at in strings.items() for i in range(0, len(at), 255)]


def pack_header(out, header):
    try:
        S.HEADER.pack_into(out, 0, *(header[f] for f in S.FIELDS))
    except struct.error as error:
        raise CompileError(f"too much for one script: {error}") from error


def compile_script(source, name, constants=None, resolve=lambda file, function: True):
    """The Compiled script `name` ("scripts/zm/example.gsc")."""
    includes, functions = Parser(source).script()
    folder = Folder(constants or {}, resolve)
    out = []
    try:
        for function, parameters, body in functions:
            out.append(Code(function, parameters, folder.statements(body, {})).finish())
    except CompileError as error:
        raise CompileError(f"{name}, {function}: {error}") from error
    includes += [f for f in referenced(out) if f not in includes]
    return Compiled(name, includes, out, folder.replaced)


def referenced(functions):
    """The other files that the functions call into. Like the original compiler's, a script includes them, which is
    what loads them."""
    return sorted({file for code in functions for file, *_ in code.imports if file})


def edit(data, includes=(), redirects=None):
    """A compiled Store script with more includes, and with functions replaced.

    redirects: {function: (file, function there)}. The script's own code stays, but the function's export leads to a
    new one that hands its parameters on and returns what it gets back. Everything that calls it goes by the export.
    """
    script, redirects = S.Script(data), redirects or {}
    text = Text(b"")
    new_includes = [text.offset(f) for f in list(includes) + sorted({file for file, _ in redirects.values()})]
    stubs, found = {}, {script.text(name): count for _, _, name, count, _ in script.exports}
    for function, (file, name) in redirects.items():
        if function not in found:
            raise CompileError(f"{script.text(script.name)} has no {function}")
        parameters = [f"p{i}" for i in range(found[function])]
        call = ("call", file, name, None, False, [("variable", p) for p in parameters])
        stubs[function] = Code(function, parameters, [("return", call)])
        for word in [file, name] + parameters:
            text.offset(word)
    # the new names go right behind the header; whole words, since code is aligned within the file
    added = bytes(text.data) + bytes(-len(text.data) % 4)
    parts = script.parts()

    def write(moved):
        """The file, if what is at an offset now is at moved(offset) in it, and where everything then really is."""
        def own(offset):
            return S.HEADER.size + text.known[offset]
        code, starts = bytearray(data[script.cseg_offset:script.cseg_offset + script.cseg_size]), {}
        base = moved(script.cseg_offset)
        for function, stub in stubs.items():
            code += bytes(-(base + len(code)) % 4 + SLOT)
            starts[function] = base + len(code)
            code += stub.out
        exports = b""
        for checksum, address, name, *rest in script.exports:
            function = script.text(name)
            if function in stubs:
                checksum, address = zlib.crc32(bytes(stubs[function].out)), starts[function]
            else:
                address = moved(address)
            exports += struct.pack("<IIHBB", checksum, address, moved(name), *rest)
        imports = [(moved(e[0]), moved(e[1]), *e[2:], list(map(moved, at))) for e, at in script.imports]
        strings = [(moved(e[0]), *e[1:], list(map(moved, at))) for e, at in script.strings]
        for function, stub in stubs.items():
            imports += [(own(name), own(file), 1, count, use, [starts[function] + at])
                        for file, name, count, use, at in stub.imports]
            strings += [(own(name), 1, kind, [starts[function] + at]) for name, kind, at in stub.strings]
        trees = b"".join(
            struct.pack("<HHHH", moved(e[0]), *e[1:]) + S.words(map(moved, at))
            + b"".join(struct.pack("<II", moved(name), moved(node)) for name, node in nodes)
            for e, at, nodes in script.animtrees)
        content = {
            "include_offset": S.words([moved(i) for i in script.words(script.include_offset, script.include_count)]
                                      + [S.HEADER.size + i for i in new_includes]),
            "cseg_offset": bytes(code), "exports_offset": exports, "animtree_offset": trees,
            "imports_offset": b"".join(struct.pack("<HHHBB", *i[:5]) + S.words(i[5]) for i in imports),
            "stringtablefixup_offset": b"".join(struct.pack("<HBB", *s[:3]) + S.words(s[3]) for s in strings),
        }
        out, at = bytearray(data[:S.HEADER.size]) + added, S.HEADER.size
        header = dict(script.header, cseg_size=len(code), imports_count=len(imports), name=moved(script.name),
                      stringtablefixup_count=len(strings), include_count=script.include_count + len(new_includes))
        places = []
        for start, _, size, field in parts:
            places.append((at, start, len(out)))
            out += data[at:start]
            header[field] = len(out)
            places.append((start, start + size, len(out)))
            out += content.get(field, b"")
            at = start + size
        places.append((at, len(data), len(out)))
        out += data[at:]
        pack_header(out, header)
        return bytes(out), places

    try:
        places = write(lambda offset: offset)[1]        # the sizes do not depend on where things are

        def moved(offset):
            return next((new + offset - start for start, end, new in places if start <= offset < end), offset)
        return write(moved)[0]
    except struct.error as error:
        raise CompileError(f"{script.text(script.name)}: too much for one script: {error}") from error


def main(argv):
    if len(argv) not in (3, 4):
        print(__doc__, file=sys.stderr)
        return 2
    source = Path(argv[1])
    script = compile_script(source.read_text(encoding="latin1"), argv[3] if len(argv) == 4 else source.name)
    Path(argv[2]).write_bytes(script.bytes())
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
