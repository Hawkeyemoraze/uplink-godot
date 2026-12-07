#!/usr/bin/env python3
# ReImagined (phase 2, random LANs): writes uplink/content/data/lantemplates/vanilla.json from
# uplink/src/world/generator/langenerator.cpp (and the size rule of WorldGenerator::GenerateLAN), so
# every text, screen, coordinate and number is copied from the C++ by script, never retyped.
#   tools/dev/extract-lan-templates.py            print the JSON
#   tools/dev/extract-lan-templates.py --write    write the data file
#   tools/dev/extract-lan-templates.py --check    exit 1 if the data file differs (tools/ci/lan-parity.sh)
# Three parts (format: docs/reimagined/MODDING.md, "Random LANs"):
#   computers  the LAN computer itself (LanGenerator::GenerateLAN: name, trace, security, files, logs, admin)
#   systems    one entry per LanGenerator::Generate<System> function: its screens and LAN system fields
#   layouts    one entry per cluster function (GenerateLAN_Level0Cluster ...) and per difficulty of
#              GenerateLANCluster: the statements translated one by one into data steps
# The C++ is read statement by statement; a statement of a shape this script does not know stops it
# with a message instead of guessing. Numbers come from the #defines (game/data/data.h).
import json
import os
import re
import sys

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SRC = os.path.join(ROOT, "uplink", "src")
CPP = os.path.join(SRC, "world", "generator", "langenerator.cpp")
WG = os.path.join(SRC, "world", "generator", "worldgenerator.cpp")
OUT = os.path.join(ROOT, "uplink", "content", "data", "lantemplates", "vanilla.json")
HEADERS = ["game/data/data.h", "world/computer/computer.h", "world/computer/lancomputer.h",
           "world/computer/computerscreen/dialogscreen.h", "world/computer/computerscreen/logscreen.h"]

# C++ function -> system id (also the "type" of the system).
SYSTEMS = [("GenerateRouter", "router"), ("GenerateHUB", "hub"), ("GenerateTerminal", "terminal"),
           ("GenerateLock", "lock"), ("GenerateAuthentication", "authentication"), ("GenerateMainServer", "mainserver"),
           ("GenerateLogServer", "logserver"), ("GenerateIsolationBridge", "isolationbridge"),
           ("GenerateSessionKeyServer", "sessionkeyserver"), ("GenerateModem", "modem"),
           ("GenerateRadioTransmitter", "radiotransmitter"), ("GenerateRadioReceiver", "radioreceiver"),
           ("GenerateFaxPrinter", "faxprinter")]
SYSFN = dict(SYSTEMS)
LANSYSTEM = {"router": "LANSYSTEM_ROUTER", "hub": "LANSYSTEM_HUB", "terminal": "LANSYSTEM_TERMINAL", "lock": "LANSYSTEM_LOCK",
             "authentication": "LANSYSTEM_AUTHENTICATION", "mainserver": "LANSYSTEM_MAINSERVER", "logserver": "LANSYSTEM_LOGSERVER",
             "isolationbridge": "LANSYSTEM_ISOLATIONBRIDGE", "sessionkeyserver": "LANSYSTEM_SESSIONKEYSERVER",
             "modem": "LANSYSTEM_MODEM", "radiotransmitter": "LANSYSTEM_RADIOTRANSMITTER",
             "radioreceiver": "LANSYSTEM_RADIORECEIVER", "faxprinter": "LANSYSTEM_FAXPRINTER"}
LAYOUTS = [("GenerateLAN_Level0Cluster", "level0"), ("GenerateLAN_Level1Cluster", "level1"),
           ("GenerateLAN_Level2Cluster", "level2"), ("GenerateLAN_Level3Cluster", "level3"),
           ("GenerateLAN_Level4Cluster", "level4")]
LAYOUTFN = dict(LAYOUTS)

GENERIC = {"SCREEN_FILESERVERSCREEN": "files", "SCREEN_CONSOLESCREEN": "console", "SCREEN_VOICEANALYSIS": "voiceanalysis",
           "SCREEN_RADIOTRANSMITTER": "radiotransmitter", "SCREEN_RECORDSCREEN": "records", "SCREEN_SECURITYSCREEN": "security"}
WIDGETS = {"WIDGET_BASIC": "basic", "WIDGET_CAPTION": "caption", "WIDGET_TEXTBOX": "textbox", "WIDGET_PASSWORDBOX": "passwordbox",
           "WIDGET_NEXTPAGE": "nextpage", "WIDGET_IMAGE": "image", "WIDGET_IMAGEBUTTON": "imagebutton",
           "WIDGET_SCRIPTBUTTON": "scriptbutton", "WIDGET_FIELDVALUE": "fieldvalue"}
PASSWORDS = {"NameGenerator::GenerateEasyPassword ( )": "easy", "NameGenerator::GeneratePassword ( )": "random",
             "NameGenerator::GenerateComplexPassword ( )": "complex"}
CLASSES = {"MessageScreen": "message", "PasswordScreen": "password", "CypherScreen": "cypher", "HighSecurityScreen": "highsecurity",
           "MenuScreen": "menu", "DialogScreen": "dialog", "LogScreen": "logs", "GenericScreen": None}
ESC = {'n': '\n', 't': '\t', '"': '"', "'": "'", '\\': '\\', 'r': '\r'}


class Fail(Exception):
    pass


# ---- reading C++ ---------------------------------------------------------------------------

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


def tok_norm(s):
    """Whitespace collapsed, one space around ( ) , [ ] outside string literals."""
    parts = re.split(r'("(?:\\.|[^"\\])*")', s)
    for i in range(0, len(parts), 2):
        parts[i] = re.sub(r'\s+', ' ', re.sub(r'([(),\[\]])', r' \1 ', parts[i]))
    return ''.join(parts).strip()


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
        if c in "({[":
            depth += 1
        elif c in ")}]":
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


def skip_string(s, i):
    j = i + 1
    while s[j] != s[i]:
        j += 2 if s[j] == '\\' else 1
    return j + 1


