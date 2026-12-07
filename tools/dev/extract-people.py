#!/usr/bin/env python3
# ReImagined (phase 2, people): writes uplink/content/data/people/vanilla.json from the C++ that
# generates people and agents, so every text, table and number is copied by script, never retyped:
#   uplink/src/world/generator/worldgenerator.cpp   GeneratePerson, GenerateAgent (age, photo, voice, rating)
#   uplink/src/world/generator/namegenerator.cpp    the name list files and the "forename surname" format
#   uplink/src/world/generator/recordgenerator.cpp  social security, criminal, academic, financial and player records
#   uplink/src/game/data/data.h                     the #defines those use
#
#   tools/dev/extract-people.py            print the JSON
#   tools/dev/extract-people.py --write    write the data file
#   tools/dev/extract-people.py --check    exit 1 if the data file differs (tools/ci/people-parity.sh)
#
# Every value is matched against the exact code shape it comes from; if the C++ changes shape, the
# script stops with a message instead of guessing. The name lists themselves stay in the game's
# data/fornames.txt, data/surnames.txt and data/agentaliases.txt (already data); the JSON names them.
import json
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
GEN = os.path.join(ROOT, "uplink", "src", "world", "generator")
DATA_H = os.path.join(ROOT, "uplink", "src", "game", "data", "data.h")
OUT = os.path.join(ROOT, "uplink", "content", "data", "people", "vanilla.json")

ESC = {'n': '\n', 't': '\t', '"': '"', "'": "'", '\\': '\\', 'r': '\r'}


class Fail(Exception):
    pass


def read(path):
    with open(path, "rb") as f:
        return f.read().decode("latin-1").replace("\r\n", "\n")


def strip_comments(src):
    out, i, n = [], 0, len(src)
    while i < n:
        if src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
        elif src[i] in "\"'":
            q, j = src[i], i + 1
            while j < n and src[j] != q:
                j += 2 if src[j] == "\\" else 1
            out.append(src[i:j + 1])
            i = j + 1
        else:
            out.append(src[i])
            i += 1
    return "".join(out)


def unescape(body):
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c == "\\":
            if i + 1 >= len(body) or body[i + 1] not in ESC:
                raise Fail("unsupported escape in %r" % body)
            out.append(ESC[body[i + 1]])
            i += 2
            continue
        out.append(c)
        i += 1
    return "".join(out)


STR = r'"((?:[^"\\]|\\.)*)"'


def literal(expr):
    """A C string literal, or adjacent literals ("a" "b"), as text."""
    parts = re.findall(STR, expr)
    rest = re.sub(STR, "", expr).strip()
    if not parts or rest:
        raise Fail("not a string literal: %r" % expr)
    return "".join(unescape(p) for p in parts)


def body_of(src, signature):
    at = src.find(signature)
    if at < 0:
        raise Fail("function not found: " + signature)
    i = src.index("{", at)
    depth = 0
    for j in range(i, len(src)):
        if src[j] == "{":
            depth += 1
        elif src[j] == "}":
            depth -= 1
            if depth == 0:
                return src[i + 1:j]
    raise Fail("unbalanced braces in " + signature)


def find(body, pattern, what, count=1):
    m = re.findall(pattern, body)
    if len(m) != count:
        raise Fail("%s: expected %d match(es) of %r, found %d" % (what, count, pattern, len(m)))
    return m[0] if count == 1 else m


def ws(pattern):
    """A pattern where every space means optional whitespace."""
    return pattern.replace(" ", r"\s*")


def defines():
    out = {}
    for m in re.finditer(r"^\s*#define\s+(\w+)\s+(-?\d+)\b", read(DATA_H), re.M):
        out[m.group(1)] = int(m.group(2))
    return out


def number(tok, consts):
    tok = tok.strip()
    m = re.fullmatch(r"(\w+)\s*\+\s*(\d+)", tok)
    if m:
        return number(m.group(1), consts) + int(m.group(2))
    if re.fullmatch(r"-?\d+(\.\d+)?f?", tok):
        v = float(tok.rstrip("f"))
        return int(v) if v == int(v) else v
    if tok in consts:
        return consts[tok]
    raise Fail("unknown number %r" % tok)


