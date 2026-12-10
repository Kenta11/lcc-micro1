#!/usr/bin/env python3
import os
import random
import shutil
import sys
import tempfile

import run

M = 0xFFFF


def signed(v):
    return v - 0x10000 if v & 0x8000 else v


class Gen:
    def __init__(self, seed):
        self.r = random.Random(seed)
        self.vars = {}
        self.arrays = {}

    def constant(self):
        v = self.r.choice([0, 1, 2, 3, 7, 8, 100, 127, 128, 255, 256, 1000,
                           0x7FFF, 0x8000, 0x8001, 0xFF7F, 0xFF80, 0xFFFF,
                           self.r.randrange(0x10000)])
        if v < 0x8000 and self.r.random() < 0.7:
            return str(v), v, "i"
        if v > 0x8000 and self.r.random() < 0.5:
            return "(-%d)" % (0x10000 - v), v, "i"
        return "%du" % v, v, "u"

    def leaf(self):
        k = self.r.random()
        if k < 0.3:
            return self.constant()
        if k < 0.45:
            name = self.r.choice(list(self.arrays))
            values, t = self.arrays[name]
            i = self.r.randrange(len(values))
            if self.r.random() < 0.5:
                return "%s[%d]" % (name, i), values[i], t
            ix = self.r.choice(list(self.vars))
            n = self.vars[ix][0] % len(values)
            return "%s[(unsigned)%s %% %du]" % (name, ix, len(values)), values[n], t
        name = self.r.choice(list(self.vars))
        v, t = self.vars[name]
        return name, v, t

    def expr(self, depth):
        if depth <= 0 or self.r.random() < 0.25:
            return self.leaf()
        k = self.r.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>",
                           "<", "<=", ">", ">=", "==", "!=", "&&", "||",
                           "?:", "u-", "~", "!", "cast", "call", "call2"])
        a, x, s = self.expr(depth - 1)
        if k == "u-":
            return "(-%s)" % a, -x & M, s
        if k == "~":
            return "(~%s)" % a, ~x & M, s
        if k == "!":
            return "(!%s)" % a, int(x == 0), "i"
        if k == "cast":
            t = self.r.choice("iu")
            name = self.r.choice({"i": ["int", "short", "char"], "u": ["unsigned", "unsigned short"]}[t])
            return "((%s)%s)" % (name, a), x, t
        if k == "call":
            return "twice(%s)" % a, 2 * x & M, "i"
        b, y, t = self.expr(depth - 1)
        if k == "call2":
            return "diff(%s, %s)" % (a, b), (x - y) & M, "i"
        if k == "?:":
            c, z, _ = self.expr(depth - 1)
            u = "u" if "u" in (s, t) else "i"
            return "(%s ? %s : %s)" % (c, a, b), x if z else y, u
        if k in ("&&", "||"):
            v = (x != 0 and y != 0) if k == "&&" else (x != 0 or y != 0)
            return "(%s %s %s)" % (a, k, b), int(v), "i"
        if k in ("<<", ">>"):
            if self.r.random() < 0.5:
                n = self.r.randrange(16)
                b = str(n)
            else:
                n = y & 15
                b = "(%s & 15)" % b
            if k == "<<":
                v = x << n
            else:
                v = (signed(x) if s == "i" else x) >> n
            return "(%s %s %s)" % (a, k, b), v & M, s
        u = "u" if "u" in (s, t) else "i"
        p, q = (signed(x), signed(y)) if u == "i" else (x, y)
        if k in ("<", "<=", ">", ">=", "==", "!="):
            v = {"<": p < q, "<=": p <= q, ">": p > q, ">=": p >= q, "==": p == q, "!=": p != q}[k]
            return "(%s %s %s)" % (a, k, b), int(v), "i"
        if k in ("/", "%"):
            if q == 0 or (u == "i" and p == -32768 and q == -1):
                k = "+"
            else:
                d = abs(p) // abs(q) * (1 if (p < 0) == (q < 0) else -1)
                v = d if k == "/" else p - d * q
                return "(%s %s %s)" % (a, k, b), v & M, u
        v = {"+": p + q, "-": p - q, "*": p * q, "&": p & q, "|": p | q, "^": p ^ q}[k]
        return "(%s %s %s)" % (a, k, b), v & M, u

    def statement(self, lines, out):
        k = self.r.random()
        name = self.r.choice(list(self.vars))
        v, t = self.vars[name]
        if k < 0.45:
            e, x, _ = self.expr(4)
            self.vars[name] = (x, t)
            lines.append("%s = %s;" % (name, e))
        elif k < 0.6:
            op = self.r.choice(["+", "-", "*", "&", "|", "^"])
            e, y, s = self.expr(2)
            x = {"+": v + y, "-": v - y, "*": v * y, "&": v & y, "|": v | y, "^": v ^ y}[op]
            self.vars[name] = (x & M, t)
            lines.append("%s %s= %s;" % (name, op, e))
        elif k < 0.7:
            array = self.r.choice(list(self.arrays))
            values, at = self.arrays[array]
            i = self.r.randrange(len(values))
            e, x, _ = self.expr(3)
            values[i] = x
            lines.append("%s[%d] = %s;" % (array, i, e))
        elif k < 0.78:
            c, z, _ = self.expr(3)
            a, x, _ = self.expr(2)
            b, y, _ = self.expr(2)
            self.vars[name] = (x if z else y, t)
            lines.append("if (%s) %s = %s; else %s = %s;" % (c, name, a, name, b))
        elif k < 0.84:
            n = self.r.randrange(1, 6)
            step = self.r.randrange(1, 100)
            self.vars[name] = ((v + n * step) & M, t)
            lines.append("{ int k; for (k = 0; k < %d; k++) %s += %d; }" % (n, name, step))
        elif k < 0.9:
            op = self.r.choice(["++", "--"])
            self.vars[name] = ((v + (1 if op == "++" else -1)) & M, t)
            lines.append("%s%s;" % (op, name))
        else:
            e, x, _ = self.expr(4)
            lines.append('printf("%%u\\n", (unsigned)%s);' % e)
            out.append(str(x))

    def program(self):
        globals_, locals_, lines, out = [], [], [], []
        for i in range(8):
            t = self.r.choice("iu")
            name = "v%d" % i
            v = self.r.choice([0, 1, 0x7FFF, 0x8000, 0xFFFF, self.r.randrange(0x10000), self.r.randrange(20)])
            self.vars[name] = (v, t)
            decl = "%s %s = %du;" % ("int" if t == "i" else "unsigned", name, v)
            (globals_ if i < 4 else locals_).append(decl)
        for i, where in enumerate([globals_, locals_]):
            t = self.r.choice("iu")
            name = "a%d" % i
            values = [self.r.randrange(0x10000) for _ in range(self.r.choice([3, 5, 140]))]
            self.arrays[name] = (values, t)
            where.append("%s %s[%d] = {%s};" % ("int" if t == "i" else "unsigned", name, len(values),
                                                 ", ".join("%du" % v for v in values)))
        for _ in range(18):
            self.statement(lines, out)
        for name, (v, _) in self.vars.items():
            lines.append('printf("%%u\\n", (unsigned)%s);' % name)
            out.append(str(v))
        for name, (values, _) in self.arrays.items():
            for i in range(0, len(values), 31):
                lines.append('printf("%%u\\n", (unsigned)%s[%d]);' % (name, i))
                out.append(str(values[i]))
        source = ("#include <stdio.h>\n"
                  "static int twice(int x) { return x + x; }\n"
                  "static int diff(int x, int y) { return x - y; }\n"
                  + "\n".join(globals_) + "\nint main(void)\n{\n"
                  + "\n".join(locals_ + lines) + "\nreturn 0;\n}\n")
        return source, "".join(line + "\n" for line in out)


