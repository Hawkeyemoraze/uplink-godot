#!/usr/bin/env python3
# ReImagined (phase 6): turns C++ text expressions from world/generator/plotgenerator.cpp into the
# text values of data/plot/*.json, so story text is copied by script, never retyped.
#   tools/dev/plot-cstr.py <file> <first line> <last line>
# Reads the lines, finds every string expression (adjacent "literals", UT ( "key", "literals" ),
# and << chains of those with other expressions) and prints one JSON text value per statement.
# Anything that is not a literal or UT() comes out as {"expr": "..."}: replace it by hand with
# {"handle": ...}, {"name": ...}, {"var": ...} or {"ip": ...} (see reimagined/plot/plotops.h).
import json
import re
import sys

ESC = {'n': '\n', 't': '\t', '"': '"', "'": "'", '\\': '\\', '0': '\0', 'r': '\r'}


def unescape(body):
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c == '\\' and i + 1 < len(body):
            n = body[i + 1]
            if n == 'x':
                m = re.match(r'[0-9a-fA-F]{1,2}', body[i + 2:])
                out.append(chr(int(m.group(0), 16)))
                i += 2 + len(m.group(0))
                continue
            out.append(ESC.get(n, n))
            i += 2
            continue
        out.append(c)
        i += 1
    return ''.join(out)


TOKEN = re.compile(r'\s+|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|<<|\d+(?:\.\d+)?f?|[A-Za-z_][A-Za-z_0-9]*|->|.', re.S)


def tokens(src):
    for m in TOKEN.finditer(src):
        t = m.group(0)
        if t.isspace() or t.startswith('//') or t.startswith('/*'):
            continue
        yield t


def parse_chain(toks, i):
    """Parse 'a << b << c' parts until ';' or ')' at depth 0. Returns (parts, i)."""
    parts = []
    while i < len(toks):
        t = toks[i]
        if t in (';',) or t == ')':
            break
        if t == '<<' or t == ',':
            i += 1
            continue
        if t.startswith('"'):
            s = ''
            while i < len(toks) and toks[i].startswith('"'):
                s += unescape(toks[i][1:-1])
                i += 1
            parts.append(s)
            continue
        if t == 'UT' and toks[i + 1] == '(':
            key = unescape(toks[i + 2][1:-1])
            j = i + 4
            s = ''
            while toks[j].startswith('"'):
                s += unescape(toks[j][1:-1])
                j += 1
            assert toks[j] == ')', toks[j - 2:j + 2]
            parts.append({'ut': key, 'en': s})
            i = j + 1
            continue
        if t.startswith("'"):
            if unescape(t[1:-1]) != '\0':
                parts.append(unescape(t[1:-1]))
            i += 1
            continue
        # other expression: collect until << or ; or unbalanced )
        depth, expr = 0, []
        while i < len(toks):
            t = toks[i]
            if depth == 0 and (t in ('<<', ';', ',') or t == ')'):
                break
            if t == '(':
                depth += 1
            if t == ')':
                depth -= 1
            expr.append(t)
            i += 1
        parts.append({'expr': ' '.join(expr)})
    return parts, i


def main():
    path, a, b = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    lines = open(path, encoding='latin-1').read().split('\n')[a - 1:b]
    toks = list(tokens('\n'.join(lines)))
    i = 0
    while i < len(toks):
        t = toks[i]
        if t.startswith('"') or (t == 'UT' and i + 1 < len(toks) and toks[i + 1] == '('):
            start = max(0, i - 6)
            ctx = ' '.join(toks[start:i])
            parts, i = parse_chain(toks, i)
            parts = [p for p in parts if p != '']
            merged = []
            for p in parts:
                if merged and isinstance(p, str) and isinstance(merged[-1], str):
                    merged[-1] += p
                else:
                    merged.append(p)
            val = merged[0] if len(merged) == 1 else merged
            print('// after: ' + ctx)
            print(json.dumps(val, ensure_ascii=False))
        else:
            i += 1


if __name__ == '__main__':
    main()