def match_close(s, i, open_c, close_c):
    """Index just past the bracket that closes s[i] (== open_c)."""
    depth = 0
    while i < len(s):
        c = s[i]
        if c in "\"'":
            i = skip_string(s, i)
            continue
        if c == open_c:
            depth += 1
        elif c == close_c:
            depth -= 1
            if depth == 0:
                return i + 1
        i += 1
    raise Fail("unbalanced " + open_c)


def parse_block(s):
    """Statements of a C++ block: ('stmt', text), ('if', [(cond, nodes)], else_nodes), ('switch', expr, [(label, nodes)])."""
    nodes, i = [], 0
    while True:
        while i < len(s) and s[i] in " \t\r\n;":
            i += 1
        if i >= len(s):
            return nodes
        node, i = parse_stmt(s, i)
        if node:
            nodes.append(node)


def parse_body(s, i):
    while s[i] in " \t\r\n":
        i += 1
    if s[i] == '{':
        end = match_close(s, i, '{', '}')
        return parse_block(s[i + 1:end - 1]), end
    node, i = parse_stmt(s, i)
    return [node], i


def parse_stmt(s, i):
    m = re.match(r'(if|switch)\s*\(', s[i:])
    if m:
        p = i + m.end() - 1
        q = match_close(s, p, '(', ')')
        cond = tok_norm(s[p + 1:q - 1])
        if m.group(1) == 'switch':
            while s[q] in " \t\r\n":
                q += 1
            if s[q] != '{':
                raise Fail("switch without a block")
            end = match_close(s, q, '{', '}')
            return ('switch', cond, parse_cases(s[q + 1:end - 1])), end
        branches, other = [], None
        body, j = parse_body(s, q)
        branches.append((cond, body))
        while True:
            k = j
            while k < len(s) and s[k] in " \t\r\n":
                k += 1
            mm = re.match(r'else\s+if\s*\(', s[k:])
            if mm:
                p = k + mm.end() - 1
                q = match_close(s, p, '(', ')')
                body, j = parse_body(s, q)
                branches.append((tok_norm(s[p + 1:q - 1]), body))
                continue
            mm = re.match(r'else\b', s[k:])
            if mm:
                other, j = parse_body(s, k + mm.end())
            break
        return ('if', branches, other), j
    if s[i] == '{':
        end = match_close(s, i, '{', '}')
        return ('block', parse_block(s[i + 1:end - 1])), end
    # A plain statement: up to the ';' outside brackets and strings.
    j, depth = i, 0
    while True:
        c = s[j]
        if c in "\"'":
            j = skip_string(s, j)
            continue
        if c in "([":
            depth += 1
        elif c in ")]":
            depth -= 1
        elif c == ';' and depth == 0:
            return ('stmt', tok_norm(s[i:j])), j + 1
        j += 1


def parse_cases(s):
    """switch body -> [(label, [stmt texts])]; 'break' ends a case."""
    cases = []
    for part in re.split(r'\b(case\s+[^:]+:|default\s*:)', s):
        part = part.strip()
        if not part:
            continue
        if re.match(r'(case\s+[^:]+|default\s*):$', part):
            cases.append((tok_norm(part[:-1]), []))
            continue
        if not cases:
            raise Fail("statement before the first case")
        for st in parse_block(part):
            if st == ('stmt', 'break'):
                continue
            cases[-1][1].append(st)
    return cases


def function_body(src, name):
    m = re.search(r'\b(?:int|void|Computer\s*\*)\s*LanGenerator::' + name + r'\s*\(', src)
    if not m:
        raise Fail("function not found: LanGenerator::" + name)
    start = src.index("{", m.end())
    end = match_close(src, start, '{', '}')
    return src[start + 1:end - 1]


def load_constants():
    consts = {}
    for h in HEADERS:
        for line in open(os.path.join(SRC, h), encoding="latin-1"):
            m = re.match(r'\s*#define\s+(\w+)\s+(-?\d+(?:\.\d+)?)\b', line)
            if m:
                v = m.group(2)
                consts[m.group(1)] = float(v) if '.' in v else int(v)
    return consts


def braces(t):
    """Literal braces as the {lb} / {rb} tokens of the builder."""
    return t.replace('{', '\x01').replace('}', '\x02').replace('\x01', '{lb}').replace('\x02', '{rb}')


def literal(a):
    a = a.strip()
    if not a.startswith('"'):
        raise Fail("not a string literal: " + a)
    lits = re.findall(r'"((?:\\.|[^"\\])*)"', a)
    if re.sub(r'"((?:\\.|[^"\\])*)"', '', a).strip():
        raise Fail("not a plain string: " + a)
    return unescape(''.join(lits))


def number(a, consts):
    a = a.strip()
    if re.fullmatch(r'-?\d+', a):
        return int(a)
    if a in consts:
        return consts[a]
    raise Fail("not a number: " + a)


def fnum(a):
    """A C++ float literal (0.5f, 1.0, 0) as a JSON number."""
    a = a.strip()
    m = re.fullmatch(r'(-?\d+(?:\.\d+)?)f?', a)
    if not m:
        raise Fail("not a float literal: " + a)
    v = float(m.group(1))
    return int(v) if v == int(v) else v


def stmts(nodes):
    for n in nodes:
        if n[0] != 'stmt':
            raise Fail("unexpected %s here" % n[0])
        yield n[1]


# ---- systems --------------------------------------------------------------------------------

IGNORE_SYSTEM = [r'UplinkAssert \( \w+ \)', r'UplinkAssert \( cluster->systems\.ValidIndex \( systemIndex \) \)',
                 r'return systemIndex', r'UplinkAssert \( lock \)']

