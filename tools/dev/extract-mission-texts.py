#!/usr/bin/env python3
# ReImagined (phase 2, mission texts): extracts the contract text of the vanilla mission kinds from
# uplink/src/world/generator/missiongenerator.cpp into uplink/content/data/missiontexts/vanilla.json.
#
#   tools/dev/extract-mission-texts.py            # write the JSON
#   tools/dev/extract-mission-texts.py --check    # exit 1 if the JSON is not what the C++ gives
#   tools/dev/extract-mission-texts.py --list F   # the text statements of one generator, numbered (to edit SPEC)
#
# Nothing is retyped: every piece of text comes from a string literal in the C++ (UT ( "key", "english" ),
# plain literals, printf formats). Values the C++ inserts become {tokens}, named by the EXPR table below
# (per kind overrides in SPEC). SPEC says which C++ statements make up each field, by kind of statement
# and number inside the function (see --list). Every text statement of a generator must be used, so
# nothing is left behind. Format of the JSON: docs/reimagined/MODDING.md ("Mission texts").
import glob, json, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
# The generators were split over missiongenerator*.cpp (core, _generate, _complete); read them all.
SRCS = sorted(glob.glob(os.path.join(ROOT, "uplink/src/world/generator/missiongenerator*.cpp")))
OUT = os.path.join(ROOT, "uplink/content/data/missiontexts/vanilla.json")

# C++ expression (tokens joined by one space) -> token name
EXPR = {
    "payment": "payment",
    "difficulty": "difficulty",
    "Rating :: GetUplinkRatingString ( acceptrating )": "rating",
    "datasize": "filesize",
    "employer -> name": "employer",
    "personname": "contact",
    "target -> name": "target_name",
    "target -> ip": "target_ip",
    "target -> companyname": "target_company",
    "datatitle": "filename",
    "10 * int ( totalsize / 10 )": "space",
    "ourcomp -> name": "dump_name",
    "ourcomp -> ip": "dump_ip",
    "username": "username",
    "password": "password",
    "taccount -> name": "account_name",
    "taccount -> accountnumber": "account_number",
    "degreesubject": "subject",
    "degreelevel": "class",
    "qualification": "qualification",
    "person -> name": "person",
    "person -> localhost": "person_ip",
    "source -> name": "source_name",
    "source -> ip": "source_ip",
    "sacc -> accountnumber": "account_number",
    "sacc -> password": "account_password",
    "amount": "amount",
    "game -> GetWorld ( ) -> date . GetShortString ( )": "date",
    "reason": "reason",
    "bank -> name": "bank_name",
    "bank -> ip": "bank_ip",
    "account -> accountnumber": "account_number",
    "duedate -> GetLongString ( )": "due_date",
    "hacked -> name": "target_name",
    "hacked -> ip": "target_ip",
    "contact": "contact",
    "sourceaccount -> accountnumber": "source_account",
    "sourceaccount -> name": "source_account_name",
    "amount_to_transfer": "amount",
    "targetaccount -> accountnumber": "target_account",
}

FIELDS = ["description", "details", "fulldetails", "whysomuchmoney", "howsecure", "whoisthetarget"]