def switch_strings(body, var, what):
    """The strings of a 'switch ( RandomNumber ( n ) )' whose cases copy a literal into 'var'.
    Returns (n, [strings in case order])."""
    m = re.search(ws(r"switch \( NumberGenerator::RandomNumber \( (\d+) \) \) \{"), body)
    if not m:
        raise Fail(what + ": no switch on RandomNumber")
    n = int(m.group(1))
    block = body[m.end():]
    cases = re.findall(ws(r"case (\d+) : UplinkStrncpy \( " + var + r" , " + STR + r" , sizeof \( " + var + r" \) \) ;"), block)
    out = {}
    for num, text in cases:
        if int(num) in out:
            break           # the next switch on the same variable
        out[int(num)] = unescape(text)
    if sorted(out) != list(range(n)):
        raise Fail("%s: cases %s do not cover RandomNumber ( %d )" % (what, sorted(out), n))
    return n, [out[i] for i in range(n)]


def split_switches(body, var, what, expect):
    """'expect' consecutive switches that fill 'var'."""
    out, rest = [], body
    for k in range(expect):
        m = re.search(ws(r"switch \( NumberGenerator::RandomNumber \( \d+ \) \) \{"), rest)
        if not m:
            raise Fail(what + ": expected %d switches" % expect)
        end = rest.index("}", m.end())
        out.append(switch_strings(rest[m.start():end + 1], var, what)[1])
        rest = rest[end + 1:]
    return out


def conviction_table(block, what):
    m = re.search(ws(r"switch \( \(int\) NumberGenerator::RandomNormalNumber \( (\d+) , (\d+) \) \) \{"), block)
    if not m:
        raise Fail(what + ": no switch on RandomNormalNumber")
    normal, rng = int(m.group(1)), int(m.group(2))
    sw = block[m.end():]
    table = {}
    for cm in re.finditer(ws(r"case (\d+) :") + r"(.*?)(?=case\s+\d+\s*:|default\s*:)", sw, re.S):
        num, stmt = int(cm.group(1)), cm.group(2).strip()
        if re.fullmatch(r"break\s*;", stmt):
            table[num] = ""
            continue
        sm = re.fullmatch(ws(r"convictions << ") + STR + ws(r" ; numconv\+\+ ; break ;"), stmt)
        if not sm:
            raise Fail("%s: case %d has an unexpected shape: %r" % (what, num, stmt))
        text = unescape(sm.group(1))
        if not text.endswith("\n"):
            raise Fail("%s: conviction %r does not end in a newline" % (what, text))
        table[num] = text[:-1]
    lo, hi = normal - rng, normal + rng
    if sorted(table) != list(range(lo, hi + 1)) or lo != 0:
        raise Fail("%s: cases %s do not cover the roll 0..%d" % (what, sorted(table), hi))
    return {"normal": normal, "range": rng}, [table[i] for i in range(hi + 1)]


def names(src):
    body = body_of(src, "void NameGenerator::LoadNames ()")
    out = {}
    for key, var in (("forenames", "fornames"), ("surnames", "surnames"), ("agent_handles", "agentaliases")):
        m = re.search(ws(r"if \( " + var + r"\.Size \(\) == 0 [^{]*\{.*?RsArchiveFileOpen \( ") + STR, body, re.S)
        if not m:
            raise Fail("LoadNames: no file for " + var)
        out[key] = {"file": unescape(m.group(1))}
    pn = body_of(src, "char *NameGenerator::GeneratePersonName ()")
    fmt = find(pn, ws(r"UplinkSnprintf \( name , sizeof \( name \) , ") + STR + ws(r" , forname , surname \) ;"), "GeneratePersonName")
    fmt = unescape(fmt)
    if fmt.count("%s") != 2 or "{" in fmt or "}" in fmt:
        raise Fail("GeneratePersonName: unexpected format %r" % fmt)
    out["format"] = fmt.replace("%s", "{forename}", 1).replace("%s", "{surname}", 1)
    return out


def person(src, consts, agent):
    sig = "Agent *WorldGenerator::GenerateAgent ()" if agent else "Person *WorldGenerator::GeneratePerson ()"
    body = body_of(src, sig)
    age = find(body, ws(r"int age = \(int\) NumberGenerator::RandomNormalNumber \( (\w+) , (\w+) \) ;"), sig)
    photo = find(body, ws(r"int photo = NumberGenerator::RandomNumber \( ([\w ]+?\+ \d+|\w+) \) ;"), sig)
    voice = find(body, ws(r"voice = NumberGenerator::RandomNumber \( (\w+) \) \+ (\d+) ;"), sig)
    out = {"age": {"normal": number(age[0], consts), "range": number(age[1], consts)},
           "photo": {"count": number(photo, consts)},
           "voice": {"count": number(voice[0], consts), "first": int(voice[1])}}
    if agent:
        r = find(body, ws(r"rating\.SetUplinkRating \( \(int\) NumberGenerator::RandomNormalNumber \( (\w+) , (\w+) \) \) ;"), sig)
        out["uplink_rating"] = {"normal": number(r[0], consts), "range": number(r[1], consts)}
    return out