# GenerateModem: the dial-up location. Only these statements (and the ip format) are accepted.
MODEM_LOCATION = [
    r'char computername \[ SIZE_COMPUTER_NAME \]',
    r'UplinkSnprintf \( computername , sizeof \( computername \) , "%s LAN Dial Up access" , comp->companyname\.c_str \( \) \)',
    r'int mapx , mapy', r'WorldGenerator::GenerateValidMapPos \( mapx , mapy \)', r'char ip \[ SIZE_VLOCATION_IP \]',
    r'VLocationSpecial \*vl = new VLocationSpecial \( \)', r'vl->SetPLocation \( mapx , mapy \)', r'vl->SetIP \( ip \)',
    r'game->GetWorld \( \) ->CreateVLocation \( vl \)', r'vl->SetListed \( false \)', r'vl->SetComputer \( comp->name \)',
    r'if \( phoneNum \) UplinkStrncpy \( phoneNum , ip , phoneNumsize \)', r'char textMsg \[ 512 \]',
    r'vl->SetSecuritySystemIndex \( systemIndex \)']


def extract_system(src, fn, sid, consts):
    body = parse_block(strip_comments(function_body(src, fn)))
    screens, order, index_of, out = {}, [], {}, {"id": sid, "type": sid}
    texts = {}

    def page(var):
        if var not in index_of:
            raise Fail("%s: %s is not a screen index" % (fn, var))
        return index_of[var]

    nexts = []      # (screen var, field, index var), resolved at the end (some refer to later screens)
    for node in body:
        if node[0] == 'if' and len(node[1]) == 1 and re.fullmatch(r'phoneNum && phoneNum \[ 0 \] == \'0\'', node[1][0][0]):
            # if ( phoneNum && phoneNum[0] == '0' ) copy it; else a random number.
            (_, keep), other = node[1][0], node[2]
            if [s for s in stmts(keep)] != ['UplinkStrncpy ( ip , phoneNum , sizeof ( ip ) )']:
                raise Fail("modem: unexpected code for a given phone number")
            other = list(stmts(other))
            m = re.fullmatch(r'UplinkSnprintf \( ip , sizeof \( ip \) , ("[^"]*") , (.*) \)', other[0]) if len(other) == 1 else None
            if not m:
                raise Fail("modem: unexpected code for a random phone number")
            fmt, args = literal(m.group(1)), split_top(m.group(2), ',')
            if any(a != 'NumberGenerator::RandomNumber ( 10 )' for a in args) or fmt.count('%d') != len(args) or '%' in fmt.replace('%d', ''):
                raise Fail("modem: the phone number is not made of RandomNumber ( 10 ) digits")
            out.setdefault("dialup", {})["number"] = fmt.replace('%d', '#')
            continue
        if (node[0] == 'if' and sid == "modem" and len(node[1]) == 1 and node[1][0][0] == "phoneNum" and not node[2]
                and list(stmts(node[1][0][1])) == ["UplinkStrncpy ( phoneNum , ip , phoneNumsize )"]):
            continue                                    # the number goes back to the caller ({<id>.phone} in layouts)
        if node[0] == 'if':
            # The password by security: if ( security == 1 ) ...; else if ( security == 2 ) ...; else ...;
            spec, var = {"by_security": {}}, None
            for cond, then in node[1]:
                m = re.fullmatch(r'security == (\d+)', cond)
                st = list(stmts(then))
                mm = re.fullmatch(r'(\w+)->SetPassword \( (.*) \)', st[0]) if len(st) == 1 and m else None
                if not mm or mm.group(2) not in PASSWORDS:
                    raise Fail("%s: unexpected if ( %s )" % (fn, cond))
                var = mm.group(1)
                spec["by_security"][m.group(1)] = PASSWORDS[mm.group(2)]
            st = list(stmts(node[2] or []))
            mm = re.fullmatch(r'(\w+)->SetPassword \( (.*) \)', st[0]) if len(st) == 1 else None
            if not mm or mm.group(1) != var or mm.group(2) not in PASSWORDS:
                raise Fail("%s: the password chain has no plain else" % fn)
            spec["other"] = PASSWORDS[mm.group(2)]
            screens[var]["password"] = spec
            continue
        if node[0] != 'stmt':
            raise Fail("%s: unexpected %s" % (fn, node[0]))
        s = node[1]
        if any(re.fullmatch(p, s) for p in IGNORE_SYSTEM):
            continue
        if sid == "modem" and any(re.fullmatch(p, s) for p in MODEM_LOCATION):
            continue
        m = re.fullmatch(r'(\w+Screen) \*(\w+) = new (\w+) \( \)', s)
        if m and m.group(1) == m.group(3):
            if m.group(1) not in CLASSES:
                raise Fail("%s: screen class %s" % (fn, m.group(1)))
            screens[m.group(2)] = {"_class": m.group(1)}
            continue
        m = re.fullmatch(r'int (\w+) = comp->AddComputerScreen \( (\w+) \)', s)
        if m:
            index_of[m.group(1)] = len(order)
            order.append(m.group(2))
            continue
        m = re.fullmatch(r'UplinkSnprintf \( textMsg , sizeof \( textMsg \) , (".*") , ip \)', s)
        if m and sid == "modem":
            t = literal(m.group(1))
            if t.count('%s') != 1 or '%' in t.replace('%s', ''):
                raise Fail("modem: text format")
            texts["textMsg"] = braces(t).replace('%s', '{phone}')
            continue
        m = re.fullmatch(r'vl->SetScreenIndex \( (\w+) \)', s)
        if m and sid == "modem":
            nexts.append((None, "dialup.screen", m.group(1)))
            continue
        m = re.fullmatch(r'int systemIndex = cluster->AddLanSystem \( (\w+) , x , y , security , (\w+)(?: , (\w+))? \)', s)
        if m:
            if m.group(1) != LANSYSTEM[sid]:
                raise Fail("%s: adds a %s" % (fn, m.group(1)))
            nexts.append((None, "entry", m.group(2)))
            if m.group(3):
                nexts.append((None, "data_screen", m.group(3)))
            continue
        m = re.fullmatch(r'LanComputerSystem \*(\w+) = cluster->systems\.GetData \( systemIndex \)', s)
        if m:
            continue
        m = re.fullmatch(r'lock->data1 = (-?\d+)', s)
        if m and sid == "lock":
            out["data"] = [int(m.group(1))]
            continue
        m = re.fullmatch(r'(\w+)->(\w+) \( (.*) \)', s)
        if m and m.group(1) in screens:
            screen_method(fn, screens[m.group(1)], m.group(1), m.group(2), split_top(m.group(3), ','), consts, texts, nexts)
            continue
        raise Fail("%s: unrecognised statement: %s" % (fn, s))

    for var, field, ivar in nexts:
        idx = page(ivar)
        if var is None:
            if field == "dialup.screen":
                out.setdefault("dialup", {})["screen"] = idx
            else:
                out[field] = idx
        elif isinstance(field, tuple):
            field[0][field[1]] = idx
        else:
            screens[var][field] = idx
    out["screens"] = [finish_screen(fn, screens[v]) for v in order]
    if "entry" not in out:
        raise Fail(fn + ": no AddLanSystem")
    if sid == "modem" and set(out.get("dialup", {})) != {"number", "screen"}:
        raise Fail("modem: dial-up number or screen not found")
    keyorder = ["id", "type", "dialup", "screens", "entry", "data_screen", "data"]
    return {k: out[k] for k in keyorder if k in out}


