#!/usr/bin/env python3
# ReImagined (phase 2, story companies): writes uplink/content/data/companies/vanilla-story.json and
# uplink/content/data/servers/vanilla-story.json from PlotGenerator::Initialise_ARC, _Andromeda, _ARUNMOR
# and _DARWIN in uplink/src/world/generator/plotgenerator.cpp, so every name, text and number is copied
# from the C++ by script, never retyped.
#   tools/dev/extract-story-companies.py            print both files
#   tools/dev/extract-story-companies.py --write    write the data files
#   tools/dev/extract-story-companies.py --check    exit 1 if a data file differs (tools/ci/vanilla-parity.sh)
# Each function is read statement by statement. Every statement must have one of the shapes below
# (company setters, WorldGenerator::Generate* calls, GetRandomPerson, the mainframe's cypher screen,
# the contact address, Grow); anything else stops the script with a message instead of guessing.
# PlotGenerator::Initialise must call each function through RiWorldBuildVanilla, in the order above.
# Screen parsing and the JSON layout are shared with tools/dev/extract-server-templates.py.
import importlib.util
import json
import os
import re
import sys
sys.dont_write_bytecode = True      # no __pycache__ next to the scripts

HERE = os.path.dirname(os.path.abspath(__file__))
_spec = importlib.util.spec_from_file_location("ri_extract_templates", os.path.join(HERE, "extract-server-templates.py"))
T = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(T)

ROOT = T.ROOT
CPP = os.path.join(T.SRC, "world", "generator", "plotgenerator.cpp")
OUT_COMPANIES = os.path.join(ROOT, "uplink", "content", "data", "companies", "vanilla-story.json")
OUT_SERVERS = os.path.join(ROOT, "uplink", "content", "data", "servers", "vanilla-story.json")
Fail = T.Fail

COMPANIES = ["void PlotGenerator::Initialise_ARC ()", "void PlotGenerator::Initialise_ARUNMOR ()", "void PlotGenerator::Initialise_DARWIN ()"]
SERVERS = [("vanilla-andromeda", "void PlotGenerator::Initialise_Andromeda ()")]

GENERATORS = {"GeneratePublicAccessServer": "publicaccess", "GenerateInternalServicesMachine": "internal",
              "GenerateCentralMainframe": "mainframe", "GenerateLAN": "lan", "GenerateComputer": "terminal"}
COMPANYTYPES = {"COMPANYTYPE_COMMERCIAL": "commercial", "COMPANYTYPE_INDUSTRIAL": "industrial", "COMPANYTYPE_FINANCIAL": "financial",
                "COMPANYTYPE_ACADEMIC": "academic", "COMPANYTYPE_GOVERNMENT": "government", "COMPANYTYPE_UNKNOWN": "unknown"}
TRACEACTIONS = {"COMPUTER_TRACEACTION_NONE": "none", "COMPUTER_TRACEACTION_DISCONNECT": "disconnect",
                "COMPUTER_TRACEACTION_WARNINGMAIL": "warningmail", "COMPUTER_TRACEACTION_FINE": "fine",
                "COMPUTER_TRACEACTION_LEGAL": "legal", "COMPUTER_TRACEACTION_TACTICAL": "tactical",
                "COMPUTER_TRACEACTION_COVERT": "covert"}


def statements(src, sig):
    body = T.strip_comments(T.function_body(src, sig))
    out = []
    for st in T.split_top(body, ';'):
        s = T.tok_norm(st).replace(" ) ->", " )->")
        # A for loop stays in one piece (with the statement after its closing brace): split it into
        # "for N", its body statements, "endfor" and the rest.
        m = re.fullmatch(r'for \( int (\w+) = 0; \1 < (\d+); \+\+\1 \) \{ (.*) \}(.*)', s)
        if m:
            out.append("for " + m.group(2))
            out += [x for x in (p.strip().rstrip(";").strip() for p in m.group(3).split(" ; ")) if x]
            out.append("endfor")
            s = m.group(4).strip()
        out.append(s)
    return [s for s in out if s]


def lit(ex, a):
    return ex.value(a)


