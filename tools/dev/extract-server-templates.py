#!/usr/bin/env python3
# ReImagined (phase 2, server templates): writes uplink/content/data/servertemplates/vanilla.json
# from the random-server templates in uplink/src/world/generator/worldgenerator.cpp, so every text,
# screen and number is copied from the C++ by script, never retyped.
#   tools/dev/extract-server-templates.py            print the JSON
#   tools/dev/extract-server-templates.py --write    write the data file
#   tools/dev/extract-server-templates.py --check    exit 1 if the data file differs (tools/ci/template-parity.sh)
# Screens are read statement by statement (new XScreen, ->SetSubTitle, ->AddOption, AddComputerScreen, ...).
# The procedural parts (trace speed, security by company size, random files, logs, the admin account)
# must match the exact code shapes below; if the C++ changes shape, this script stops with a message
# instead of guessing. Numbers come from the #defines (game/data/data.h and the screen headers).
import json
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SRC = os.path.join(ROOT, "uplink", "src")
CPP = os.path.join(SRC, "world", "generator", "worldgenerator.cpp")
OUT = os.path.join(ROOT, "uplink", "content", "data", "servertemplates", "vanilla.json")

HEADERS = ["game/data/data.h", "interface/remoteinterface/remoteinterface.h", "world/computer/computer.h",
           "world/computer/securitysystem.h", "world/computer/computerscreen/dialogscreen.h",
           "world/computer/computerscreen/logscreen.h", "world/computer/computerscreen/linksscreen.h"]

# kind -> (C++ function signature, owner token)
KINDS = [
    ("publicaccess", "Computer *WorldGenerator::GeneratePublicAccessServer ( char *companyname )", "company"),
    ("terminal",     "Computer *WorldGenerator::GenerateComputer ( char *companyname )", "company"),
    ("internal",     "Computer *WorldGenerator::GenerateInternalServicesMachine ( char *companyname )", "company"),
    ("mainframe",    "Computer *WorldGenerator::GenerateCentralMainframe ( char *companyname )", "company"),
    ("bank",         "Computer *WorldGenerator::GeneratePublicBankServer ( char *companyname )", "company"),
    ("fileserver",   "Computer *WorldGenerator::GenerateEmptyFileServer ( char *companyname )", "company"),
    ("personal",     "Computer *WorldGenerator::GeneratePersonalComputer ( char *personname )", "person"),
    ("voicephone",   "Computer *WorldGenerator::GenerateVoicePhoneSystem ( char *personname )", "person"),
]

# NameGenerator functions -> name pattern (namegenerator.cpp), checked against that file below.
NAMEGEN = {
    "GeneratePublicAccessServerName": "%s Public Access Server",
    "GenerateAccessTerminalName": "%s Access Terminal",
    "GenerateInternalServicesServerName": "%s Internal Services Machine",
    "GenerateCentralMainframeName": "%s Central Mainframe",
    "GenerateInternationalBankName": "%s International Bank",
    "GenerateFileServerName": "%s File Server",
    "GeneratePersonalComputerName": "%s's Personal Computer",
    "GenerateVoicePhoneSystemName": "%s's Voice Phone System",
}

GENERIC = {"SCREEN_FILESERVERSCREEN": "files", "SCREEN_RECORDSCREEN": "records", "SCREEN_SECURITYSCREEN": "security",
           "SCREEN_CONSOLESCREEN": "console", "SCREEN_COMPANYINFO": "companyinfo", "SCREEN_LOANSSCREEN": "loans",
           "SCREEN_ACCOUNTSCREEN": "accounts", "SCREEN_VOICEANALYSIS": "voiceanalysis", "SCREEN_VOICEPHONE": "voicephone",
           "SCREEN_NEWSSCREEN": "news", "SCREEN_CONTACTSCREEN": "contact"}