def screen_method(fn, scr, var, meth, args, consts, texts, nexts):
    cls = scr["_class"]
    if meth == "SetMainTitle":
        if args == ["comp->companyname"]:
            return                                  # the default title
        scr["title"] = literal(args[0])
    elif meth == "SetSubTitle":
        scr["subtitle"] = literal(args[0])
    elif meth == "SetTextMessage":
        scr["text"] = texts[args[0]] if args[0] in texts else literal(args[0])
    elif meth == "SetButtonMessage":
        scr["button"] = literal(args[0])
    elif meth == "SetNextPage":
        nexts.append((var, "next", args[0]))
    elif meth == "SetDifficulty":
        scr["difficulty"], scr["vary"] = number(args[0], consts), False
    elif meth == "SetScreenType" and cls == "GenericScreen":
        if args[0] not in GENERIC:
            raise Fail("%s: generic screen type %s" % (fn, args[0]))
        scr["_type"] = GENERIC[args[0]]
    elif meth == "SetTARGET" and cls == "LogScreen":
        scr["target"] = {"LOGSCREEN_TARGET_ACCESSLOGS": "access", "LOGSCREEN_TARGET_ACCOUNTLOGS": "account"}[args[0]]
    elif meth == "AddSystem" and cls == "HighSecurityScreen":
        item = {"name": literal(args[0])}
        scr.setdefault("systems", []).append(item)
        nexts.append((var, (item, "page"), args[1]))
    elif meth == "AddOption" and cls == "MenuScreen":
        item = {"caption": literal(args[0]), "tooltip": literal(args[1])}
        scr.setdefault("options", []).append(item)
        nexts.append((var, (item, "next"), args[2]))
        item["security"] = number(args[3], consts)
    elif meth == "AddWidget" and cls == "DialogScreen":
        if args[1] not in WIDGETS:
            raise Fail("%s: widget type %s" % (fn, args[1]))
        w = {"name": literal(args[0]), "type": WIDGETS[args[1]], "x": number(args[2], consts), "y": number(args[3], consts),
             "width": number(args[4], consts), "height": number(args[5], consts), "caption": literal(args[6]),
             "tooltip": literal(args[7])}
        if len(args) == 8:
            w["data1"], w["data2"] = 0, 0            # DialogScreenWidget's constructor defaults
        elif len(args) == 12 and args[10] == "NULL" and args[11] == "NULL":
            if w["type"] != "scriptbutton":
                raise Fail("%s: data on a %s widget" % (fn, w["type"]))
            w["script"] = number(args[8], consts)
            if re.fullmatch(r'-?\d+', args[9]):
                w["data2"] = int(args[9])
                if w["data2"] == -1:
                    del w["data2"]                  # the builder's default
            else:
                nexts.append((var, (w, "next"), args[9]))
        else:
            raise Fail("%s: AddWidget with %d arguments" % (fn, len(args)))
        scr.setdefault("widgets", []).append(w)
    else:
        raise Fail("%s: %s->%s" % (fn, cls, meth))


def finish_screen(fn, scr):
    scr = dict(scr)
    cls = scr.pop("_class")
    kind = CLASSES[cls] or scr.pop("_type", None)
    if not kind:
        raise Fail("%s: generic screen without a type" % fn)
    if kind == "message" and "next" in scr and "button" not in scr:
        raise Fail("%s: message screen with a next page and no button (the builder would add \"OK\")" % fn)
    if kind == "password" and "password" not in scr:
        raise Fail("%s: password screen without a password" % fn)
    if kind in ("password", "cypher") and "difficulty" not in scr:
        scr["difficulty"], scr["vary"] = 1, False
    out = {"type": kind}
    for k in ["title", "subtitle", "text", "button", "password", "difficulty", "vary", "target", "systems", "options", "widgets", "next"]:
        if k in scr:
            out[k] = scr.pop(k)
    if scr:
        raise Fail("%s: left over %s" % (fn, scr))
    if "\n" in out.get("text", ""):
        out["text"] = out["text"].split("\n")       # an array of lines, joined with newlines by the builder
    return out


# ---- layouts -------------------------------------------------------------------------------