def company(src, sig, c):
    st = statements(src, sig)
    ex = T.Extract(c, "company")
    j = {}
    name = None
    cvar = None
    steps = []              # the servers list, in the order of the C++ calls
    byvar = {}              # computer variable -> its step
    screens = {}            # screen variable -> partial screen
    persons = {}            # person variable -> "boss" / "admin" / None
    staff = None
    contact_ok = grown = False
    i = 0
    while i < len(st):
        s = st[i]
        i += 1
        m = re.fullmatch(r'char \*companyname = (".*")', s)
        if m:
            name = lit(ex, m.group(1))
            j["name"] = name
            j["vanilla"] = True
            continue
        m = re.fullmatch(r'Company \*(\w+) = new Company \( \)', s)
        if m:
            cvar = m.group(1)
            continue
        if cvar:
            m = re.fullmatch(re.escape(cvar) + r'->(\w+) \( (.*) \)', s)
            if m:
                meth, arg = m.group(1), m.group(2)
                if meth == "SetName":
                    if arg != "companyname":
                        raise Fail("%s: SetName ( %s )" % (sig, arg))
                elif meth == "SetSize":
                    j["size"] = lit(ex, arg)
                elif meth == "SetTYPE":
                    j["type"] = COMPANYTYPES[arg]
                elif meth == "SetGrowth":
                    j["growth"] = lit(ex, arg)
                elif meth == "SetAlignment":
                    j["alignment"] = lit(ex, arg)
                elif meth in ("SetBoss", "SetAdmin") and arg.startswith('"'):
                    if meth == "SetAdmin":
                        raise Fail("%s: fixed administrator" % sig)
                    j["boss"] = lit(ex, arg)
                elif meth in ("SetBoss", "SetAdmin"):
                    pm = re.fullmatch(r'(\w+)->name', arg)
                    if not pm or pm.group(1) not in persons:
                        raise Fail("%s: %s ( %s )" % (sig, meth, arg))
                    persons[pm.group(1)] = "boss" if meth == "SetBoss" else "admin"
                elif meth == "Grow":
                    if arg != "0":
                        raise Fail("%s: Grow ( %s )" % (sig, arg))
                    grown = True
                else:
                    raise Fail("%s: unhandled %s->%s" % (sig, cvar, meth))
                continue
        if re.fullmatch(r'game->GetWorld \( \)->CreateCompany \( (\w+) \)', s):
            continue
        m = re.fullmatch(r'Computer \*(\w+) = WorldGenerator::(\w+) \( companyname \)', s)
        if m:
            if m.group(2) not in GENERATORS:
                raise Fail("%s: WorldGenerator::%s" % (sig, m.group(2)))
            step = {"template": GENERATORS[m.group(2)]}
            if step["template"] == "lan":
                step["difficulty"] = "by_size"      # WorldGenerator::GenerateLAN: 4 above size 40, else size / 10
            byvar[m.group(1)] = step
            steps.append(step)
            continue
        m = re.fullmatch(r'for (\d+)', s)
        if m:
            m2 = re.fullmatch(r'Computer \*(\w+) = WorldGenerator::GenerateComputer \( companyname \)', st[i])
            if not m2:
                raise Fail("%s: loop of another shape: %s" % (sig, st[i]))
            step = {"template": "terminal", "count": int(m.group(1))}
            i += 1
            if st[i] == m2.group(1) + "->SetIsTargetable ( false )":
                step["targetable"] = False
                i += 1
            if st[i] != "endfor":
                raise Fail("%s: loop body of another shape: %s" % (sig, st[i]))
            i += 1
            steps.append(step)
            continue
        m = re.fullmatch(r'(\w+) \*(\w+) = \( \1 \* \) (\w+)->GetComputerScreen \( (\d+) \)', s)
        if m and m.group(1) == "HighSecurityScreen" and m.group(3) in byvar:
            screens[m.group(2)] = ("existing", byvar[m.group(3)], int(m.group(4)))
            continue
        m = re.fullmatch(r'(\w+) \*(\w+) = new (\w+) \( \)', s)
        if m and m.group(3).endswith("Screen"):
            screens[m.group(2)] = {"_class": m.group(3)}
            continue
        m = re.fullmatch(r'(\w+)->AddComputerScreen \( (\w+) , (\d+) \)', s)
        if m and m.group(1) in byvar and isinstance(screens.get(m.group(2)), dict):
            scr = ex.finish(dict(screens[m.group(2)]))
            out = {"index": int(m.group(3))}
            out.update(scr)
            byvar[m.group(1)].setdefault("add_screens", []).append(out)
            continue
        m = re.fullmatch(r'(\w+)->(\w+) \((.*)\)', s)
        if m and m.group(1) in screens:
            sv, meth, args = screens[m.group(1)], m.group(2), T.split_top(m.group(3).strip(), ',')
            if isinstance(sv, tuple):
                if meth != "AddSystem":
                    raise Fail("%s: %s on an existing screen" % (sig, meth))
                _, step, idx = sv
                step.setdefault("add_systems", []).append({"screen": idx, "name": lit(ex, args[0]), "page": lit(ex, args[1])})
            else:
                ex.method(sv, meth, args)
            continue
        m = re.fullmatch(r'Person \*(\w+) = WorldGenerator::GetRandomPerson \( \)', s)
        if m:
            if not persons:
                staff = {"staff": "random"}
                steps.append(staff)
            elif len(persons) >= 2:
                raise Fail("%s: more than two random people" % sig)
            persons[m.group(1)] = None
            continue
        m = re.fullmatch(r'UplinkAssert \( ?(\w+) ?\)', s)
        if m and m.group(1) in persons:
            continue
        m = re.fullmatch(r'(\w+)->SetIsTargetable \( false \)', s)
        if m and m.group(1) in persons:
            staff.setdefault("_untargetable", []).append(m.group(1))
            continue
        if m and m.group(1) in byvar:
            byvar[m.group(1)]["targetable"] = False
            continue
        if s.replace(" ", "") == "charpersonname[SIZE_PERSON_NAME]":
            continue
        if s == 'UplinkSnprintf ( personname , sizeof ( personname ) , "internal@%s.net" , companyname )':
            continue
        m = re.fullmatch(r'Person \*(\w+) = game->GetWorld \( \)->CreatePerson \( personname , (\w+)->ip \)', s)
        if m:
            if byvar.get(m.group(2), {}).get("template") != "publicaccess":
                raise Fail("%s: contact address on %s" % (sig, m.group(2)))
            if i < len(st) and st[i] == m.group(1) + "->SetIsTargetable ( false )":
                i += 1
            else:
                raise Fail("%s: contact address left targetable" % sig)
            contact_ok = True
            continue
        raise Fail("%s: unhandled statement: %s" % (sig, s))

    if not name or not contact_ok or not grown:
        raise Fail("%s: missing company name, contact address or Grow ( 0 )" % sig)
    if staff:
        roles = [persons[p] for p in persons]
        if roles != ["boss", "admin"]:
            raise Fail("%s: the random people must be the CEO, then the administrator (got %s)" % (sig, roles))
        un = staff.pop("_untargetable", [])
        if un:
            if sorted(un) != sorted(persons):
                raise Fail("%s: only some of the random people are made untargetable" % sig)
            staff["targetable"] = False
    # "exact_rand": BuildCompany draws no random size, growth or alignment it does not use, as here.
    out = {"name": j["name"], "vanilla": True, "exact_rand": True}
    for k in ("type", "size", "growth", "alignment", "boss"):
        if k in j:
            out[k] = j[k]
    out["servers"] = steps
    return out


