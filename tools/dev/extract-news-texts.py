#!/usr/bin/env python3
# ReImagined (phase 2, news texts): extracts the text of the news stories NewsGenerator writes
# (computer hacked, computer destroyed, all files stolen, all files deleted, person arrested) from
# uplink/src/world/generator/newsgenerator.cpp into uplink/content/data/newstexts/vanilla.json.
#
#   tools/dev/extract-news-texts.py            # write the JSON
#   tools/dev/extract-news-texts.py --check    # exit 1 if the JSON is not what the C++ gives
#   tools/dev/extract-news-texts.py --list F   # the text statements of one function, numbered (to edit SPEC)
#
# Nothing is retyped: every piece of text comes from a string literal in the C++ (UT ( "key", "english" ),
# plain literals). Values the C++ inserts become {tokens}, named by the EXPR table below. SPEC says which
# C++ statements make up each field or part, by stream (headline, part1, ...) and number inside the
# function (see --list). Every text statement of a function must be used, so nothing is left behind.
# The C++ tokenizer is the one of tools/dev/extract-mission-texts.py.
# Format of the JSON: docs/reimagined/MODDING.md ("News texts").
import importlib.util, json, os, sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SRC = os.path.join(ROOT, "uplink/src/world/generator/newsgenerator.cpp")
OUT = os.path.join(ROOT, "uplink/content/data/newstexts/vanilla.json")

sys.dont_write_bytecode = True       # importing the mission extractor must not leave a __pycache__ in tools/dev
_spec = importlib.util.spec_from_file_location("extract_mission_texts", os.path.join(ROOT, "tools/dev/extract-mission-texts.py"))
mt = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(mt)

# C++ expression (tokens joined by one space) -> token name
EXPR = {
    "comp -> name": "computer",
    "comp -> companyname": "company",
    "al -> date . GetLongString ( )": "date",
    "totalfilesize": "filesize",
    "person -> name": "person",
    "( ( Agent * ) person ) -> handle": "handle",
    "reason": "reason",
}

STREAMS = ("headline", "part1", "part2", "part3", "part4", "part5", "part6", "details")


def L(cat, *idx):
    """A list of variants, one C++ statement each; None = the C++ writes nothing for this choice."""
    return [[] if i is None else [(cat, i)] for i in idx]


HACKED = "ComputerHacked ( Computer *comp, AccessLog *al )"
# The stories of ComputerHacked share part3 ("This occured on ...") and the line that joins the parts.
# Lists: [first hack, second, third, then the three random variants of the 4th and later].
HACKED_COMMON = {
    "details": [("details", 0, {"part1": "intro", "part2": "history", "part3": "when", "part4": "effects",
                                "part5": "action", "part6": "misc"})],
    "when": [("part3", 0)],
    "misc": [],
}

SPEC = {
    "hacked_socialsecurity": dict(HACKED_COMMON, **{
        "func": HACKED,
        "headline": L("headline", 0, 1, 2, 3, 4, 5),
        "intro":    L("part1", 0, 1, 2, 3, 4, 5),
        "history":  L("part2", 0, 1, None, 2, 3, 4),
        "effects":  L("part4", 0, 1, 2, 3, 4, 5),
        "action":   L("part5", 0, 1, 2, 3, 4, 5),
    }),
    "hacked_academic": dict(HACKED_COMMON, **{
        "func": HACKED,
        "headline": L("headline", 6, 7, 8, 9, 10, 11),
        "intro":    L("part1", 6, 7, 8, 9, 10, 11),
        "history":  L("part2", 5, None, 6, 7, 8, 9),
        "effects":  L("part4", 6, 7, 8, 9, 10, 11),
        "action":   L("part5", 6, 7, 8, 9, 10, 11),
    }),
    "hacked_criminal": dict(HACKED_COMMON, **{
        "func": HACKED,
        "headline": L("headline", 12, 13, 14, 15, 16, 17),
        "intro":    L("part1", 12, 13, 14, 15, 16, 17),
        "history":  L("part2", 10, 11, 12, 13, 14, 15),
        "effects":  L("part4", 12, 13, 14, 15, 16, 17),
        "action":   L("part5", 12, 13, 14, 15, 16, 17),
    }),
    "hacked_bank": dict(HACKED_COMMON, **{
        "func": HACKED,
        "headline": L("headline", 18, 19, 20, 21, 22, 23),
        "intro":    L("part1", 18, 19, 20, 21, 22, 23),
        "history":  L("part2", 16, None, None, 17, 18, 19),
        "effects":  L("part4", 18, 19, 20, 21, 22, 23),
        "action":   L("part5", 18, 19, 20, 21, 22, 23),
    }),
    "destroyed": {
        "func": "ComputerDestroyed ( Computer *comp, bool filesdeleted )",
        "headline": L("headline", 0, 1, 2),
        "details": [("details", 0, {"part1": "intro", "part2": "damage}{recovery", "part3": "consequences", "part4": "action"})],
        "intro": L("part1", 0, 1, 2),
        "damage": L("part2", 0, 1, 2),
        "recovery": L("part2", 3, 4),               # [all files destroyed, data salvaged]
        "consequences": L("part3", 0, 1, 2),
        "action": L("part4", 0, 1, 2),
    },
    "stolen": {                                      # lists by file type: scientific, corporate, customer, software
        "func": "AllFilesStolen ( Computer *comp , const char *filetype, int totalfilesize )",
        "headline": L("headline", 0, 1, 2, 3),
        "details": [("details", 0, {"part1": "intro", "part2": "data", "part3": "consequences"})],
        "intro": L("part1", 0, 1, 2, 3),            # by recent hacks: first, second, third, more
        "data": L("part2", 0, 1, 2, 3),
        "consequences": L("part3", 0, 1, 2, 3),
    },
    "deleted": {                                     # lists by file type: scientific, corporate, customer, software
        "func": "AllFilesDeleted ( Computer *comp, char *filetype )",
        "headline": L("headline", 0, 1, 2, 3),
        "details": [("details", 0, {"part1": "intro", "part2": "data", "part3": "consequences"})],
        "intro": L("part1", 0, 1, 2),               # by recent hacks: first, second, more
        "data": L("part2", 0, 1, 2, 3),
        "consequences": L("part3", 0, 1, 2, 3),
    },
    "arrested": {                                    # tiers: civilian, amateur, experienced, demi-god
        "func": "Arrested ( Person *person, Computer *comp, char *reason )",
        "headline": L("headline", *range(12)),     # tier * 3 + the random variant
        "details": [("details", 0, {"part1": "intro", "part2": "background", "part3": "outcome"})],
        "intro": [("part1", 0)],
        "background": L("part2", 0, 1, 2, 3),
        "outcome": L("part3", 0, 1, 2, 3, 4),       # civilian (two variants), amateur, experienced, demi-god
    },
}