WIDGETS = {"WIDGET_BASIC": "basic", "WIDGET_CAPTION": "caption", "WIDGET_TEXTBOX": "textbox", "WIDGET_PASSWORDBOX": "passwordbox",
           "WIDGET_NEXTPAGE": "nextpage", "WIDGET_IMAGE": "image", "WIDGET_IMAGEBUTTON": "imagebutton",
           "WIDGET_SCRIPTBUTTON": "scriptbutton", "WIDGET_FIELDVALUE": "fieldvalue"}
TYPES = {"COMPUTER_TYPE_UNKNOWN": "unknown", "COMPUTER_TYPE_PUBLICACCESSSERVER": "publicaccess",
         "COMPUTER_TYPE_INTERNALSERVICESMACHINE": "internal", "COMPUTER_TYPE_CENTRALMAINFRAME": "mainframe",
         "COMPUTER_TYPE_PUBLICBANKSERVER": "bank", "COMPUTER_TYPE_PERSONALCOMPUTER": "personal",
         "COMPUTER_TYPE_VOICEPHONESYSTEM": "voicephone", "COMPUTER_TYPE_LAN": "lan"}

ESC = {'n': '\n', 't': '\t', '"': '"', "'": "'", '\\': '\\', 'r': '\r'}


class Fail(Exception):
    pass


def unescape(body):
    out, i = [], 0
    while i < len(body):
        c = body[i]
        if c == '\\' and i + 1 < len(body):
            if body[i + 1] not in ESC:
                raise Fail("unsupported escape in %r" % body)
            out.append(ESC[body[i + 1]])
            i += 2
            continue
        out.append(c)
        i += 1
    return ''.join(out)


def strip_comments(src):
    out, i, n = [], 0, len(src)
    while i < n:
        if src.startswith("//", i):
            j = src.find("\n", i)
            i = n if j < 0 else j
        elif src.startswith("/*", i):
            j = src.find("*/", i + 2)
            i = n if j < 0 else j + 2
            out.append(" ")
        elif src[i] in "\"'":
            q, j = src[i], i + 1
            while j < n and src[j] != q:
                j += 2 if src[j] == '\\' else 1
            out.append(src[i:j + 1])
            i = j + 1
        else:
            out.append(src[i])
            i += 1
    return ''.join(out)


def split_top(s, sep):
    parts, depth, cur, i = [], 0, [], 0
    while i < len(s):
        c = s[i]
        if c == '"':
            j = i + 1
            while s[j] != '"':
                j += 2 if s[j] == '\\' else 1
            cur.append(s[i:j + 1])
            i = j + 1
            continue
        if c in "({":
            depth += 1
        elif c in ")}":
            depth -= 1
        if c == sep and depth == 0:
            parts.append(''.join(cur))
            cur = []
        else:
            cur.append(c)
        i += 1
    if ''.join(cur).strip():
        parts.append(''.join(cur))
    return [p.strip() for p in parts]


def norm(s):
    return re.sub(r'\s+', ' ', s).strip()


def tok_norm(s):
    """norm, with one space around ( ) , outside string literals, so statement shapes are uniform."""
    parts = re.split(r'("(?:\\.|[^"\\])*")', s)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r'\s+', ' ', re.sub(r'([(),])', r' \1 ', parts[i]))
    return ''.join(parts).strip()


def load_constants():
    consts = {}
    for h in HEADERS:
        for line in open(os.path.join(SRC, h), encoding="latin-1"):
            m = re.match(r'\s*#define\s+(\w+)\s+(-?\d+(?:\.\d+)?)\b', line)
            if m:
                v = m.group(2)
                consts[m.group(1)] = float(v) if '.' in v else int(v)
    return consts


def function_body(src, signature):
    at = src.find(signature)
    if at < 0:
        raise Fail("function not found: " + signature)
    start = src.index("{", at)
    depth, i = 0, start
    while True:
        if src[i] == '{':
            depth += 1
        elif src[i] == '}':
            depth -= 1
            if depth == 0:
                return src[start + 1:i]
        i += 1


