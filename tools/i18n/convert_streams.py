#!/usr/bin/env python3
"""D1-bulk part 2 helper: wraps generator text (missions, news, mails) in UT().

  convert_streams.py <area> <file.cpp>...    rewrite files in place (keeps CRLF and Latin-1)

Converted (only runs of plain string literals, adjacent literals are kept together):
  stream insertions            out << "text"
  setters                      SetWhySoMuchMoney / SetHowSecure / SetWhoIsTheTarget /
                               SetSubject / SetBody / SetDescription ( "text" )
  mission replies              MissionNotCompleted ( m, p, msg, "text" ),  MissionFailed ( m, p, "text" )
  descriptions                 UplinkStrncpy ( description | whoisthetarget, "text", ... )
Skipped: text without letters, "END" (the briefing terminator other code looks for),
text with printf % formats, and lines that use strings as keys (SetCompletion, strcmp,
strstr, GetField, AddField, ChangeField, RECORDBANK_). The same English text always gets
the same key, <area>.<slug>.
"""
import re, sys

SKIP_LINE = re.compile(r'SetCompletion|strcmp|strstr|GetField|AddField|ChangeField|RECORDBANK_|UplinkSnprintf|sprintf')
SETTERS = ['SetWhySoMuchMoney', 'SetHowSecure', 'SetWhoIsTheTarget', 'SetSubject', 'SetBody', 'SetDescription']

def literal_run(s, i):
    """At s[i] == '"': returns (end, [literal bodies]) for a run of adjacent literals."""
    parts = []
    j = i
    while j < len(s) and s[j] == '"':
        k = j + 1
        while k < len(s) and s[k] != '"':
            if s[k] == '\n': return None
            k += 2 if s[k] == '\\' else 1
        parts.append(s[j + 1:k])
        end = k + 1
        m = re.match(r'[ \t\r\n]*', s[end:])
        nxt = end + m.end()
        if nxt < len(s) and s[nxt] == '"':
            j = nxt
            continue
        return end, parts
    return None

def slugify(text, used, keys, area):
    plain = re.sub(r'\\[nt]', ' ', text)
    words = re.findall(r'[A-Za-z0-9]+', plain.lower())[:6]
    base = '_'.join(words) or 'text'
    key = area + '.' + base
    n = 2
    while key in keys and keys[key] != text:
        key = '%s.%s_%d' % (area, base, n); n += 1
    keys[key] = text
    return key

def convertible(text):
    if not re.search(r'[A-Za-z]', re.sub(r'\\.', '', text)): return False
    if text.strip() == 'END': return False
    if re.search(r'%[-+ 0-9.]*[sdcuxfi]', text): return False
    return True

def convert(path, area, keys):
    raw = open(path, 'rb').read().decode('latin-1')
    out = []
    i = 0
    count = 0
    line_start = 0
    by_text = {}
    while i < len(raw):
        c = raw[i]
        if c == '\n': line_start = i + 1
        if raw.startswith('//', i):
            e = raw.find('\n', i); e = len(raw) if e < 0 else e
            out.append(raw[i:e]); i = e; continue
        if raw.startswith('/*', i):
            e = raw.find('*/', i); e = len(raw) if e < 0 else e + 2
            out.append(raw[i:e]); i = e; continue
        if c == "'":
            j = i + 1
            while j < len(raw) and raw[j] != "'": j += 2 if raw[j] == '\\' else 1
            out.append(raw[i:j + 1]); i = j + 1; continue
        if c == '"':
            run = literal_run(raw, i)
            if not run:
                out.append(c); i += 1; continue
            end, parts = run
            text = ''.join(parts)
            line_end = raw.find('\n', i); line_end = len(raw) if line_end < 0 else line_end
            line = raw[line_start:line_end]
            before = ''.join(out)[-200:]
            ctx_ok = False
            if re.search(r'<<\s*$', before): ctx_ok = True
            elif re.search(r'(%s)\s*\(\s*$' % '|'.join(SETTERS), before): ctx_ok = True
            elif re.search(r'UplinkStrncpy\s*\(\s*(description|whoisthetarget)\s*,\s*$', before): ctx_ok = True
            elif re.search(r'MissionNotCompleted\s*\([^;()]*,\s*$', before) or re.search(r'MissionFailed\s*\([^;()]*,\s*$', before): ctx_ok = True
            if ctx_ok and convertible(text) and not SKIP_LINE.search(line) and 'UT (' not in before[-8:]:
                key = by_text.get(text) or slugify(text, None, keys, area)
                by_text[text] = key
                out.append('UT ( "%s", %s )' % (key, raw[i:end]))
                count += 1
            else:
                out.append(raw[i:end])
            i = end
            continue
        out.append(c); i += 1
    text = ''.join(out)
    if count:
        open(path, 'wb').write(text.encode('latin-1'))
    return count

def main():
    if len(sys.argv) < 3:
        print(__doc__); sys.exit(1)
    area = sys.argv[1]
    keys = {}
    for p in sys.argv[2:]:
        print('%s: %d strings' % (p, convert(p, area, keys)))

if __name__ == '__main__':
    main()