# A field or part: a list of pieces. A piece is (category, index) for one C++ statement, or "{token}".
# A value that is a list of piece lists is a list of variants (the C++ picks one).
# "expr" overrides EXPR inside this kind; ("cat", i, {expr: token}) overrides it for one statement.
SPEC = {
    "steal_single": {
        "func": "Generate_StealSingleFile ( Company *employer, Computer *target )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)]],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0), "{encryption}", "{compression}", ("fulldetails", 5)],
        "encryption": [[("fulldetails", 1)], [("fulldetails", 2)]],
        "compression": [[("fulldetails", 3)], [("fulldetails", 4)]],
        "whysomuchmoney": [("whysomuchmoney", 0)],
    },
    "steal_all": {
        "func": "Generate_StealAllFiles ( Company *employer, Computer *target )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)], [("description", 3)]],
        "details": [("details", 0), "{lan}"],
        "lan": [("details", 1)],
        "fulldetails": ["{story}", ("fulldetails", 4)],
        "story": [[("fulldetails", 0)], [("fulldetails", 1)], [("fulldetails", 2)], [("fulldetails", 3)]],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "destroy_single": {
        "func": "Generate_DestroySingleFile ( Company *employer, Computer *target )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)]],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0)],
        "whysomuchmoney": [("whysomuchmoney", 0)],
    },
    "destroy_all": {
        "func": "Generate_DestroyAllFiles ( Company *employer, Computer *target )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)], [("description", 3)]],
        "details": [("details", 0), "{lan}"],
        "lan": [("details", 1)],
        "fulldetails": ["{story}", ("fulldetails", 4)],
        "story": [[("fulldetails", 0)], [("fulldetails", 1)], [("fulldetails", 2)], [("fulldetails", 3)]],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "find_financial": {
        "func": "Generate_FindData_FinancialRecord ( Company *employer, Computer *target )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)]],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0), "{story}", ("fulldetails", 4)],
        "story": [[("fulldetails", 1)], [("fulldetails", 2)], [("fulldetails", 3)]],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "change_academic": {
        "func": "Generate_ChangeData_AcademicRecord ( Company *employer )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)], [("description", 3)]],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0), "{story}", ("fulldetails", 5)],
        "story": [[("fulldetails", 1)], [("fulldetails", 2)], [("fulldetails", 3)], [("fulldetails", 4)]],
        "whysomuchmoney": [[("whysomuchmoney", 0)], [("whysomuchmoney", 1)], [("whysomuchmoney", 2)], [("whysomuchmoney", 3)]],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "change_social": {
        "func": "Generate_ChangeData_SocialSecurity ( Company *employer )",
        "description": [[("description", 0)], [("description", 1)]],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0), "{story}", ("fulldetails", 3)],
        "story": [[("fulldetails", 1)], [("fulldetails", 2)]],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "howsecure": [("howsecure", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "change_criminal": {
        "func": "Generate_ChangeData_CriminalRecord ( Company *employer )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)]],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0), "{story}", ("fulldetails", 4)],
        # inside the three stories, 'personname' is the target's name (a local of the same name)
        "story": [[("fulldetails", 1, {"personname": "person"})], [("fulldetails", 2, {"personname": "person"})],
                  [("fulldetails", 3, {"personname": "person"})]],
        "whysomuchmoney": [[("whysomuchmoney", 0)], [("whysomuchmoney", 1)]],
        "howsecure": [("howsecure", 0)],
        "whoisthetarget": [[("whoisthetarget", 0)], [("whoisthetarget", 1)], [("whoisthetarget", 2)]],
    },
    "frameuser": {
        "func": "Generate_FrameUser ( Company *employer, Person *person )",
        "description": [[("description", 0)], [("description", 1)], [("description", 2)]],
        "details": [("details", 0)],
        "fulldetails": ["{story}", ("fulldetails", 3)],
        "story": [[("fulldetails", 0)], [("fulldetails", 1)], [("fulldetails", 2)]],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "howsecure": [[("howsecure", 0)], [("howsecure", 1)]],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "traceuser": {
        "func": "Generate_TraceUser_MoneyTransfer ( Company *employer, BankComputer *source, BankComputer *target,",
        "description": [("description", 0)],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0)],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "howsecure": [("howsecure", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "payfine": {
        "func": "Generate_PayFine ( Person *person, Company *company, int amount, Date *duedate, char *reason )",
        "description": [("description", 0)],
        "fulldetails": [("fulldetails", 0)],
    },
    "tracehacker": {
        "func": "Generate_TraceHacker\t( Computer *hacked, Person *hacker )",
        "description": [("description", 0)],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0), "{account}", ("fulldetails", 2)],
        "account": [("fulldetails", 1)],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "howsecure": [("howsecure", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "changeaccount": {
        "func": "Generate_ChangeAccount ( Company *employer, Computer *source, Computer *target )",
        "description": [("description", 0)],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0)],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "howsecure": [("howsecure", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "removecomputer": {
        "func": "Generate_RemoveComputer ( Company *employer, Computer *target )",
        "description": [("description", 0)],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0)],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "whoisthetarget": [("whoisthetarget", 0)],
    },
    "removeuser": {
        "func": "Generate_RemoveUser ( Company *employer )",
        "expr": {"target -> name": "person"},
        "description": [("description", 0)],
        "details": [("details", 0)],
        "fulldetails": [("fulldetails", 0)],
        "whysomuchmoney": [("whysomuchmoney", 0)],
        "howsecure": [("howsecure", 0)],
    },
}


# ---- C++ tokenizer ---------------------------------------------------------------------------------

TOKEN_RE = re.compile(r"""
    (?P<ws>\s+) | (?P<lc>//[^\n]*) | (?P<bc>/\*.*?\*/) |
    (?P<str>"(?:\\.|[^"\\\n])*") | (?P<chr>'(?:\\.|[^'\\\n])+') |
    (?P<id>[A-Za-z_]\w*) | (?P<num>\d[\w.]*) |
    (?P<op><<|->|::|&&|\|\||==|!=|<=|>=|\+\+|--|[-+*/%<>=!&|^~?:;,.(){}\[\]#])
""", re.S | re.X)


def tokenize(text):
    out, pos, line = [], 0, 1
    while pos < len(text):
        m = TOKEN_RE.match(text, pos)
        if not m:
            raise SystemExit(f"tokenizer stuck at line {line}: {text[pos:pos+40]!r}")
        kind = m.lastgroup
        if kind not in ("ws", "lc", "bc"):
            out.append((kind, m.group(), line))
        line += m.group().count("\n")
        pos = m.end()
    return out


def unescape(lit):
    body, out, i = lit[1:-1], [], 0
    simple = {"n": "\n", "t": "\t", "r": "\r", "\\": "\\", '"': '"', "'": "'", "0": "\0", "a": "\a"}
    while i < len(body):
        c = body[i]
        if c != "\\":
            out.append(c); i += 1; continue
        n = body[i + 1]
        if n == "x":
            j = i + 2
            while j < len(body) and body[j] in "0123456789abcdefABCDEF":
                j += 1
            out.append(chr(int(body[i + 2:j], 16))); i = j
        elif n in simple:
            out.append(simple[n]); i += 2
        else:
            raise SystemExit(f"unknown escape \\{n} in {lit}")
    return "".join(out)


def function_body(toks, signature):
    sig = [t[1] for t in tokenize(signature)]
    head = ["MissionGenerator", "::"] + sig
    for i in range(len(toks)):
        if [t[1] for t in toks[i:i + len(head)]] == head:
            j = i + len(head)
            while toks[j][1] != "{":
                j += 1
            depth, k = 0, j
            while True:
                if toks[k][1] == "{": depth += 1
                elif toks[k][1] == "}":
                    depth -= 1
                    if depth == 0:
                        return toks[j + 1:k]
                k += 1
    raise SystemExit(f"generator not found: {signature}")


def statements(body):
    """Splits a body into statements (token lists), ignoring control-flow heads and braces."""
    out, cur, depth = [], [], 0
    for t in body:
        if t[1] == "(": depth += 1
        if t[1] == ")": depth -= 1
        if depth == 0 and t[1] in ("{", "}"):
            cur = []; continue
        cur.append(t)
        if depth == 0 and t[1] == ";":
            out.append(cur); cur = []
        elif depth == 0 and t[1] == ":" and len(cur) >= 2 and cur[0][1] in ("case", "default"):
            cur = []
        elif depth == 0 and t[1] == "else":
            cur = []
    return out


def strip_control(st):
    """Drops a leading if ( ... ) / case N : / switch head so that the statement itself remains."""
    while st:
        if st[0][1] in ("if", "while", "for", "switch") and len(st) > 1 and st[1][1] == "(":
            depth, k = 0, 1
            while True:
                if st[k][1] == "(": depth += 1
                if st[k][1] == ")":
                    depth -= 1
                    if depth == 0: break
                k += 1
            st = st[k + 1:]
        elif st[0][1] == "else":
            st = st[1:]
        elif st[0][1] == "case":
            k = [t[1] for t in st].index(":")
            st = st[k + 1:]
        else:
            break
    return st


def split_top(toks, sep):
    parts, cur, depth = [], [], 0
    for t in toks:
        if t[1] in "([": depth += 1
        if t[1] in ")]": depth -= 1
        if depth == 0 and t[1] == sep:
            parts.append(cur); cur = []
        else:
            cur.append(t)
    parts.append(cur)
    return parts


def value_items(toks):
    """One value: UT ( "key", "a" "b" ), a literal run, a char literal or an expression."""
    if not toks:
        return []
    if toks[0][1] == "UT" and toks[1][1] == "(" and toks[-1][1] == ")":
        args = split_top(toks[2:-1], ",")
        lits = args[1]
        if not lits or any(t[0] != "str" for t in lits):
            raise SystemExit(f"UT with a non-literal English text at line {toks[0][2]}")
        return [("text", "".join(unescape(t[1]) for t in lits), unescape(args[0][0][1]))]
    if all(t[0] == "str" for t in toks):
        return [("text", "".join(unescape(t[1]) for t in toks), None)]
    if len(toks) == 1 and toks[0][0] == "chr":
        ch = unescape(toks[0][1])
        return [] if ch == "\0" else [("text", ch, None)]
    if toks[0][1] == "(" and toks[1][1] == "char" and toks[2][1] == "*" and toks[3][1] == ")":   # (char *) "x"
        return value_items(toks[4:])
    return [("expr", expr_text(toks), None)]


def printf_items(fmt, args):
    items, ai, i = [], 0, 0
    buf = ""
    while i < len(fmt):
        if fmt[i] == "%" and i + 1 < len(fmt):
            if fmt[i + 1] == "%":
                buf += "%"; i += 2; continue
            if fmt[i + 1] in "sd":
                if buf: items.append(("text", buf, None)); buf = ""
                items.append(("expr", expr_text(args[ai]), None)); ai += 1; i += 2; continue
            raise SystemExit(f"unsupported printf conversion in {fmt!r}")
        buf += fmt[i]; i += 1
    if buf: items.append(("text", buf, None))
    return items


def expr_text(toks):
    """The C++ expression as text. UTF-8 strings phase: an RiString field read with .c_str () or .str ()
    is the same value as the old char array, so those calls are dropped."""
    expr = " ".join(t[1] for t in toks)
    for tail in (" . c_str ( )", " . str ( )"):
        if expr.endswith(tail):
            expr = expr[: -len(tail)]
    return expr


def classify(st):
    """Returns (category, items, line) for a statement that makes contract text, else None."""
    st = strip_control(st)
    if not st or st[-1][1] != ";":
        return None
    st = st[:-1]
    if not st:
        return None
    w = [t[1] for t in st]
    line = st[0][2]
    if len(w) > 2 and w[0] in ("details", "fulldetails") and w[1] == "<<":
        items = []
        for part in split_top(st[2:], "<<"):
            items += value_items(part)
        return (w[0], items, line) if items else None       # details << '\x0': only the terminator
    # UTF-8 strings phase (docs/reimagined/TEXT.md): the text buffers became std::string, so "description = ..."
    # is the same statement as UplinkStrncpy ( description, ..., size ).
    if len(w) > 2 and w[0] in ("description", "whoisthetarget", "whysomuchmoney") and w[1] == "=":
        return (w[0], value_items(st[2:]), line)
    if w[0] == "UplinkStrncpy" and len(w) > 3 and w[2] in ("description", "whoisthetarget", "whysomuchmoney"):
        args = split_top(st[2:-1], ",")
        return (w[2], value_items(args[1]), line)
    if w[0] == "UplinkSnprintf" and len(w) > 3 and w[2] in ("description", "whoisthetarget"):
        args = split_top(st[2:-1], ",")
        if len(args[2]) != 1 or args[2][0][0] != "str":
            raise SystemExit(f"printf format is not a literal at line {line}")
        return (w[2], printf_items(unescape(args[2][0][1]), args[3:]), line)
    if len(w) > 4 and w[1] == "->" and w[2] in ("SetWhySoMuchMoney", "SetHowSecure", "SetWhoIsTheTarget"):
        field = w[2][3:].lower()
        items = value_items(st[4:-1])
        if items and items[0][0] == "expr" and items[0][1] == field:
            return None                                     # SetWhoIsTheTarget ( whoisthetarget ): the buffer above
        return (field, items, line)
    return None


def generator_statements(toks, signature):
    out = {}
    for st in statements(function_body(toks, signature)):
        c = classify(st)
        if c:
            out.setdefault(c[0], []).append((c[1], c[2]))
    return out


# ---- building the JSON --------------------------------------------------------------------------

def braces(text):
    return text.replace("{", "{{").replace("}", "}}")


def render(pieces, stmts, exprs, used, kind):
    out = ""
    for p in pieces:
        if isinstance(p, str):
            out += p
            continue
        cat, idx = p[0], p[1]
        local = dict(exprs)
        if len(p) > 2:
            local.update(p[2])
        try:
            items, line = stmts[cat][idx]
        except (KeyError, IndexError):
            raise SystemExit(f"{kind}: no statement {cat}[{idx}]")
        used.add((cat, idx))
        for it in items:
            if it[0] == "text":
                out += braces(it[1])
            else:
                if it[1] not in local:
                    raise SystemExit(f"{kind}: no token for the expression '{it[1]}' (line {line}); add it to EXPR")
                out += "{" + local[it[1]] + "}"
    return out


def build(src_text):
    toks = tokenize(src_text)
    texts = {}
    for kind, spec in SPEC.items():
        stmts = generator_statements(toks, spec["func"])
        exprs = dict(EXPR)
        exprs.update(spec.get("expr", {}))
        used, entry = set(), {}
        for name, val in spec.items():
            if name in ("func", "expr"):
                continue
            if val and isinstance(val[0], list):
                entry[name] = [render(v, stmts, exprs, used, kind) for v in val]
            else:
                entry[name] = render(val, stmts, exprs, used, kind)
        left = [f"{c}[{i}] (line {stmts[c][i][1]})" for c in stmts for i in range(len(stmts[c])) if (c, i) not in used]
        if left:
            raise SystemExit(f"{kind}: text statements not used by SPEC: " + ", ".join(left))
        texts[kind] = entry
    return {
        "_comment": "Generated by tools/dev/extract-mission-texts.py from missiongenerator.cpp. Contract text of the vanilla "
                    "mission kinds; format in docs/reimagined/MODDING.md (Mission texts).",
        "format": 1,
        "texts": texts,
    }


def dump(doc):
    return json.dumps(doc, indent=2, ensure_ascii=False) + "\n"


def main():
    src = "\n".join(open(f, encoding="latin-1").read() for f in SRCS)
    if len(sys.argv) > 2 and sys.argv[1] == "--list":
        stmts = generator_statements(tokenize(src), sys.argv[2])
        for cat, lst in stmts.items():
            for i, (items, line) in enumerate(lst):
                print(f"{cat}[{i}] line {line}: " + " + ".join(repr(x[1]) if x[0] == "text" else "<" + x[1] + ">" for x in items))
        return 0
    text = dump(build(src))
    if any(ord(c) > 127 for c in text):
        print("note: non-ASCII text extracted; it is written as UTF-8 (the C++ bytes are Latin-1)")
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        cur = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        if cur != text:
            print(f"{os.path.relpath(OUT, ROOT)} is not what the C++ gives; run tools/dev/extract-mission-texts.py")
            return 1
        print("mission texts match the C++")
        return 0
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"wrote {os.path.relpath(OUT, ROOT)} ({len(SPEC)} kinds)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