def function_body(toks, signature):
    sig = [t[1] for t in mt.tokenize(signature)]
    head = ["NewsGenerator", "::"] + sig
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
    raise SystemExit(f"function not found: NewsGenerator::{signature}")


def classify(st):
    """Returns (stream, items, line) for a statement that writes story text ('x << ...;'), else None."""
    st = mt.strip_control(st)
    if not st or st[-1][1] != ";":
        return None
    st = st[:-1]
    w = [t[1] for t in st]
    if len(w) > 2 and w[0] in STREAMS and w[1] == "<<":
        items = []
        for part in mt.split_top(st[2:], "<<"):
            items += mt.value_items(part)
        return (w[0], items, st[0][2]) if items else None          # headline << '\x0': only the terminator
    return None


def function_statements(toks, signature):
    out = {}
    for st in mt.statements(function_body(toks, signature)):
        c = classify(st)
        if c:
            out.setdefault(c[0], []).append((c[1], c[2]))
    return out


def render(pieces, stmts, used, kind):
    out = ""
    for p in pieces:
        cat, idx = p[0], p[1]
        local = dict(EXPR)
        if len(p) > 2:
            local.update(p[2])
        try:
            items, line = stmts[cat][idx]
        except (KeyError, IndexError):
            raise SystemExit(f"{kind}: no statement {cat}[{idx}]")
        used.add((cat, idx))
        for it in items:
            if it[0] == "text":
                out += mt.braces(it[1])
            else:
                if it[1] not in local:
                    raise SystemExit(f"{kind}: no token for the expression '{it[1]}' (line {line}); add it to EXPR")
                out += "{" + local[it[1]] + "}"
    return out


def build(src_text):
    toks = mt.tokenize(src_text)
    texts, used_by_func, stmts_by_func = {}, {}, {}
    for kind, spec in SPEC.items():
        func = spec["func"]
        if func not in stmts_by_func:
            stmts_by_func[func] = function_statements(toks, func)
            used_by_func[func] = set()
        stmts, used = stmts_by_func[func], used_by_func[func]
        entry = {}
        for name, val in spec.items():
            if name == "func":
                continue
            if val and isinstance(val[0], list):
                entry[name] = [render(v, stmts, used, kind) for v in val]
            else:
                entry[name] = render(val, stmts, used, kind)
        texts[kind] = entry
    for func, stmts in stmts_by_func.items():
        left = [f"{c}[{i}] (line {stmts[c][i][1]})" for c in stmts for i in range(len(stmts[c])) if (c, i) not in used_by_func[func]]
        if left:
            raise SystemExit(f"{func}: text statements not used by SPEC: " + ", ".join(left))
    return {
        "_comment": "Generated by tools/dev/extract-news-texts.py from newsgenerator.cpp. Text of the news stories the "
                    "game writes (hacked, destroyed, stolen, deleted, arrested); format in docs/reimagined/MODDING.md (News texts).",
        "format": 1,
        "texts": texts,
    }


def main():
    src = open(SRC, encoding="latin-1").read()
    if len(sys.argv) > 2 and sys.argv[1] == "--list":
        stmts = function_statements(mt.tokenize(src), sys.argv[2])
        for cat, lst in stmts.items():
            for i, (items, line) in enumerate(lst):
                print(f"{cat}[{i}] line {line}: " + " + ".join(repr(x[1][:50]) if x[0] == "text" else "<" + x[1] + ">" for x in items))
        return 0
    text = mt.dump(build(src))
    if any(ord(c) > 127 for c in text):
        print("note: non-ASCII text extracted; it is written as UTF-8 (the C++ bytes are Latin-1)")
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        cur = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        if cur != text:
            print(f"{os.path.relpath(OUT, ROOT)} is not what the C++ gives; run tools/dev/extract-news-texts.py")
            return 1
        print("news texts match the C++")
        return 0
    os.makedirs(os.path.dirname(OUT), exist_ok=True)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print(f"wrote {os.path.relpath(OUT, ROOT)} ({len(SPEC)} kinds)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