def server(src, sid, sig, c):
    st = statements(src, sig)
    ex = T.Extract(c, "company")
    s_ = {"id": sid, "vanilla": True}
    comp = None
    body_screens = []
    for s in st:
        if s == "VLocation *vl = WorldGenerator::GenerateLocation ( )":
            s_["location"] = "generated"
            continue
        m = re.fullmatch(r'Computer \*(\w+) = new Computer \( \)', s)
        if m:
            comp = m.group(1)
            continue
        if comp:
            m = re.fullmatch(re.escape(comp) + r'->(\w+) \( (.*) \)', s)
            if m and m.group(1) != "AddComputerScreen":
                meth, arg = m.group(1), m.group(2)
                if meth == "SetName":
                    nm = re.fullmatch(r'NameGenerator::(\w+) \( (".*") \)', arg)
                    if nm and nm.group(1) in T.NAMEGEN:
                        s_["name"] = T.NAMEGEN[nm.group(1)] % lit(ex, nm.group(2))
                    else:
                        s_["name"] = lit(ex, arg)
                elif meth == "SetCompanyName":
                    s_["company"] = lit(ex, arg)
                elif meth == "SetTraceSpeed":
                    s_["trace_speed"] = lit(ex, arg)
                elif meth == "SetTraceAction":
                    acts = [TRACEACTIONS[a.strip()] for a in arg.split("|")]
                    s_["trace_action"] = acts[0] if len(acts) == 1 else acts
                elif meth == "SetIsTargetable":
                    if arg not in ("false", "true"):
                        raise Fail("%s: SetIsTargetable ( %s )" % (sig, arg))
                    s_["targetable"] = arg == "true"
                elif meth == "SetIP":
                    if arg != "vl->ip" or s_.get("location") != "generated":
                        raise Fail("%s: SetIP ( %s )" % (sig, arg))
                elif meth == "SetTYPE":
                    s_["type"] = T.TYPES[arg]
                else:
                    raise Fail("%s: unhandled %s->%s" % (sig, comp, meth))
                continue
        if comp and s == "game->GetWorld ( )->CreateComputer ( %s )" % comp:
            continue
        body_screens.append(s)
    if comp != "comp":
        raise Fail("%s: the computer variable must be called comp" % sig)
    scr = ex.screens(" ; ".join(body_screens) + " ;")
    titles = {x.get("title") for x in scr}
    if len(titles) == 1 and None not in titles:
        s_["title"] = titles.pop()
        for x in scr:
            del x["title"]
    # BuildServer's defaults are trace action "disconnect" and targetable false; the C++ Computer's
    # are none and true, so always write both.
    s_.setdefault("trace_speed", 0)
    s_.setdefault("trace_action", "none")
    s_.setdefault("targetable", True)
    for x in scr:
        if isinstance(x.get("text"), str) and "\n" in x["text"]:
            x["text"] = x["text"].split("\n")
    s_["screens"] = scr
    order = ["id", "vanilla", "name", "company", "title", "location", "type", "trace_speed", "trace_action", "targetable", "screens"]
    return {k: s_[k] for k in order if k in s_}