def social_security(src):
    sig = "void RecordGenerator::GenerateRecord_SocialSecurity ( char *personname, int age )"
    body = body_of(src, sig)
    m = find(body, ws(r"UplinkSnprintf \( dob , sizeof \( dob \) , ") + STR +
             ws(r" , NumberGenerator::RandomNumber \( (\d+) \) \+ 1 , NumberGenerator::RandomNumber \( (\d+) \) \+ 1 , (\d+) - age \) ;"), sig)
    fmt = unescape(m[0])
    if fmt.count("%d") != 3:
        raise Fail(sig + ": unexpected date format %r" % fmt)
    dob = fmt.replace("%d", "{day}", 1).replace("%d", "{month}", 1).replace("%d", "{year}", 1)
    num = find(body, ws(r", \"%d\" , (\d+) \+ NumberGenerator::RandomNumber \( (\d+) \) \) ;"), sig)
    marital, personal = split_switches(body, "maritalstatus", sig, 1)[0], split_switches(body[body.index("char personalstatus"):], "personalstatus", sig, 1)[0]
    return {"dob": dob, "dob_day": int(m[1]), "dob_month": int(m[2]), "dob_year": int(m[3]),
            "number": {"base": int(num[0]), "random": int(num[1])},
            "marital_status": marital, "personal_status": personal}


def criminal(src, consts):
    sig = "void RecordGenerator::GenerateRecord_Criminal ( char *personname, int age )"
    body = body_of(src, sig)
    # Split on the else of "uplinkrating == 0": an ordinary person, then an Uplink agent.
    m = re.search(ws(r"if \( person->rating\.uplinkrating == 0 \) \{"), body)
    if not m:
        raise Fail(sig + ": no uplinkrating == 0 test")
    rest = body[m.end():]
    ag = re.search(ws(r"\} else \{ if \( NumberGenerator::RandomNumber \(100\) < (\w+) \)"), rest)
    if not ag:
        raise Fail(sig + ": no agent branch")
    pblock, ablock = rest[:ag.start()], rest[ag.start():]
    pchance = find(pblock, ws(r"if \( NumberGenerator::RandomNumber \(100\) < (\w+) \)"), sig + " person")
    pcount = find(pblock, ws(r"int numconvictions = \( age / (\d+) \) \+ NumberGenerator::RandomNumber \( (\d+) \) ;"), sig + " person")
    acount = find(ablock, ws(r"int numconvictions = \( person->rating\.uplinkrating \) \+ NumberGenerator::RandomNumber \( (\d+) \) ;"), sig + " agent")
    proll, pconv = conviction_table(pblock, sig + " person")
    aroll, aconv = conviction_table(ablock, sig + " agent")
    nones = set(re.findall(ws(r"convictions << ") + STR + r"\s*;", body))
    nones = {unescape(s) for s in nones if not unescape(s).endswith("\n")}
    if len(nones) != 1:
        raise Fail(sig + ": expected one 'no convictions' text, found %r" % nones)
    return {"none": nones.pop(),
            "person": {"chance": number(pchance, consts), "count": {"age_divide": int(pcount[0]), "random": int(pcount[1])},
                       "roll": proll, "convictions": pconv},
            "agent": {"chance": number(ag.group(1), consts), "count": {"rating": 1, "random": int(acount)},
                      "roll": aroll, "convictions": aconv}}