BITS = {"i": 16, "u": 16, "l": 32, "L": 32}
CTYPE = {"i": "int", "u": "unsigned", "l": "long", "L": "unsigned long"}


def convert(v, s, t):
    if s in "il" and v >> (BITS[s] - 1):
        v -= 1 << BITS[s]
    return v & ((1 << BITS[t]) - 1)


def number(v, t):
    return v - (1 << BITS[t]) if t in "il" and v >> (BITS[t] - 1) else v


def common(s, t):
    for c in "Llu":
        if c in (s, t):
            return c
    return "i"


class LongGen:

    def __init__(self, seed):
        self.r = random.Random(seed)
        self.vars = {}

    def value(self, t):
        top = (1 << BITS[t]) - 1
        return self.r.choice([0, 1, 2, 3, 100, 0x7FFF, 0x8000, 0xFFFF, 0x10000, 0x7FFFFFFF,
                              0x80000000, top, top - 1, self.r.randrange(top + 1),
                              self.r.randrange(1000)]) & top

    def leaf(self):
        if self.r.random() < 0.25:
            t = self.r.choice("lL")
            v = self.value(t)
            return "((%s)%dUL)" % (CTYPE[t], v), v, t
        name = self.r.choice(list(self.vars))
        v, t = self.vars[name]
        return name, v, t

    def expr(self, depth):
        if depth <= 0 or self.r.random() < 0.25:
            return self.leaf()
        k = self.r.choice(["+", "-", "*", "/", "%", "&", "|", "^", "<<", ">>", "<", "<=",
                           ">", ">=", "==", "!=", "u-", "~", "!", "cast", "?:", "call", "&&"])
        a, x, s = self.expr(depth - 1)
        if k == "u-":
            return "(-%s)" % a, -x & ((1 << BITS[s]) - 1), s
        if k == "~":
            return "(~%s)" % a, ~x & ((1 << BITS[s]) - 1), s
        if k == "!":
            return "(!%s)" % a, int(x == 0), "i"
        if k == "cast":
            t = self.r.choice("iulL")
            return "((%s)%s)" % (CTYPE[t], a), convert(x, s, t), t
        if k == "call":
            y = convert(x, s, "l")
            return "plus1(%s)" % a, (y + 1) & 0xFFFFFFFF, "l"
        if k in ("<<", ">>"):
            n = self.r.randrange(BITS[s])
            if self.r.random() < 0.5:
                b = str(n)
            else:
                b, y, _ = self.expr(depth - 1)
                n = y & (BITS[s] - 1)
                b = "((int)%s & %d)" % (b, BITS[s] - 1)
            v = x << n if k == "<<" else number(x, s) >> n
            return "(%s %s %s)" % (a, k, b), v & ((1 << BITS[s]) - 1), s
        b, y, t = self.expr(depth - 1)
        if k == "&&":
            return "(%s && %s)" % (a, b), int(x != 0 and y != 0), "i"
        u = common(s, t)
        if k == "?:":
            c, z, _ = self.expr(depth - 1)
            return "(%s ? %s : %s)" % (c, a, b), convert(x, s, u) if z else convert(y, t, u), u
        p, q = number(convert(x, s, u), u), number(convert(y, t, u), u)
        mask = (1 << BITS[u]) - 1
        if k in ("<", "<=", ">", ">=", "==", "!="):
            v = {"<": p < q, "<=": p <= q, ">": p > q, ">=": p >= q, "==": p == q, "!=": p != q}[k]
            return "(%s %s %s)" % (a, k, b), int(v), "i"
        if k in ("/", "%"):
            if q == 0 or (u in "il" and q == -1 and p == -(1 << (BITS[u] - 1))):
                k = "+"
            else:
                d = abs(p) // abs(q) * (1 if (p < 0) == (q < 0) else -1)
                v = d if k == "/" else p - d * q
                return "(%s %s %s)" % (a, k, b), v & mask, u
        v = {"+": p + q, "-": p - q, "*": p * q, "&": p & q, "|": p | q, "^": p ^ q}[k]
        return "(%s %s %s)" % (a, k, b), v & mask, u

    def program(self):
        globals_, locals_, lines, out = [], [], [], []

        def show(e, v, t):
            lines.append('printf("%%lu\\n", (unsigned long)%s);' % e)
            out.append(str(convert(v, t, "L")))

        for i in range(8):
            t = "iulLllLL"[i]
            name = "v%d" % i
            v = self.value(t)
            self.vars[name] = (v, t)
            (globals_ if i % 2 else locals_).append("%s %s = %dUL;" % (CTYPE[t], name, v))
        for _ in range(10):
            name = self.r.choice(list(self.vars))
            v, t = self.vars[name]
            k = self.r.random()
            if k < 0.5:
                e, x, s = self.expr(3)
                self.vars[name] = (convert(x, s, t), t)
                lines.append("%s = %s;" % (name, e))
            elif k < 0.65:
                op = self.r.choice("+-*&|^")
                e, y, s = self.expr(2)
                u = common(t, s)
                p, q = number(convert(v, t, u), u), number(convert(y, s, u), u)
                x = {"+": p + q, "-": p - q, "*": p * q, "&": p & q, "|": p | q, "^": p ^ q}[op]
                self.vars[name] = (convert(x & ((1 << BITS[u]) - 1), u, t), t)
                lines.append("%s %s= %s;" % (name, op, e))
            else:
                e, x, s = self.expr(3)
                show(e, x, s)
        for name, (v, t) in self.vars.items():
            show(name, v, t)
        source = ("#include <stdio.h>\n"
                  "static long plus1(long x) { return x + 1; }\n"
                  + "\n".join(globals_) + "\nint main(void)\n{\n"
                  + "\n".join(locals_ + lines) + "\nreturn 0;\n}\n")
        return source, "".join(line + "\n" for line in out)


def main():
    first = int(sys.argv[1]) if len(sys.argv) > 1 else 0
    count = int(sys.argv[2]) if len(sys.argv) > 2 else 20
    failed = []
    for seed in range(first, first + count):
        source, expected = (LongGen if seed % 2 else Gen)(seed).program()
        tmp = tempfile.mkdtemp()
        path = os.path.join(tmp, "f.c")
        with open(path, "w") as f:
            f.write(source)
        try:
            out, log = run.run([path], tmp)
            ok = out == expected and "CPU HALTED" in log and "OV LAMP" not in log
            detail = "output differs"
        except Exception as e:
            ok, detail = False, str(e)[-600:]
        if ok:
            shutil.rmtree(tmp)
        else:
            failed.append(seed)
            print("seed %d: %s (%s)" % (seed, detail, tmp))
    print("%d programs, %d failed %s" % (count, len(failed), failed[:20]))
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