class Layout:
    """Translates one cluster function (statement by statement) into steps."""

    def __init__(self, fn, consts):
        self.fn, self.c = fn, consts
        self.ptr = {}           # LanComputerSystem *name -> reference (or a pick)
        self.phone = {}         # phone buffer -> modem id
        self.texts = {}         # text buffer -> text
        self.groups = {}        # LanCluster *name -> group step (open)
        self.cx = None
        self.ptrcl = {}         # LanComputerSystem *name -> the cluster variable it was taken from

    def fail(self, msg):
        raise Fail("%s: %s" % (self.fn, msg))

    def ref(self, a):
        a = a.strip()
        if re.fullmatch(r'-?\d+', a):
            return int(a)
        m = re.fullmatch(r'(\w+)->(input|output)', a)
        if m and (m.group(1) == "cluster" or m.group(1) in self.groups):
            return m.group(2)
        m = re.fullmatch(r'(\w+)Index', a)
        if m:
            return m.group(1)
        if re.fullmatch(r'(input|output)\d+', a):
            return a
        self.fail("cannot read system reference " + a)

    def expr(self, a):
        a = a.strip()
        if re.fullmatch(r'-?\d+', a):
            return int(a)

        def ptr(m):
            if m.group(1) not in self.ptr or not isinstance(self.ptr[m.group(1)], str):
                self.fail("unknown system pointer " + m.group(1))
            return self.ptr[m.group(1)] + "." + m.group(2)
        e = re.sub(r'\b(\w+) ?-> ?(x|y)\b', ptr, a)
        if not re.fullmatch(r'[\w. +\-*/()]+', e):
            self.fail("expression " + a)
        return re.sub(r'\s+', ' ', re.sub(r'\( ', '(', re.sub(r' \)', ')', e))).strip()

    def cluster_of(self, name):
        if name == "cluster":
            return None
        if name in self.groups:
            return name
        self.fail("unknown cluster " + name)

    def steps(self, nodes, target):
        """Translates nodes into 'target' (a list); returns the pick count drawn ('int type = ...') if any."""
        pick, variants, i = None, {}, 0
        nodes = list(nodes)
        while i < len(nodes):
            node = nodes[i]
            i += 1
            if node[0] == 'if' and pick and all(re.fullmatch(r'type == \d+( \|\| type == \d+)*', c) for c, _ in node[1]):
                if node[2]:
                    self.fail("else branch on the layout type")
                for cond, body in node[1]:
                    vals = [int(v) for v in re.findall(r'\d+', cond)]
                    for v in vals:
                        if v in variants:
                            self.fail("type %d twice" % v)
                        variants[v] = (id(body), body)
                continue
            if node[0] == 'if':
                self.fail("unexpected if ( %s )" % node[1][0][0])
            if node[0] == 'switch':
                self.switch(node, target)
                continue
            if node[0] != 'stmt':
                self.fail("unexpected " + node[0])
            s = node[1]
            m = re.fullmatch(r'int type = NumberGenerator::RandomNumber \( (\d+) \) \+ 1', s)
            if m:
                if pick:
                    self.fail("two layout type picks")
                pick = int(m.group(1))
                target.append("PICK")
                continue
            self.statement(s, target, nodes, i)
        if pick:
            if sorted(variants) != list(range(1, pick + 1)):
                self.fail("layout types %s do not cover 1..%d" % (sorted(variants), pick))
            out, last = [], None
            for v in range(1, pick + 1):
                key, body = variants[v]
                if key == last:
                    out[-1]["weight"] = out[-1].get("weight", 1) + 1
                    continue
                sub = Layout(self.fn, self.c)
                sub.ptr, sub.phone, sub.texts = dict(self.ptr), dict(self.phone), dict(self.texts)
                steps = []
                sub.steps(body, steps)
                out.append({"steps": steps})
                last = key
            # The pick goes where the first "if ( type == ...)" was, after any lets that follow the draw
            # (they draw nothing), so the variants can use them.
            at = target.index("PICK")
            moved = target[at + 1:]
            if any(not ("let" in st or "centre" in st) for st in moved):
                self.fail("statements that draw between the type pick and its branches")
            del target[at:]
            target.extend(moved)
            target.append({"pick": [dict({"weight": v["weight"]} if "weight" in v else {}, **{"steps": v["steps"]}) for v in out]})
        return pick

    def switch(self, node, target):
        _, expr, cases = node
        m = re.fullmatch(r'NumberGenerator::RandomNumber \( (\d+) \)', expr)
        if not m:
            self.fail("switch ( %s )" % expr)
        n = int(m.group(1))
        labels = [c for c, _ in cases if c != "default"]
        if labels != ["case %d" % k for k in range(n)]:
            self.fail("switch cases %s" % labels)
        kinds, refs = set(), []
        for label, body in cases:
            if label == "default":
                continue
            st = [x for x in stmts(body) if not x.startswith("UplinkAssert")]
            m1 = re.fullmatch(r'cluster->SetOutput \( (\w+) \)', st[0]) if len(st) == 1 else None
            m2 = re.fullmatch(r'(\w+) = cluster->systems\.GetData \( (\w+) \)', st[0]) if len(st) == 1 else None
            if m1:
                kinds.add(("output",))
                refs.append(self.ref(m1.group(1)))
            elif m2:
                kinds.add(("ptr", m2.group(1)))
                refs.append(self.ref(m2.group(2)))
            else:
                self.fail("switch case " + label)
        if len(kinds) != 1:
            self.fail("mixed switch cases")
        kind = kinds.pop()
        if kind[0] == "output":
            target.append({"output": {"pick": refs}})
        else:
            if self.ptr.get(kind[1]) is not None:
                self.fail("pointer %s picked twice" % kind[1])
            self.ptr[kind[1]] = {"pick": refs}

    def into(self, cl, target):
        """The step list for cluster variable 'cl' (a group's own list, or the target)."""
        g = self.cluster_of(cl)
        return target if g is None else self.groups[g]["group"]

    def statement(self, s, target, nodes, i):
        if re.fullmatch(r'UplinkAssert \( .* \)', s) or s.startswith("char ") or re.fullmatch(r"LList ?< ?int ?> usedRadioFrenquencies", s):
            return
        if re.fullmatch(r'UplinkStrncpy \( (\w+) , "UnInitialised" , sizeof \( \1 \) \)', s):
            return
        m = re.fullmatch(r'LanComputerSystem \*(\w+) = NULL', s)
        if m:
            self.ptr[m.group(1)] = None
            return
        m = re.fullmatch(r'cluster->centre(X|Y) = (.*)', s)
        if m:
            if m.group(1) == "X":
                self.cx = self.expr(m.group(2))
            else:
                if self.cx is None:
                    self.fail("centreY before centreX")
                target.append({"centre": [self.cx, self.expr(m.group(2))]})
                self.cx = None
            return
        m = re.fullmatch(r'int (\w+) = (\w+) \( comp , (\w+) , (.*) \)', s)
        if m and m.group(2) in SYSFN:
            args = split_top(m.group(4), ',')
            sid = SYSFN[m.group(2)]
            name = m.group(1)
            if not name.endswith("Index"):
                self.fail("system index variable " + name)
            step = {"system": sid, "id": name[:-5], "x": self.expr(args[0]), "y": self.expr(args[1]), "security": number(args[2], self.c)}
            if len(args) == 5 and sid == "modem" and args[4] == "sizeof ( %s )" % args[3]:
                self.phone[args[3]] = name[:-5]
            elif len(args) != 3:
                self.fail("arguments of " + m.group(2))
            self.into(m.group(3), target).append(step)
            return
        m = re.fullmatch(r'(GenerateLAN_Level\dCluster) \( comp , (\w+) , &?usedRadioFrenquencies(?: , (.*))? \)', s)
        if m:
            step = {"cluster": LAYOUTFN[m.group(1)]}
            if m.group(3):
                at = [self.expr(a) for a in split_top(m.group(3), ',')]
                if len(at) != 4:
                    self.fail("cluster box")
                step["at"] = at
            self.into(m.group(2), target).append(step)
            return
        m = re.fullmatch(r'int (\w+) = (\w+)->(input|output)', s)
        if m:
            g = self.cluster_of(m.group(2))
            if g is None:
                last = target[-1] if target and isinstance(target[-1], dict) else {}
                if "capture" in last and len(last) == 1:
                    last["capture"][m.group(1)] = m.group(3)
                else:
                    target.append({"capture": {m.group(1): m.group(3)}})
            else:
                if not self.groups[g].get("_merged"):
                    self.fail("captured from %s before its merge" % g)
                self.groups[g].setdefault("capture", {})[m.group(1)] = m.group(3)
            return
        m = re.fullmatch(r'(\w+)->AddLanLink \( (.*) \)', s)
        if m:
            a = split_top(m.group(2), ',')
            if len(a) != 7:
                self.fail("AddLanLink arguments")
            link = [self.ref(a[0]), fnum(a[1]), fnum(a[2]), self.ref(a[3]), fnum(a[4]), fnum(a[5]), number(a[6], self.c)]
            self.into(m.group(1), target).append({"link": link})
            return
        m = re.fullmatch(r'(\w+)->Set(Input|Output) \( (\w+(?:->\w+)?) \)', s)
        if m:
            self.into(m.group(1), target).append({m.group(2).lower(): self.ref(m.group(3))})
            return
        m = re.fullmatch(r'LanCluster \*(\w+) = new LanCluster \( \)', s)
        if m:
            if m.group(1) == "cluster":
                return                                  # GenerateLANCluster's own
            step = {"group": []}
            self.groups[m.group(1)] = step
            target.append(step)
            return
        m = re.fullmatch(r'(\w+)->Rotate \( (\w+) \)', s)
        if m and m.group(1) in self.groups:
            self.groups[m.group(1)]["rotate"] = number(m.group(2), self.c)
            return
        m = re.fullmatch(r'int rotateBy = NumberGenerator::RandomNumber \( (\d+) \)', s)
        if m:
            nxt = nodes[i] if i < len(nodes) else None
            if nxt != ('stmt', 'cluster->Rotate ( rotateBy )'):
                self.fail("rotateBy not used by the next statement")
            target.append({"rotate": {"random": int(m.group(1))}})
            nodes.pop(i)
            return
        m = re.fullmatch(r'(\w+)->Merge \( cluster , comp \)', s)
        if m and m.group(1) in self.groups:
            self.groups[m.group(1)]["_merged"] = True
            return
        if s in ("cluster->Merge ( comp )", "delete cluster"):
            return                                      # GenerateLANCluster: merged into the computer by the builder
        m = re.fullmatch(r'delete (\w+)', s)
        if m and m.group(1) in self.groups:
            g = self.groups.pop(m.group(1))
            if not g.pop("_merged", False):
                self.fail("group %s deleted without a merge" % m.group(1))
            ordered = {"group": g["group"]}
            if "rotate" in g:
                ordered["rotate"] = g["rotate"]
            if "capture" in g:
                ordered["capture"] = g["capture"]
            g.clear()
            g.update(ordered)
            return
        m = re.fullmatch(r'LanComputerSystem \*(\w+) = (\w+)->systems\.GetData \( (\w+(?:->\w+)?) \)', s)
        if m:
            self.cluster_of(m.group(2))
            self.ptr[m.group(1)] = self.ref(m.group(3))
            self.ptrcl[m.group(1)] = m.group(2)
            return
        m = re.fullmatch(r'(\w+)->data1 = LanGenerator::GetRadioFrequency \( usedRadioFrenquencies \)', s)
        if m:
            nxt = nodes[i] if i < len(nodes) else None
            mm = re.fullmatch(r'(\w+)->data2 = NumberGenerator::RandomNumber \( (\d+) \)', nxt[1]) if nxt and nxt[0] == 'stmt' else None
            if not mm or mm.group(1) != m.group(1):
                self.fail("radio frequency without its fraction")
            nodes.pop(i)
            self.radio(m.group(1), int(mm.group(2)), self.ptarget(m.group(1), target))
            return
        m = re.fullmatch(r'(\w+)->(data[123]) = (\w+)', s)
        if m and m.group(1) in self.ptr:
            self.ptarget(m.group(1), target).append({"set": self.pref(m.group(1)), m.group(2): self.ref(m.group(3))})
            return
        m = re.fullmatch(r'(\w+)->validSubnets\.PutData \( (\w+) \)', s)
        if m and m.group(1) in self.ptr:
            r = self.ref(m.group(2))
            target = self.ptarget(m.group(1), target)
            last = target[-1] if target and isinstance(target[-1], dict) else {}
            if last.get("subnets") == self.pref(m.group(1)):
                last["add"].append(r)
            else:
                target.append({"subnets": self.pref(m.group(1)), "add": [r]})
            return
        m = re.fullmatch(r'UplinkSnprintf \( (\w+) , sizeof \( \1 \) , ((?:"(?:\\.|[^"\\])*" ?)+)(?: , (.*))? \)', s)
        if m:
            fmt = literal(m.group(2))
            args = split_top(m.group(3) or "", ',')
            self.texts[m.group(1)] = self.format(fmt, args)
            return
        m = re.fullmatch(r'HideData \( comp , (\w+) , (\w+) \)', s)
        if m:
            if m.group(2) not in self.texts:
                self.fail("hidden text %s not made" % m.group(2))
            text = self.texts[m.group(2)]
            self.ptarget(m.group(1), target).append({"hide": self.pref(m.group(1)), "text": text.split("\n") if "\n" in text else text})
            return
        m = re.fullmatch(r'int (\w+) = ([\w +\-*/()]+)', s)
        if m and not m.group(1).endswith("Index"):
            last = target[-1] if target and isinstance(target[-1], dict) else {}
            if "let" in last:
                last["let"][m.group(1)] = self.expr(m.group(2))
            else:
                target.append({"let": {m.group(1): self.expr(m.group(2))}})
            return
        self.fail("unrecognised statement: " + s)

    def ptarget(self, p, target):
        """Where a statement on system pointer p goes: the open group it was taken from, or the target."""
        cl = self.ptrcl.get(p, "cluster")
        return self.groups[cl]["group"] if cl in self.groups else target

    def pref(self, p):
        if p not in self.ptr or self.ptr[p] is None:
            self.fail("unknown system pointer " + p)
        return self.ptr[p]

    def radio(self, p, fraction, target):
        target.append({"radio": self.pref(p), "range": [self.c["RADIOTRANSMITTER_MINRANGE"], self.c["RADIOTRANSMITTER_MAXRANGE"]],
                       "fraction": fraction})

    def format(self, fmt, args):
        out, k, i = [], 0, 0
        fmt = fmt.replace('{', '\x01').replace('}', '\x02')
        while i < len(fmt):
            if fmt[i] == '%':
                spec = fmt[i + 1]
                if spec not in "ds" or k >= len(args):
                    self.fail("format " + fmt)
                a = args[k]
                k += 1
                m = re.fullmatch(r'(\w+)->(data[123])', a)
                if spec == 'd' and m:
                    out.append("{%s.%s}" % (self.pref(m.group(1)), m.group(2)))
                elif spec == 's' and a in self.phone:
                    out.append("{%s.phone}" % self.phone[a])
                else:
                    self.fail("format argument " + a)
                i += 2
                continue
            out.append(fmt[i])
            i += 1
        if k != len(args):
            self.fail("unused format arguments")
        return ''.join(out).replace('\x01', '{lb}').replace('\x02', '{rb}')


