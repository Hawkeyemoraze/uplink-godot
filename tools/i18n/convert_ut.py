#!/usr/bin/env python3
"""D1-bulk helper: wraps player-visible string literals in UT() and lists UT() keys.

  convert_ut.py convert <area> <file.cpp>...   rewrite files in place (keeps CRLF and Latin-1)
  convert_ut.py extract <dir-or-file>...       print every UT("key", "english") as JSON (key -> english)

Converted calls (only when the argument is exactly one plain string literal):
  EclRegisterButton / EclRegisterImageButton   caption and tooltip
  EclRegisterCaptionChange                     new caption
  ->SetCaption / ->SetTooltip                  the text
Skipped on purpose: empty or symbol-only text, text with printf % formats (needs UtFormat by hand),
and any text that also appears somewhere else in the file as a literal (it may be compared).
Keys are <area>.<file>.<slug>; an existing UT key is never touched.
"""
import json, os, re, sys

CALLS = {
    'EclRegisterButton': 'button',
    'EclRegisterImageButton': 'button',
    'EclRegisterCaptionChange': 'caption',
    'SetCaption': 'single',
    'SetTooltip': 'single',
}

def read(path):
    raw = open(path, 'rb').read()
    return raw.decode('latin-1')

def write(path, text):
    open(path, 'wb').write(text.encode('latin-1'))

def scan_string(s, i):
    """s[i] == '"'; returns index after the closing quote."""
    j = i + 1
    while j < len(s):
        if s[j] == '\\': j += 2; continue
        if s[j] == '"': return j + 1
        if s[j] == '\n': return j
        j += 1
    return j

def find_args(s, open_idx):
    """open_idx at '('; returns (list of (start, end) top-level arg spans, index after ')')."""
    depth = 0; i = open_idx; args = []; start = open_idx + 1
    while i < len(s):
        c = s[i]
        if c == '"': i = scan_string(s, i); continue
        if c == "'":
            j = i + 1
            while j < len(s) and s[j] != "'":
                j += 2 if s[j] == '\\' else 1
            i = j + 1; continue
        if s.startswith('//', i):
            i = s.find('\n', i);  i = len(s) if i < 0 else i; continue
        if s.startswith('/*', i):
            i = s.find('*/', i); i = len(s) if i < 0 else i + 2; continue
        if c in '([{': depth += 1
        elif c in ')]}':
            depth -= 1
            if depth == 0:
                args.append((start, i)); return args, i + 1
        elif c == ',' and depth == 1:
            args.append((start, i)); start = i + 1
        i += 1
    return None, i

STRING_ARG = re.compile(r'^\s*"((?:[^"\\\n]|\\.)*)"\s*$')

def convertible(text):
    if '%' in text: return False
    if re.match(r'^[\w\-./:@]+$', text) and ('.' in text or '/' in text): return False     # host names, file names
    if not re.search(r'[A-Za-z]{2}', text): return False
    if text.strip() != text and len(text.strip()) < 2: return False
    return True

def slug(text):
    t = re.sub(r'\\.', ' ', text)
    t = re.sub(r'[^A-Za-z0-9]+', '_', t).strip('_').lower()
    words = t.split('_')[:5]
    return '_'.join(words)[:32] or 'text'