class Extract:
    def __init__(self, consts, owner):
        self.c = consts
        self.owner = owner      # "company" or "person"

    def value(self, a):
        a = a.strip()
        if a.startswith('"'):
            lits = re.findall(r'"((?:\\.|[^"\\])*)"', a)
            if norm(re.sub(r'"((?:\\.|[^"\\])*)"', '', a)):
                raise Fail("not a plain string: " + a)
            return unescape(''.join(lits))
        if re.fullmatch(r'-?\d+', a):
            return int(a)
        if a in ("companyname", "personname"):
            return "{" + self.owner + "}"
        if a == "computername":
            return "{computer}"
        if a == "ip":
            return "{ip}"
        if a in self.c:
            return self.c[a]
        if re.fullmatch(P(r'NameGenerator::GenerateComplexPassword \( \)'), a):
            return "complex"
        if re.fullmatch(P(r'NameGenerator::GeneratePassword \( \)'), a):
            return "random"
        raise Fail("cannot read argument: " + a)

    def difficulty(self, a):
        n = norm(a)
        m = re.fullmatch(P(r'\( int \) NumberGenerator::RandomNormalNumber \( (\w+) , \( float \) \( (\w+) \* HACKDIFFICULTY_VARIANCE \) \)'), n)
        if m:
            if m.group(1) != m.group(2):
                raise Fail("difficulty variance of another constant: " + n)
            return {"difficulty": self.c[m.group(1)]}
        return {"difficulty": self.value(a), "vary": False}

    def screens(self, body):
        vars_, order = {}, []
        for st in split_top(body, ';'):
            s = tok_norm(st)
            m = re.fullmatch(r'(\w+) \*(\w+) = new (\w+) \( \)', s) or re.fullmatch(r'(\w+) \* (\w+) = new (\w+) \( \)', s)
            if m and m.group(3).endswith("Screen"):
                vars_[m.group(2)] = {"_class": m.group(3)}
                continue
            m = re.fullmatch(r'comp->AddComputerScreen \( (\w+) (?:, (\d+) )?\)', s)
            if m:
                scr = vars_[m.group(1)]
                idx = int(m.group(2)) if m.group(2) else len(order)
                if idx != len(order):
                    raise Fail("screen %s added at index %d, expected %d" % (m.group(1), idx, len(order)))
                order.append(scr)
                continue
            m = re.fullmatch(r'(\w+)->(\w+) \((.*)\)', s)
            if not m or m.group(1) not in vars_:
                continue
            scr, meth, args = vars_[m.group(1)], m.group(2), split_top(m.group(3).strip(), ',')
            self.method(scr, meth, args)
        return [self.finish(s) for s in order]

    def method(self, scr, meth, args):
        cls = scr["_class"]
        v = self.value
        if meth == "SetMainTitle":
            scr["title"] = v(args[0])
        elif meth == "SetSubTitle":
            scr["subtitle"] = v(args[0])
        elif meth == "SetTextMessage":
            scr["text"] = v(args[0])
        elif meth == "SetButtonMessage":
            scr["button"] = v(args[0])
        elif meth == "SetNextPage":
            scr["next"] = v(args[0])
        elif meth == "SetScreenType" and cls == "GenericScreen":
            name = norm(args[0])
            if name not in GENERIC:
                raise Fail("unknown generic screen type " + name)
            scr["type"] = GENERIC[name]
        elif meth == "SetScreenType" and cls == "LinksScreen":
            scr["links"] = {"LINKSSCREENTYPE_LOCALLINKS": "local", "LINKSSCREENTYPE_ALLLINKS": "all",
                            "LINKSSCREENTYPE_PLAYERLINKS": "player"}[norm(args[0])]
        elif meth == "SetTARGET":
            scr["target"] = {"LOGSCREEN_TARGET_ACCESSLOGS": "access", "LOGSCREEN_TARGET_ACCOUNTLOGS": "account"}[norm(args[0])]
        elif meth == "SetDifficulty":
            scr.update(self.difficulty(args[0]))
        elif meth == "SetPassword":
            scr["password"] = v(args[0])
        elif meth == "AddOption":
            o = {"caption": v(args[0]), "tooltip": v(args[1]), "next": v(args[2]), "security": v(args[3]) if len(args) > 3 else 10}
            if len(args) > 4:
                raise Fail("AddOption with an index")
            scr.setdefault("options", []).append(o)
        elif meth == "AddSystem":
            scr.setdefault("systems", []).append({"name": v(args[0]), "page": v(args[1])})
        elif meth == "AddWidget":
            wtype = WIDGETS[norm(args[1])]
            w = {"name": v(args[0]), "type": wtype, "x": v(args[2]), "y": v(args[3]), "width": v(args[4]), "height": v(args[5]),
                 "caption": v(args[6]), "tooltip": v(args[7])}
            if len(args) == 8:              # the short AddWidget leaves data1 = data2 = 0 and no strings
                w["data1"], w["data2"] = 0, 0
            elif len(args) == 12:
                d1, d2 = v(args[8]), v(args[9])
                if wtype == "nextpage":
                    w["next"] = d1
                elif wtype == "scriptbutton":
                    w["script"] = d1
                else:
                    w["data1"] = d1
                w["data2"] = d2
                for key, a in (("string1", args[10]), ("string2", args[11])):
                    if norm(a) != "NULL":
                        w[key] = v(a)
            else:
                raise Fail("AddWidget with %d arguments" % len(args))
            scr.setdefault("widgets", []).append(w)
        elif meth == "SetReturnKeyButton":
            scr["return_key"] = v(args[0])
        elif meth == "SetEscapeKeyButton":
            scr["escape_key"] = v(args[0])
        else:
            raise Fail("unhandled %s->%s" % (cls, meth))

    def finish(self, scr):
        cls = scr.pop("_class")
        kind = {"MessageScreen": "message", "UserIDScreen": "userid", "PasswordScreen": "password", "CypherScreen": "cypher",
                "HighSecurityScreen": "highsecurity", "MenuScreen": "menu", "DialogScreen": "dialog", "LogScreen": "logs",
                "LinksScreen": "links"}.get(cls)
        if cls == "GenericScreen":
            kind = scr.pop("type")
        if not kind:
            raise Fail("unhandled screen class " + cls)
        if kind in ("userid", "password", "cypher") and "difficulty" not in scr:
            scr["difficulty"], scr["vary"] = 1, False       # the screen's constructor default
        if kind == "message" and "next" in scr and "button" not in scr:
            raise Fail("message screen with a next page and no button (the data builder would add \"OK\")")
        out = {"type": kind}
        out.update(scr)
        if out.get("title") == "{" + self.owner + "}":
            del out["title"]                                # the template's "title"
        return out