def extract_layout(src, fn, consts):
    lay = Layout(fn, consts)
    steps = []
    lay.steps(parse_block(strip_comments(function_body(src, fn))), steps)
    if lay.groups:
        lay.fail("group not closed")
    return steps


def extract_difficulties(src, consts):
    """GenerateLANCluster: switch ( difficulty ) picks the cluster; the rest is shared, with
    if ( difficulty == ... ) blocks for some."""
    fn = "GenerateLANCluster"
    body = parse_block(strip_comments(function_body(src, fn)))
    roots, tail = {}, []
    for node in body:
        if node[0] == 'switch' and node[1] == 'difficulty':
            for label, nodes in node[2]:
                m = re.fullmatch(r'case (\d+)', label)
                if not m:
                    raise Fail(fn + ": switch label " + label)
                roots[int(m.group(1))] = nodes
        else:
            tail.append(node)
    out = []
    for d in sorted(roots):
        lay = Layout(fn, consts)
        steps = []
        lay.steps(roots[d], steps)
        rest = []
        for node in tail:
            if node[0] == 'if':
                if len(node[1]) != 1 or node[2]:
                    raise Fail(fn + ": difficulty if with else")
                vals = re.findall(r'difficulty == (\d+)', node[1][0][0])
                if not vals or tok_norm(" || ".join("difficulty == %s" % v for v in vals)) != node[1][0][0]:
                    raise Fail(fn + ": if ( %s )" % node[1][0][0])
                if str(d) in vals:
                    rest.extend(node[1][0][1])
            else:
                rest.append(node)
        lay.steps(rest, steps)
        out.append({"id": "difficulty%d" % d, "steps": steps})
    return out