def convert_file(path, area):
    s = read(path)
    stem = os.path.splitext(os.path.basename(path))[0]
    stem = re.sub(r'_interface$|interface$', '', stem) or stem
    stem = re.sub(r'[^a-z0-9]', '', stem.lower())
    # every literal in the file, counted, to find texts that are used elsewhere
    literal_count = {}
    for m in re.finditer(r'"((?:[^"\\\n]|\\.)*)"', s):
        literal_count[m.group(1)] = literal_count.get(m.group(1), 0) + 1
    used_keys = set(re.findall(r'UT\s*\(\s*"([^"]+)"', s))
    text_to_key = {}
    edits = []          # (start, end, replacement)
    for m in re.finditer(r'\b(' + '|'.join(CALLS) + r')\s*\(', s):
        # skip declarations / definitions / comment lines
        line_start = s.rfind('\n', 0, m.start()) + 1
        prefix = s[line_start:m.start()]
        if '//' in prefix or prefix.strip().startswith('*') or re.search(r'\b(void|int|bool|static)\s+\w*(::)?\s*$', prefix):
            continue
        args, end = find_args(s, m.end() - 1)
        if not args: continue
        kind = CALLS[m.group(1)]
        if kind == 'button':
            if len(args) == 6: idxs = [4]
            elif len(args) == 7: idxs = [4, 5]
            else: continue
        elif kind == 'caption':
            idxs = [1] if len(args) >= 2 else []
        else:
            idxs = [0] if len(args) == 1 else []
        for n, ai in enumerate(idxs):
            a0, a1 = args[ai]
            sm = STRING_ARG.match(s[a0:a1])
            if not sm: continue
            text = sm.group(1)
            if not convertible(text) or literal_count.get(text, 0) != 1 and text not in text_to_key: 
                # literal appears more than once in the file: fine only if all uses are our own captions
                if not convertible(text): continue
            key = text_to_key.get(text)
            if key is None:
                tip = kind == 'button' and len(args) == 7 and ai == 5
                base = '%s.%s.%s%s' % (area, stem, slug(text), '_tip' if tip else '')
                key = base; k = 2
                while key in used_keys: key = '%s_%d' % (base, k); k += 1
                used_keys.add(key); text_to_key[text] = key
            lit_start = a0 + len(s[a0:a1]) - len(s[a0:a1].lstrip())
            lit_end = a1 - (len(s[a0:a1]) - len(s[a0:a1].rstrip()))
            edits.append((lit_start, lit_end, 'UT("%s", "%s")' % (key, text)))
    # drop edits whose text is also a literal elsewhere that we do not convert (possible comparison)
    converted_counts = {}
    for st, en, rep in edits:
        t = re.match(r'UT\("[^"]+", "(.*)"\)$', rep).group(1)
        converted_counts[t] = converted_counts.get(t, 0) + 1
    final = [e for e in edits if literal_count.get(re.match(r'UT\("[^"]+", "(.*)"\)$', e[2]).group(1), 0) == converted_counts[re.match(r'UT\("[^"]+", "(.*)"\)$', e[2]).group(1)]]
    if not final: return 0
    out = s
    for st, en, rep in sorted(final, key=lambda e: -e[0]):
        out = out[:st] + rep + out[en:]
    # mark changed lines
    lines_changed = set()
    for st, en, rep in final: lines_changed.add(s.count('\n', 0, st))
    # include: add after the last #include
    inc = '#include "reimagined/localization/localization.h"'
    if inc not in out:
        incs = [m for m in re.finditer(r'^#include[^\r\n]*', out, re.M)]
        nl = '\r\n' if '\r\n' in out else '\n'
        mm = [m for m in incs if 'mmgr.h' in m.group(0)]
        pos = mm[0].start() if mm else incs[-1].end()          # mmgr.h must stay the last include
        text = inc + '\t// ReImagined (D1-bulk)' + nl if mm else nl + inc + '\t// ReImagined (D1-bulk)'
        out = out[:pos] + text + out[pos:]
        lines_changed = set(l + 1 if l >= out[:pos].count('\n') else l for l in lines_changed)
    # per-line comment
    nl = '\r\n' if '\r\n' in out else '\n'
    parts = out.split(nl)
    for l in lines_changed:
        if l < len(parts) and '//' not in parts[l] and 'UT(' in parts[l]:
            parts[l] += '\t\t// ReImagined (D1-bulk)'
    out = nl.join(parts)
    write(path, out)
    return len(final)

def extract(paths):
    result = {}
    files = []
    for p in paths:
        if os.path.isdir(p):
            for root, _, names in os.walk(p):
                files += [os.path.join(root, n) for n in names if n.endswith('.cpp')]
        else: files.append(p)
    for f in sorted(files):
        s = read(f)
        for m in re.finditer(r'\bUT\s*\(\s*"([^"]+)"\s*,\s*"((?:[^"\\\n]|\\.)*)"', s):
            result.setdefault(m.group(1), m.group(2).encode('latin-1', 'replace').decode('latin-1'))
    return result

if __name__ == '__main__':
    if len(sys.argv) >= 4 and sys.argv[1] == 'convert':
        total = 0
        for f in sys.argv[3:]:
            n = convert_file(f, sys.argv[2])
            if n: print('%4d  %s' % (n, f))
            total += n
        print('converted', total)
    elif len(sys.argv) >= 3 and sys.argv[1] == 'extract':
        print(json.dumps(extract(sys.argv[2:]), indent=2, ensure_ascii=False, sort_keys=True))
    else:
        print(__doc__)