def P(pattern):
    """A regex where a space means optional whitespace."""
    return pattern.replace(" ", r"\s*")


def find(body, pattern, what):
    m = re.search(P(pattern), body)
    if not m:
        raise Fail("expected code not found (%s): %s" % (what, pattern))
    return m


def trace_speed(body, c):
    m = re.search(P(r"comp->SetTraceSpeed \( \(int\) NumberGenerator::RandomNormalNumber \( (\w+) , \(float\) \( (\w+) \* TRACESPEED_VARIANCE \) \) \) ;"), body)
    if m:
        if m.group(1) != m.group(2):
            raise Fail("trace speed variance of another constant")
        return {"normal": c[m.group(1)], "variance": c["TRACESPEED_VARIANCE"]}
    m = find(body, r"comp->SetTraceSpeed \( (\w+) \) ;", "trace speed")
    return c[m.group(1)] if m.group(1) in c else int(m.group(1))


def actions(expr):
    names = [norm(x) for x in expr.split("|")]
    out = []
    for n in names:
        if not n.startswith("COMPUTER_TRACEACTION_"):
            raise Fail("trace action " + n)
        out.append(n[len("COMPUTER_TRACEACTION_"):].lower())
    return out


SEC_RULE = (r"int (\w+)strength = \(company->size - (MINCOMPANYSIZE_\w+)\) / (\d+) ; if \( \1strength > (\d+) \) \1strength = \4 ; "
            r"if \( \1strength < (\d+) \) \1strength = \5 ; comp->security.AddSystem \( SECURITY_TYPE_(\w+) , \1strength \) ;")