# ---- the LAN computer -----------------------------------------------------------------------

def P(pattern):
    return pattern.replace(" ", r"\s*")


def extract_computer(src, wg, consts):
    body = re.sub(r'\s+', ' ', strip_comments(function_body(src, "GenerateLAN")))

    def find(pattern, what):
        m = re.search(P(pattern), body)
        if not m:
            raise Fail("GenerateLAN: expected code not found (%s)" % what)
        return m
    find(r"strncpy\( computername, NameGenerator::GenerateLANName\( companyname \), MAX_COMPUTERNAME \);", "name")
    find(r"VLocation \*vl = WorldGenerator::GenerateLocation \(\); vl->SetListed \( false \);", "location")
    find(r"comp->SetTYPE \( COMPUTER_TYPE_LAN \);", "type")
    speed = find(r"comp->SetTraceSpeed \( (\w+) \);", "trace speed").group(1)
    action = find(r"comp->SetTraceAction \( ([\w |]+) \);", "trace action").group(1)
    security = [{"type": t.lower(), "level": int(l)} for t, l in re.findall(P(r"comp->security\.AddSystem \( SECURITY_TYPE_(\w+) , (\d+) \);"), body)]
    find(r"GenerateLANCluster \( comp, difficulty \);", "cluster")
    files = find(r"comp->databank\.SetSize \( \(int\) NumberGenerator::RandomNormalNumber \( (\d+), (\d+) \) \); "
                 r"int numfiles = \(int\) NumberGenerator::RandomNormalNumber \( (\d+), (\d+) \); int i; "
                 r"for \( i = 0; i < numfiles; \+\+i \) \{ int TYPE = NumberGenerator::RandomNumber \( 2 \) \+ 1; "
                 r"int size = \(int\) NumberGenerator::RandomNormalNumber \( (\d+), (\d+) \); "
                 r"int encrypted = NumberGenerator::RandomNumber \( 2 \); int compressed = NumberGenerator::RandomNumber \( 2 \); "
                 r"char \*datatitle = NameGenerator::GenerateDataName \( companyname, TYPE \); "
                 r"Data \*data = new Data \(\); data->SetTitle \( datatitle \); "
                 r"data->SetDetails \( TYPE, size, \(encrypted \? NumberGenerator::RandomNumber \( (\d+) \) : 0\), "
                 r"\(compressed \? NumberGenerator::RandomNumber \( (\d+) \) : 0\) \); comp->databank\.PutData \( data \); \}", "files")
    logs = find(r"int numlogs = NumberGenerator::RandomNumber \( (\d+) \); for \( i = 0; i < numlogs; \+\+i \) \{ "
                r"AccessLog \*al = new AccessLog \(\); al->SetProperties \( &\(game->GetWorld \(\)->date\), "
                r"WorldGenerator::GetRandomLocation \(\)->ip, \" \" \); al->SetData1 \( \"Accessed File\" \); comp->logbank\.AddLog \(al\); \}", "logs")
    admin = find(r"record->AddField \( RECORDBANK_NAME, RECORDBANK_ADMIN \); "
                 r"record->AddField \( RECORDBANK_PASSWORD, NameGenerator::GenerateComplexPassword \(\) \); "
                 r"record->AddField \( RECORDBANK_SECURITY, \"(\d+)\" \);", "admin account")
    # WorldGenerator::GenerateLAN: the difficulty from the company size.
    wgb = re.sub(r'\s+', ' ', strip_comments(wg[wg.index("Computer  *WorldGenerator::GenerateLAN ( char *companyname )"):]))
    m = re.search(P(r"if \( company->size > (\d+) \) difficulty = (\d+); else difficulty = company->size / (\d+);"), wgb)
    if not m or int(m.group(1)) // int(m.group(3)) != int(m.group(2)) or int(m.group(1)) % int(m.group(3)) != 0:
        raise Fail("WorldGenerator::GenerateLAN: the difficulty rule is not 'size > N*k ? N : size / k'")
    if not re.search(P(r"name|NameGenerator::GenerateLANName"), body):
        raise Fail("GenerateLAN: name")
    namefmt = re.search(r'char \*NameGenerator::GenerateLANName\( char \*companyname \)\s*\{\s*UplinkSnprintf\( tempname, sizeof \( tempname \), ("[^"]*"), companyname \);',
                        open(os.path.join(SRC, "world", "generator", "namegenerator.cpp"), encoding="latin-1").read())
    if not namefmt or literal(namefmt.group(1)).count("%s") != 1:
        raise Fail("NameGenerator::GenerateLANName")
    return {
        "id": "random",
        "name": literal(namefmt.group(1)).replace("%s", "{company}"),
        "type": "lan",
        "listed": False,
        "trace_speed": number(speed, consts),
        "trace_action": [a.strip()[len("COMPUTER_TRACEACTION_"):].lower() for a in action.split("|")],
        "security": security,
        "difficulty_by_size": {"divide": int(m.group(3)), "max": int(m.group(2))},
        "databank_size": {"normal": int(files.group(1)), "range": int(files.group(2))},
        "random_files": {"count": {"normal": int(files.group(3)), "range": int(files.group(4))},
                         "size": {"normal": int(files.group(5)), "range": int(files.group(6))},
                         "encrypted": int(files.group(7)), "compressed": int(files.group(8))},
        "random_logs": [0, int(logs.group(1)) - 1],
        "accounts": [{"name": "admin", "password": "complex", "security": int(admin.group(1))}],
    }