def academic(src):
    sig = "void RecordGenerator::GenerateRecord_Academic ( char *personname, int age )"
    body = body_of(src, sig)
    brains = find(body, ws(r"int brains = \(int\) NumberGenerator::RandomNormalNumber \( (\d+) , (\d+) \) ;"), sig)
    college_age = find(body, ws(r"if \( age >= (\d+) \) \{"), sig)
    subjects = [unescape(s) for s in re.findall(ws(r"possiblequals\.PutData \( ") + STR + ws(r" ?\) ;"), body)]
    grades_src = find(body, ws(r"char grades \[\] = \{ ([^}]*) \} ;"), sig)
    grades = [unescape(g) for g in re.findall(r"'((?:[^'\\]|\\.))'", grades_src)]
    per_brains = find(body, ws(r"int numquals = NumberGenerator::RandomNumber \( brains / (\d+) \) ;"), sig)
    line = find(body, ws(r"collegequals << possiblequals\.GetData \(thisqualindex\) << ") + STR + ws(r" << grades \[grade\] << ") + STR + r"\s*;", sig)
    college_line = "{subject}" + unescape(line[0]) + "{grade}" + unescape(line[1])
    uni = find(body, ws(r"if \( age >= (\d+) && brains > (\d+) \) \{"), sig)
    degree = split_switches(body[body.index("char degreesubject"):], "degreesubject", sig, 1)[0]
    uni_text = find(body, ws(r"universityquals << degreesubject << ") + STR + ws(r" << degreelevel ;"), sig)
    other = find(body, ws(r"if \( age > (\d+) && brains > (\d+) \) \{"), sig)
    quals = split_switches(body[body.index("char qualification"):], "qualification", sig, 1)[0]
    iq = find(body, ws(r"rec->AddField \( \"IQ\" , brains \+ (\d+) \) ;"), sig)
    nones = {unescape(s) for s in re.findall(ws(r"(?:collegequals|universityquals|otherquals) << ") + STR + r"\s*;", body)}
    if len(nones) != 1:
        raise Fail(sig + ": expected one 'None' text, found %r" % nones)
    return {"none": nones.pop(),
            "brains": {"normal": int(brains[0]), "range": int(brains[1])},
            "iq_offset": int(iq),
            "college": {"min_age": int(college_age), "per_brains": int(per_brains), "subjects": subjects, "grades": grades, "line": college_line},
            "university": {"min_age": int(uni[0]), "brains_above": int(uni[1]), "subjects": degree,
                           "text": "{subject}" + unescape(uni_text) + "{class}"},
            "other": {"min_age": int(other[0]) + 1, "brains_above": int(other[1]), "qualifications": quals}}


def financial(src):
    sig = "void RecordGenerator::GenerateRecord_Financial ( char *personname, int age )"
    body = body_of(src, sig)
    s = find(body, ws(r"int financial_situation = \(int\) NumberGenerator::RandomNormalNumber \( (\d+) , (\d+) \) ;"), sig)
    return {"situation": {"normal": int(s[0]), "range": int(s[1])}}


def player(src):
    sig = "void RecordGenerator::GenerateRecords_Player ( char *playername )"
    body = body_of(src, sig)
    out = {}
    for key, var, comp in (("social_security", "socsec", "International Social Security Database"),
                           ("criminal", "crim", "Global Criminal Database"),
                           ("academic", "ac", "International Academic Database")):
        fields = {}
        for m in re.finditer(ws(var + r"->AddField \( ") + r"(RECORDBANK_NAME|" + STR + r")\s*,\s*(.*?)\s*\)\s*;", body, re.S):
            if m.group(1) == "RECORDBANK_NAME":
                if m.group(3).strip() != "playername":
                    raise Fail(sig + ": unexpected name field " + m.group(3))
                continue
            fields[unescape(m.group(2))] = literal(m.group(3))
        if not fields:
            raise Fail(sig + ": no fields for " + var)
        find(body, ws(r"GetComputer \( ") + re.escape('"' + comp + '"') + ws(r" \)"), sig)
        out[key] = fields
    return out


def build():
    consts = defines()
    wg = strip_comments(read(os.path.join(GEN, "worldgenerator.cpp")))
    ng = strip_comments(read(os.path.join(GEN, "namegenerator.cpp")))
    rg = strip_comments(read(os.path.join(GEN, "recordgenerator.cpp")))
    people = {
        "_comment": "Written by tools/dev/extract-people.py from worldgenerator.cpp, namegenerator.cpp, recordgenerator.cpp "
                    "and data.h. Do not edit by hand: patch it from a mod (docs/reimagined/MODDING.md, People and agents).",
        "names": names(ng),
        "person": person(wg, consts, False),
        "agent": person(wg, consts, True),
        "social_security": social_security(rg),
        "criminal": criminal(rg, consts),
        "academic": academic(rg),
        "financial": financial(rg),
        "player": player(rg),
    }
    return {"format": 1, "people": people}


def render(obj):
    return json.dumps(obj, indent=2, ensure_ascii=True) + "\n"


def main():
    try:
        text = render(build())
    except Fail as e:
        print("extract-people: " + str(e), file=sys.stderr)
        return 2
    if any(ord(c) > 126 for c in text):
        print("extract-people: note: non-ASCII text (escaped in the JSON)", file=sys.stderr)
    if "--write" in sys.argv:
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        with open(OUT, "w", newline="\n") as f:
            f.write(text)
        print("wrote " + os.path.relpath(OUT, ROOT))
        return 0
    if "--check" in sys.argv:
        try:
            have = open(OUT, encoding="utf-8").read()
        except OSError:
            have = ""
        if have != text:
            print("extract-people: %s differs from the C++ (run tools/dev/extract-people.py --write)" % os.path.relpath(OUT, ROOT))
            return 1
        print("extract-people: %s matches the C++" % os.path.relpath(OUT, ROOT))
        return 0
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