def security_by_size(body, c, conditional):
    rules = []
    if conditional:
        pat = P(r"if \( company->size > (MINCOMPANYSIZE_\w+) \) \{ int (\w+)strength = \(company->size - (MINCOMPANYSIZE_\w+)\) / (\d+) ; "
                r"if \( \2strength > (\d+) \) \2strength = \5 ; if \( \2strength < (\d+) \) \2strength = \6 ; "
                r"comp->security.AddSystem \( SECURITY_TYPE_(\w+) , \2strength \) ; \}")
        for m in re.finditer(pat, body):
            if m.group(1) != m.group(3):
                raise Fail("security threshold and base differ")
            rules.append({"type": m.group(7).lower(), "size_above": c[m.group(1)], "size_minus": c[m.group(3)],
                          "divide": int(m.group(4)), "min": int(m.group(6)), "max": int(m.group(5))})
    else:
        for m in re.finditer(P(SEC_RULE), body):
            rules.append({"type": m.group(6).lower(), "size_minus": c[m.group(2)], "divide": int(m.group(3)),
                          "min": int(m.group(5)), "max": int(m.group(4))})
    if len(rules) != 3:
        raise Fail("expected three security rules, found %d" % len(rules))
    return rules


def random_files(body, c):
    m = find(body, r"comp->databank.SetSize \( \(int\) NumberGenerator::RandomNormalNumber \( (\d+) , (\d+) \) \) ; "
                   r"int numfiles = \(int\) NumberGenerator::RandomNormalNumber \( (\d+) , (\d+) \) ; "
                   r"for \( i = 0 ; i < numfiles ; \+\+i \) \{ int TYPE = NumberGenerator::RandomNumber \( 2 \) \+ 1 ; "
                   r"int size = \(int\) NumberGenerator::RandomNormalNumber \( (\d+) , (\d+) \) ; "
                   r"int encrypted = (?:\(int\) )?NumberGenerator::RandomNumber \( 2 \) ; int compressed = NumberGenerator::RandomNumber \( 2 \) ; "
                   r"char \*datatitle = NameGenerator::GenerateDataName \( companyname , TYPE \) ; Data \*data = new Data \( \) ; "
                   r"data->SetTitle \( datatitle \) ; data->SetDetails \( TYPE , size , \(encrypted \? NumberGenerator::RandomNumber \( 5 \) : 0\) , "
                   r"\(compressed \? NumberGenerator::RandomNumber \( 5 \) : 0\) \) ; comp->databank.PutData \( data \) ; \}", "random files")
    g = [int(x) for x in m.groups()]
    return {"normal": g[0], "range": g[1]}, {"count": {"normal": g[2], "range": g[3]}, "size": {"normal": g[4], "range": g[5]},
                                             "encrypted": 5, "compressed": 5}


def random_logs(body):
    m = find(body, r"int numlogs = NumberGenerator::RandomNumber \( (\d+) \) ; for \( i = 0 ; i < numlogs ; \+\+i \) \{ "
                   r"AccessLog \*al = new AccessLog \( \) ; al->SetProperties \( &\(game->GetWorld \( \)->date\) , "
                   r"WorldGenerator::GetRandomLocation \( \)->ip , \" \" \) ; al->SetData1 \( \"Accessed File\" \) ; "
                   r"comp->logbank.AddLog \(al\) ; \}", "random logs")
    return [0, int(m.group(1)) - 1]