# ---- output -------------------------------------------------------------------------------

def dump(obj, indent=0):
    """Readable, stable JSON: short values on one line, longer lists and objects one item per line."""
    pad = " " * indent
    one = json.dumps(obj, ensure_ascii=False)
    if len(one) + indent <= 140 or not isinstance(obj, (dict, list)):
        return one
    if isinstance(obj, list):
        return "[\n" + ",\n".join(pad + "    " + dump(x, indent + 4) for x in obj) + "\n" + pad + "]"
    items = [pad + "    " + json.dumps(k) + ": " + dump(v, indent + 4) for k, v in obj.items()]
    return "{\n" + ",\n".join(items) + "\n" + pad + "}"


def build():
    # The ReImagined hooks (RiLanBuild... at the top of each function) are not part of the vanilla code.
    src = strip_comments(re.sub(r'^.*\bRiLan\w+ \(.*$', '', open(CPP, encoding="latin-1").read(), flags=re.M))
    wg = strip_comments(open(WG, encoding="latin-1").read())
    consts = load_constants()
    data = {
        "format": 1,
        "computers": [extract_computer(src, wg, consts)],
        "systems": [extract_system(src, fn, sid, consts) for fn, sid in SYSTEMS],
        "layouts": extract_difficulties(src, consts) +
                   [dict({"id": lid}, **{"steps": extract_layout(src, fn, consts)}) for fn, lid in LAYOUTS],
    }
    head = ("// Phase 2: the random LANs of the original game (LanGenerator::GenerateLAN and its cluster and system\n"
            "// functions), as data. Generated from langenerator.cpp by tools/dev/extract-lan-templates.py: do not edit\n"
            "// by hand; mods patch entries by \"id\" (docs/reimagined/MODDING.md, \"Random LANs\").\n")
    return head + dump(data) + "\n"


def main():
    try:
        text = build()
    except Fail as e:
        print("extract-lan-templates: " + str(e))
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
            print("LAN TEMPLATES: %s is not what tools/dev/extract-lan-templates.py makes from langenerator.cpp"
                  % os.path.relpath(OUT, ROOT))
            return 1
        print("LAN templates: data file matches the C++")
        return 0
    sys.stdout.write(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