def build():
    src = open(CPP, encoding="latin-1").read().replace("\r\n", "\n")
    # PlotGenerator::Initialise must still build each group from data, in this order (worlds depend on it).
    init = T.tok_norm(T.strip_comments(T.function_body(src, "void PlotGenerator::Initialise ()")))
    hooks = ['if ( !RiWorldBuildVanilla ( "ARC" , NULL ) ) Initialise_ARC ( ) ;',
             'if ( !RiWorldBuildVanilla ( NULL , kRiStoryAndromeda ) ) Initialise_Andromeda ( ) ;',
             'if ( !RiWorldBuildVanilla ( "Arunmor" , NULL ) ) Initialise_ARUNMOR ( ) ;',
             'if ( !RiWorldBuildVanilla ( "Darwin Research Associates" , NULL ) ) Initialise_DARWIN ( ) ;',
             'RiWorldVanillaProbe ( ) ;']
    at = 0
    for h in hooks:
        at = init.find(h, at)
        if at < 0:
            raise Fail("PlotGenerator::Initialise no longer has: " + h)
    if '"vanilla-andromeda"' not in init:
        raise Fail("PlotGenerator::Initialise: kRiStoryAndromeda must list \"vanilla-andromeda\"")
    c = T.load_constants()
    companies = [company(src, sig, c) for sig in COMPANIES]
    servers = [server(src, sid, sig, c) for sid, sig in SERVERS]
    head = ("// Phase 2: the story companies (PlotGenerator::Initialise_ARC, _ARUNMOR, _DARWIN), as data. Generated from\n"
            "// plotgenerator.cpp by tools/dev/extract-story-companies.py: do not edit by hand; mods patch entries by\n"
            "// \"name\" (docs/reimagined/MODDING.md, \"Vanilla servers in data\").\n")
    ctext = head + "{\n    \"format\": 1,\n    \"companies\": " + T.dump(companies, 4) + "\n}\n"
    head = ("// Phase 2: the story's fixed servers (PlotGenerator::Initialise_Andromeda), as data. Generated from\n"
            "// plotgenerator.cpp by tools/dev/extract-story-companies.py: do not edit by hand; mods patch entries by\n"
            "// \"id\" (docs/reimagined/MODDING.md, \"Vanilla servers in data\").\n")
    stext = head + "{\n    \"format\": 1,\n    \"servers\": " + T.dump(servers, 4) + "\n}\n"
    return [(OUT_COMPANIES, ctext), (OUT_SERVERS, stext)]


def main():
    try:
        files = build()
    except (Fail, KeyError, IndexError) as e:
        print("extract-story-companies: %s: %s" % (type(e).__name__, e))
        return 2
    if "--write" in sys.argv:
        for path, text in files:
            os.makedirs(os.path.dirname(path), exist_ok=True)
            with open(path, "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            print("wrote " + os.path.relpath(path, ROOT))
        return 0
    if "--check" in sys.argv:
        bad = 0
        for path, text in files:
            try:
                have = open(path, encoding="utf-8").read()
            except OSError:
                have = ""
            if have != text:
                print("STORY COMPANIES: %s is not what tools/dev/extract-story-companies.py makes from plotgenerator.cpp"
                      % os.path.relpath(path, ROOT))
                bad = 1
        if not bad:
            print("story companies: data files match the C++")
        return bad
    for path, text in files:
        sys.stdout.write("// ---- " + os.path.relpath(path, ROOT) + "\n" + text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