def admin_account(body):
    m = find(body, r"Record \*record = new Record \( \) ; record->AddField \( RECORDBANK_NAME , RECORDBANK_ADMIN \) ; "
                   r"record->AddField \( RECORDBANK_PASSWORD , NameGenerator::(GeneratePassword|GenerateComplexPassword) \( \) \) ; "
                   r"record->AddField \( RECORDBANK_SECURITY , \"(\d+)\" \) ; comp->recordbank.AddRecord \( record \) ;", "admin account")
    return [{"name": "admin", "password": "random" if m.group(1) == "GeneratePassword" else "complex", "security": int(m.group(2))}]


def name_of(body, owner):
    m = find(body, r"strncpy\( computername , NameGenerator::(\w+)\( (companyname|personname) \) , MAX_COMPUTERNAME \) ;", "name")
    pattern = NAMEGEN[m.group(1)]
    ng = tok_norm(strip_comments(open(os.path.join(SRC, "world", "generator", "namegenerator.cpp"), encoding="latin-1").read()))
    want = tok_norm('UplinkSnprintf( tempname, sizeof ( tempname ), "%s"' % pattern)
    at = ng.find("char *NameGenerator::%s (" % m.group(1))
    if at < 0 or want not in ng[at:at + 300]:
        raise Fail("name pattern of %s is no longer %r" % (m.group(1), pattern))
    return pattern.replace("%s", "{" + owner + "}")


def template(kind, body, owner, c):
    t = {"id": kind}
    code = norm(strip_comments(body))
    t["name"] = name_of(code, owner)
    t["title"] = "{" + owner + "}"
    m = re.search(P(r"comp->SetTYPE \( (\w+) \) ;"), code)
    t["type"] = TYPES[m.group(1)] if m else "unknown"
    if re.search(P(r"BankComputer \*comp = new BankComputer \( \) ;"), code):
        if t["type"] != "bank":
            raise Fail("a BankComputer that is not of type bank")
    elif not re.search(P(r"(?<!Bank)Computer \*comp = new Computer \( \) ;"), code):
        raise Fail("computer class")
    if re.search(P(r"Computer \*existing = game->GetWorld \( \)->GetComputer \( computername \) ; if \( existing \) return existing ;"), code):
        t["reuse_existing"] = True
    if re.search(P(r"VLocation \*vl = GenerateLocation \( \) ;"), code):
        pass
    elif re.search(P(r"UplinkSnprintf \( ip , sizeof \( ip \) , \"\(0%d%d%d%d\)%d%d%d%d%d%d\" ,"), code):
        t["location"] = "phone"
    else:
        raise Fail("location")
    if re.search(P(r"vl->SetListed \( false \) ;"), code):
        t["listed"] = False
    if re.search(P(r"game->GetWorld \( \)->CreateCompany \( personname \) ;"), code):
        t["create_owner_company"] = True
    t["trace_speed"] = trace_speed(code, c)
    if re.search(P(r"if \( company->size > MINCOMPANYSIZE_"), code):
        t["security_by_size"] = security_by_size(code, c, True)
    elif "(company->size - MINCOMPANYSIZE_" in code:
        t["security_by_size"] = security_by_size(code, c, False)
    fixed = re.findall(P(r"comp->security.AddSystem \( SECURITY_TYPE_(\w+) , (\d+) \) ;"), code)
    if fixed:
        t["security"] = [{"type": a.lower(), "level": int(b)} for a, b in fixed]
    sized = re.findall(P(r"(?:else )?if \( company->size < (MAXCOMPANYSIZE_\w+) \) comp->SetTraceAction \( ([\w |]+) \) ;"), code)
    if sized:
        rules = [{"size_below": c[a], "action": actions(b)} for a, b in sized]
        m = find(code, r"else comp->SetTraceAction \( ([\w |]+) \) ;", "trace action else")
        rules.append({"action": actions(m.group(1))})
        t["trace_action_by_size"] = rules
    else:
        m = re.search(P(r"comp->SetTraceAction \( ([\w |]+) \) ;"), code)
        if m:                                       # left out: none (the Computer default)
            t["trace_action"] = actions(m.group(1))
    gov = P(r"if \( strcmp \( companyname , \"Government\" \) == 0 \) comp->SetIsTargetable \( ?false ?\) ;")
    if re.search(gov, code):
        t["untargetable_companies"] = ["Government"]
    if re.search(P(r"comp->SetIsTargetable \( false \) ;"), re.sub(gov, "", code)):
        t["targetable"] = False
    if re.search(P(r"comp->SetIsExternallyOpen \( false \) ;"), code):
        t["externally_open"] = False
    ex = Extract(c, owner)
    t["screens"] = ex.screens(strip_comments(body))
    if "int numfiles" in code:
        t["databank_size"], t["random_files"] = random_files(code, c)
    else:
        m = re.search(P(r"comp->databank.SetSize \( (\d+) \) ;"), code)
        if m:
            t["databank_size"] = int(m.group(1))
    if "int numlogs" in code:
        t["random_logs"] = random_logs(code)
    if "Record *record = new Record" in code:
        t["accounts"] = admin_account(code)
    return t


def dump(obj, indent=0, inlist=False):
    """Readable, stable JSON: short objects on one line, lists of objects one item per line."""
    pad = " " * indent
    one = json.dumps(obj, ensure_ascii=False)
    if len(one) + indent <= (250 if inlist else 130) or not isinstance(obj, (dict, list)):
        return one
    if isinstance(obj, list):
        return "[\n" + ",\n".join(pad + "    " + dump(x, indent + 4, isinstance(x, dict) and "screens" not in x) for x in obj) + "\n" + pad + "]"
    items = [pad + "    " + json.dumps(k) + ": " + dump(v, indent + 4) for k, v in obj.items()]
    return "{\n" + ",\n".join(items) + "\n" + pad + "}"


def build():
    src = open(CPP, encoding="latin-1").read().replace("\r\n", "\n")
    c = load_constants()
    out = []
    for kind, sig, owner in KINDS:
        body = function_body(src, sig)
        # Leave out the ReImagined hook line at the top of the function.
        body = "\n".join(l for l in body.split("\n") if "RiWorldBuildTemplate" not in l)
        out.append(template(kind, body, owner, c))
    head = ("// Phase 2: the random-server templates of the original game (WorldGenerator::GeneratePublicAccessServer and\n"
            "// friends), as data. Generated from worldgenerator.cpp by tools/dev/extract-server-templates.py: do not edit\n"
            "// by hand; mods patch entries by \"id\" (docs/reimagined/MODDING.md, \"Server templates\").\n")
    return head + "{\n    \"format\": 1,\n    \"templates\": " + dump(out, 4) + "\n}\n"


def main():
    try:
        text = build()
    except Fail as e:
        print("extract-server-templates: " + str(e))
        return 2
    if "--write" in sys.argv:
        os.makedirs(os.path.dirname(OUT), exist_ok=True)
        with open(OUT, "w", encoding="utf-8", newline="\n") as f:
            f.write(text)
        print("wrote " + os.path.relpath(OUT, ROOT))
        return 0
    if "--check" in sys.argv:
        try:
            have = open(OUT, encoding="utf-8").read()
        except OSError:
            have = ""
        if have != text:
            print("SERVER TEMPLATES: %s is not what tools/dev/extract-server-templates.py makes from worldgenerator.cpp"
                  % os.path.relpath(OUT, ROOT))
            return 1
        print("server templates: data file matches the C++")
        return 0
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
