// ReImagined: C5 one-off puzzle hacks, rules without any UI. See c5logic.h.

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <deque>
#include <queue>

#include "reimagined/data/rijson.h"
#include "reimagined/puzzles/c5logic.h"


// ---- small helpers ---------------------------------------------------------------

unsigned int RiC5Hash ( const char *text, unsigned int salt )
{
    unsigned int h = 2166136261u ^ salt;
    for ( const char *p = text; p && *p; ++p ) { h ^= (unsigned char) *p; h *= 16777619u; }
    h ^= h >> 13;
    return h ? h : 0x5EEDu;
}

static std::string Lower ( std::string s )
{
    for ( size_t i = 0; i < s.size (); ++i ) s[i] = (char) tolower ( (unsigned char) s[i] );
    return s;
}

static std::string Trim ( const std::string &s )
{
    size_t a = 0, b = s.size ();
    while ( a < b && isspace ( (unsigned char) s[a] ) ) ++a;
    while ( b > a && isspace ( (unsigned char) s[b - 1] ) ) --b;
    return s.substr ( a, b - a );
}

static std::string Clean ( const std::string &s )        // safe as a progress value
{
    std::string out;
    for ( size_t i = 0; i < s.size (); ++i )
        if ( s[i] != ';' && s[i] != '=' ) out += s[i];
    return out;
}

static void ReplaceAll ( std::string &s, const std::string &from, const std::string &to )
{
    if ( from.empty () ) return;
    size_t pos = 0;
    while ( ( pos = s.find ( from, pos ) ) != std::string::npos ) {
        s.replace ( pos, from.size (), to );
        pos += to.size ();
    }
}

std::string RiC5KvWrite ( const RiC5Kv &kv )
{
    std::string out;
    for ( RiC5Kv::const_iterator it = kv.begin (); it != kv.end (); ++it ) {
        if ( !out.empty () ) out += ';';
        out += Clean ( it->first ) + "=" + Clean ( it->second );
    }
    return out;
}

RiC5Kv RiC5KvRead ( const std::string &text )
{
    RiC5Kv kv;
    size_t start = 0;
    while ( start <= text.size () ) {
        size_t end = text.find ( ';', start );
        if ( end == std::string::npos ) end = text.size ();
        std::string part = text.substr ( start, end - start );
        size_t eq = part.find ( '=' );
        if ( eq != std::string::npos ) kv[part.substr ( 0, eq )] = part.substr ( eq + 1 );
        start = end + 1;
    }
    return kv;
}

std::string RiC5JoinInts ( const std::vector<int> &v )
{
    std::string out;
    char buf [16];
    for ( size_t i = 0; i < v.size (); ++i ) {
        snprintf ( buf, sizeof ( buf ), "%s%d", i ? "," : "", v[i] );
        out += buf;
    }
    return out;
}

std::vector<int> RiC5SplitInts ( const std::string &text )
{
    std::vector<int> v;
    const char *p = text.c_str ();
    while ( *p ) {
        char *end = NULL;
        long n = strtol ( p, &end, 10 );
        if ( end == p ) break;
        v.push_back ( (int) n );
        p = end;
        if ( *p == ',' ) ++p;
    }
    return v;
}

static std::vector<std::string> StringList ( const RiJson *arr )
{
    std::vector<std::string> out;
    if ( !arr || !arr->IsArray () ) return out;
    for ( size_t i = 0; i < arr->items.size (); ++i )
        if ( arr->items[i].IsString () ) out.push_back ( arr->items[i].string );
    return out;
}

// "variants": { "{case}": [ "A", "B" ] } -> one pick per seed, applied to every text field.
static const RiC5Kv *g_loadvars = NULL;

void RiC5SetLoadVariables ( const RiC5Kv *vars )
{
    g_loadvars = vars;
}

static std::vector< std::pair<std::string, std::string> > PickVariants ( const RiJson &layout, RiRng &rng )
{
    std::vector< std::pair<std::string, std::string> > picks;
    const RiJson *v = layout.Get ( "variants" );
    if ( v && v->IsObject () ) {
        for ( size_t i = 0; i < v->members.size (); ++i ) {
            std::vector<std::string> options = StringList ( &v->members[i].second );
            if ( options.empty () ) continue;
            std::string pick = options[rng.Range ( (int) options.size () )];      // always draw: keeps the seed stream stable
            picks.push_back ( std::make_pair ( v->members[i].first, pick ) );
        }
    }
    // Variables set by the story (e.g. "{mole}" -> a cast name) win over seeded picks.
    if ( g_loadvars ) {
        for ( RiC5Kv::const_iterator it = g_loadvars->begin (); it != g_loadvars->end (); ++it ) {
            bool replaced = false;
            for ( size_t i = 0; i < picks.size (); ++i )
                if ( picks[i].first == it->first ) { picks[i].second = it->second; replaced = true; }
            if ( !replaced ) picks.push_back ( *it );
        }
    }
    return picks;
}

static std::string ApplyVariants ( std::string s, const std::vector< std::pair<std::string, std::string> > &picks )
{
    for ( size_t i = 0; i < picks.size (); ++i ) ReplaceAll ( s, picks[i].first, picks[i].second );
    return s;
}


// ---- Definitions -------------------------------------------------------------------

static std::vector<RiC5PuzzleDef> &Defs ()
{
    static std::vector<RiC5PuzzleDef> defs;
    return defs;
}

static std::deque<RiJson> &Layouts ()
{
    static std::deque<RiJson> layouts;      // deque: pointers stay valid as it grows
    return layouts;
}

void RiC5DefsClear ()
{
    Defs ().clear ();
    Layouts ().clear ();
}

static bool ValidId ( const std::string &id )
{
    if ( id.empty () || id.size () >= RI_C5_MAX_ID ) return false;
    for ( size_t i = 0; i < id.size (); ++i ) {
        char c = id[i];
        if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' || c == '-' || c == '.' ) ) return false;
    }
    return true;
}

static bool KnownKind ( const std::string &kind )
{
    return kind == "fsmaze" || kind == "memdump" || kind == "breach" || kind == "switchboard" || kind == "forensics";
}

void RiC5DefsApplyFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings )
{
    const RiJson *list = root.Get ( "puzzles" );
    if ( !list || !list->IsArray () ) {
        warnings.push_back ( source + ": no \"puzzles\" array" );
        return;
    }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &e = list->items[i];
        char where [64];
        snprintf ( where, sizeof ( where ), " line %d: ", e.line );
        if ( !e.IsObject () ) { warnings.push_back ( source + where + "entry is not an object" ); continue; }

        RiC5PuzzleDef def;
        def.id = e.GetString ( "id", "" );
        if ( !ValidId ( def.id ) ) { warnings.push_back ( source + where + "bad or missing \"id\"" ); continue; }

        // Patching: "remove": true deletes an earlier definition.
        std::vector<RiC5PuzzleDef> &defs = Defs ();
        int existing = -1;
        for ( size_t d = 0; d < defs.size (); ++d ) if ( defs[d].id == def.id ) existing = (int) d;
        if ( e.GetBool ( "remove", false ) ) {
            if ( existing >= 0 ) defs.erase ( defs.begin () + existing );
            continue;
        }

        def.kind = e.GetString ( "kind", "" );
        if ( !KnownKind ( def.kind ) ) { warnings.push_back ( source + where + "unknown \"kind\" \"" + def.kind + "\"" ); continue; }
        const RiJson *layout = e.Get ( "layout" );
        if ( !layout || !layout->IsObject () ) { warnings.push_back ( source + where + "missing \"layout\" object" ); continue; }

        def.title          = e.GetString ( "title", def.id.c_str () );
        def.help           = StringList ( e.Get ( "help" ) );
        def.contact        = e.GetString ( "contact", "" );
        def.hint           = e.GetString ( "hint", "" );
        def.lockoutseconds = e.GetInt ( "lockout_seconds", 20 );
        def.hintafter      = e.GetInt ( "hint_after", 2 );
        def.fallbackafter  = e.GetInt ( "fallback_after", 3 );
        def.fallback       = e.GetString ( "fallback", "story" );
        def.copygoal       = e.GetBool ( "copy_goal", true );
        if ( def.fallback != "story" && def.fallback != "bruteforce" && def.fallback != "none" ) {
            warnings.push_back ( source + where + "\"fallback\" must be story, bruteforce or none" );
            continue;
        }
        def.source         = source;
        Layouts ().push_back ( *layout );
        def.layout = &Layouts ().back ();

        std::string error;
        if ( !RiC5ValidateDef ( def, 1234u, error ) ) {
            warnings.push_back ( source + where + "puzzle \"" + def.id + "\": " + error );
            continue;
        }

        if ( existing >= 0 ) defs[existing] = def;
        else                 defs.push_back ( def );
    }
}

int RiC5DefCount () { return (int) Defs ().size (); }

const RiC5PuzzleDef *RiC5DefAt ( int index )
{
    if ( index < 0 || index >= (int) Defs ().size () ) return NULL;
    return &Defs ()[index];
}

const RiC5PuzzleDef *RiC5DefFind ( const char *id )
{
    if ( !id ) return NULL;
    for ( size_t i = 0; i < Defs ().size (); ++i )
        if ( Defs ()[i].id == id ) return &Defs ()[i];
    return NULL;
}

bool RiC5ValidateDef ( const RiC5PuzzleDef &def, unsigned int seed, std::string &error )
{
    if ( !def.layout ) { error = "no layout"; return false; }
    RiRng rng ( seed );

    if ( def.kind == "fsmaze" ) {
        RiC5Maze m;
        if ( !m.Load ( *def.layout, rng, error ) ) return false;
        std::vector<std::string> sol = m.Solve ();
        if ( sol.empty () ) { error = "the goal cannot be reached"; return false; }
        for ( size_t i = 0; i < sol.size (); ++i ) {
            RiC5Maze::Result r = m.Apply ( sol[i] );
            if ( r == RiC5Maze::BUDGET ) { error = "the shortest solution does not fit the move budget"; return false; }
        }
        if ( !m.Solved () ) { error = "the solver did not reach the goal"; return false; }
        return true;
    }
    if ( def.kind == "memdump" ) {
        RiC5Dump d;
        if ( !d.Build ( *def.layout, rng, error ) ) return false;
        if ( d.Chain ().size () < 2 ) { error = "the chain needs at least 2 steps"; return false; }
        // Every step must name the next step's offset, and the last holds the key.
        for ( size_t i = 0; i + 1 < d.Chain ().size (); ++i ) {
            char hex [16];
            snprintf ( hex, sizeof ( hex ), "0x%04X", d.Chain ()[i + 1] );
            int at = d.Search ( hex, d.Chain ()[i] );
            if ( at < d.Chain ()[i] || at > d.Chain ()[i] + 200 ) { error = "chain step does not point at the next one"; return false; }
        }
        if ( d.Search ( d.Key (), d.Chain ().back () ) < d.Chain ().back () ) { error = "the last chain step does not hold the key"; return false; }
        if ( !d.CheckKey ( d.Key () ) ) { error = "key check failed"; return false; }
        return true;
    }
    if ( def.kind == "breach" ) {
        RiC5Breach b;
        if ( !b.Load ( *def.layout, seed, error ) ) return false;
        if ( b.FindSchedule ().empty () ) { error = "no schedule satisfies the timing rules inside the window"; return false; }
        return true;
    }
    if ( def.kind == "switchboard" ) {
        RiC5Switch s;
        if ( !s.Load ( *def.layout, error ) ) return false;
        if ( !s.EmergencyIntact () ) { error = "an emergency line is not routed at the start"; return false; }
        if ( s.GoalMet () ) { error = "the goal is already met at the start"; return false; }
        std::vector<int> sol = s.Solve ();
        for ( size_t i = 0; i < sol.size (); ++i )
            if ( s.TogglePatch ( sol[i] ) != RiC5Switch::TOGGLED ) { error = "solver touched an emergency route"; return false; }
        if ( !s.GoalMet () ) { error = "the goal cannot be reached without breaking an emergency line"; return false; }
        return true;
    }
    if ( def.kind == "forensics" ) {
        RiC5Forensics f;
        if ( !f.Load ( *def.layout, rng, error ) ) return false;
        f.SolveTimeline ();
        if ( f.Check () != RiC5Forensics::CORRECT ) { error = "sorted timeline does not check"; return false; }
        if ( f.Submit ( f.Answer () ) != RiC5Forensics::CORRECT ) { error = "answer is not accepted"; return false; }
        return true;
    }
    error = "unknown kind";
    return false;
}


// ---- Filesystem Maze -----------------------------------------------------------------

std::string RiC5Maze::Parent ( const std::string &path )
{
    if ( path.empty () || path == "/" ) return "/";
    size_t slash = path.find_last_of ( '/' );
    if ( slash == std::string::npos || slash == 0 ) return "/";
    return path.substr ( 0, slash );
}

std::string RiC5Maze::Leaf ( const std::string &path )
{
    size_t slash = path.find_last_of ( '/' );
    return slash == std::string::npos ? path : path.substr ( slash + 1 );
}

bool RiC5Maze::Load ( const RiJson &layout, RiRng &seeded, std::string &error )
{
    nodes.clear ();
    tokens.clear ();
    goal.clear ();
    cwd = "/";
    moves = 0;
    solved = false;
    budget = layout.GetInt ( "budget", 30 );
    if ( budget < 1 ) budget = 1;

    std::vector< std::pair<std::string, std::string> > picks = PickVariants ( layout, seeded );
    const RiJson *list = layout.Get ( "nodes" );
    if ( !list || !list->IsArray () || list->items.empty () ) { error = "layout has no \"nodes\""; return false; }

    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &e = list->items[i];
        RiC5MazeNode n;
        n.path   = ApplyVariants ( e.GetString ( "path", "" ), picks );
        n.kind   = e.GetString ( "kind", "dir" );
        n.needs  = ApplyVariants ( e.GetString ( "needs", "" ), picks );
        n.target = ApplyVariants ( e.GetString ( "target", "" ), picks );
        n.grants = ApplyVariants ( e.GetString ( "grants", "" ), picks );
        n.text   = ApplyVariants ( e.GetString ( "text", "" ), picks );
        n.decoy  = e.GetBool ( "decoy", false );
        if ( n.path.size () < 2 || n.path[0] != '/' || n.path[n.path.size () - 1] == '/' ) {
            error = "bad node path \"" + n.path + "\"";
            return false;
        }
        if ( n.kind != "dir" && n.kind != "file" && n.kind != "link" && n.kind != "token" && n.kind != "goal" ) {
            error = "bad node kind \"" + n.kind + "\"";
            return false;
        }
        if ( Find ( n.path ) >= 0 ) { error = "duplicate path \"" + n.path + "\""; return false; }
        if ( n.kind == "goal" ) {
            if ( !goal.empty () ) { error = "more than one goal"; return false; }
            goal = n.path;
        }
        if ( n.kind == "token" && n.grants.empty () ) n.grants = Leaf ( n.path );
        nodes.push_back ( n );
    }
    if ( goal.empty () ) { error = "no goal node"; return false; }

    // Parents must exist and be directories; links must lead to directories.
    for ( size_t i = 0; i < nodes.size (); ++i ) {
        std::string parent = Parent ( nodes[i].path );
        if ( parent != "/" ) {
            int p = Find ( parent );
            if ( p < 0 || nodes[p].kind != "dir" ) { error = "\"" + nodes[i].path + "\" has no parent directory"; return false; }
        }
        if ( nodes[i].kind == "link" ) {
            int t = Find ( nodes[i].target );
            if ( nodes[i].target != "/" && ( t < 0 || nodes[t].kind != "dir" ) ) {
                error = "link \"" + nodes[i].path + "\" does not lead to a directory";
                return false;
            }
        }
    }
    return true;
}

int RiC5Maze::Find ( const std::string &path ) const
{
    for ( size_t i = 0; i < nodes.size (); ++i )
        if ( nodes[i].path == path ) return (int) i;
    return -1;
}

const RiC5MazeNode *RiC5Maze::Node ( int index ) const
{
    if ( index < 0 || index >= (int) nodes.size () ) return NULL;
    return &nodes[index];
}

std::vector<int> RiC5Maze::Children ( const std::string &dir ) const
{
    std::vector<int> out;
    for ( size_t i = 0; i < nodes.size (); ++i )
        if ( Parent ( nodes[i].path ) == dir ) out.push_back ( (int) i );
    struct ByPath {
        const std::vector<RiC5MazeNode> *n;
        bool operator() ( int a, int b ) const { return (*n)[a].path < (*n)[b].path; }
    } cmp = { &nodes };
    std::sort ( out.begin (), out.end (), cmp );
    return out;
}

bool RiC5Maze::Spend ()
{
    if ( moves >= budget ) return false;
    ++moves;
    return true;
}

RiC5Maze::Result RiC5Maze::Open ( const std::string &path )
{
    int i = Find ( path );
    if ( i < 0 || Parent ( path ) != cwd ) return NOTFOUND;
    const RiC5MazeNode &n = nodes[i];
    if ( n.kind == "dir" ) {
        if ( !n.needs.empty () && !HasToken ( n.needs ) ) return LOCKED;
        if ( !Spend () ) return BUDGET;
        cwd = n.path;
        return n.decoy ? DECOY : OK;
    }
    if ( n.kind == "link" ) {
        // A symlink hops across the tree: two moves, and the caller adds a trace step.
        int t = Find ( n.target );
        if ( t >= 0 && !nodes[t].needs.empty () && !HasToken ( nodes[t].needs ) ) return LOCKED;
        if ( !Spend () ) return BUDGET;
        if ( !Spend () ) return BUDGET;
        cwd = n.target;
        return LINKED;
    }
    return NOTADIR;
}

RiC5Maze::Result RiC5Maze::Back ()
{
    if ( cwd == "/" ) return NOTFOUND;
    if ( !Spend () ) return BUDGET;
    cwd = Parent ( cwd );
    return OK;
}

RiC5Maze::Result RiC5Maze::Read ( const std::string &path, std::string &text )
{
    int i = Find ( path );
    if ( i < 0 || Parent ( path ) != cwd ) return NOTFOUND;
    const RiC5MazeNode &n = nodes[i];
    if ( n.kind == "dir" || n.kind == "link" ) return NOTADIR;
    text = n.text;
    if ( n.kind == "token" ) tokens.insert ( n.grants );
    return OK;
}

RiC5Maze::Result RiC5Maze::Take ( const std::string &path )
{
    int i = Find ( path );
    if ( i < 0 || Parent ( path ) != cwd ) return NOTFOUND;
    if ( nodes[i].kind != "goal" ) return NOTADIR;
    solved = true;
    return OK;
}

void RiC5Maze::ResetAfterLockout ()
{
    cwd = "/";
    moves = 0;
}

std::string RiC5Maze::SaveProgress () const
{
    RiC5Kv kv;
    kv["cwd"] = cwd;
    char buf [16];
    snprintf ( buf, sizeof ( buf ), "%d", moves );
    kv["moves"] = buf;
    std::string t;
    for ( std::set<std::string>::const_iterator it = tokens.begin (); it != tokens.end (); ++it ) {
        if ( !t.empty () ) t += ',';
        t += *it;
    }
    kv["tokens"] = t;
    kv["solved"] = solved ? "1" : "0";
    return RiC5KvWrite ( kv );
}

void RiC5Maze::LoadProgress ( const std::string &text )
{
    RiC5Kv kv = RiC5KvRead ( text );
    if ( kv.count ( "cwd" ) && ( kv["cwd"] == "/" || Find ( kv["cwd"] ) >= 0 ) ) cwd = kv["cwd"];
    if ( kv.count ( "moves" ) ) moves = atoi ( kv["moves"].c_str () );
    if ( moves < 0 || moves > budget ) moves = 0;
    tokens.clear ();
    if ( kv.count ( "tokens" ) ) {
        std::string t = kv["tokens"];
        size_t start = 0;
        while ( start < t.size () ) {
            size_t end = t.find ( ',', start );
            if ( end == std::string::npos ) end = t.size ();
            if ( end > start ) tokens.insert ( t.substr ( start, end - start ) );
            start = end + 1;
        }
    }
    solved = kv.count ( "solved" ) && kv["solved"] == "1";
}

std::vector<std::string> RiC5Maze::Solve () const
{
    // BFS over (directory, tokens held). Reading is free, so every reachable token
    // in a directory is read on arrival. Decoys are avoided when possible.
    for ( int pass = 0; pass < 2; ++pass ) {
        bool allowdecoy = pass == 1;
        struct State { std::string dir; std::set<std::string> tok; std::vector<std::string> actions; };
        std::queue<State> q;
        std::set<std::string> seen;
        State start;
        start.dir = cwd;
        start.tok = tokens;
        q.push ( start );

        while ( !q.empty () ) {
            State s = q.front ();
            q.pop ();
            std::vector<int> kids = Children ( s.dir );
            for ( size_t k = 0; k < kids.size (); ++k ) {
                const RiC5MazeNode &n = nodes[kids[k]];
                if ( n.kind == "token" && !s.tok.count ( n.grants ) ) {
                    s.tok.insert ( n.grants );
                    s.actions.push_back ( "read:" + n.path );
                }
            }
            std::string key = s.dir + "|";
            for ( std::set<std::string>::const_iterator it = s.tok.begin (); it != s.tok.end (); ++it ) key += *it + ",";
            if ( seen.count ( key ) ) continue;
            seen.insert ( key );

            for ( size_t k = 0; k < kids.size (); ++k ) {
                const RiC5MazeNode &n = nodes[kids[k]];
                if ( n.kind == "goal" ) {
                    s.actions.push_back ( "take:" + n.path );
                    return s.actions;
                }
            }
            for ( size_t k = 0; k < kids.size (); ++k ) {
                const RiC5MazeNode &n = nodes[kids[k]];
                State next = s;
                if ( n.kind == "dir" ) {
                    if ( !n.needs.empty () && !s.tok.count ( n.needs ) ) continue;
                    if ( n.decoy && !allowdecoy ) continue;
                    next.dir = n.path;
                }
                else if ( n.kind == "link" ) {
                    int t = Find ( n.target );
                    if ( t >= 0 && !nodes[t].needs.empty () && !s.tok.count ( nodes[t].needs ) ) continue;
                    next.dir = n.target;
                }
                else continue;
                next.actions.push_back ( "open:" + n.path );
                q.push ( next );
            }
            if ( s.dir != "/" ) {
                State next = s;
                next.dir = Parent ( s.dir );
                next.actions.push_back ( "back" );
                q.push ( next );
            }
        }
    }
    return std::vector<std::string> ();
}

RiC5Maze::Result RiC5Maze::Apply ( const std::string &action )
{
    if ( action == "back" ) return Back ();
    size_t colon = action.find ( ':' );
    if ( colon == std::string::npos ) return NOTFOUND;
    std::string verb = action.substr ( 0, colon ), path = action.substr ( colon + 1 );
    if ( verb == "open" ) return Open ( path );
    if ( verb == "take" ) return Take ( path );
    if ( verb == "read" ) { std::string text; return Read ( path, text ); }
    return NOTFOUND;
}


// ---- Memory Dump Search -----------------------------------------------------------------

bool RiC5Dump::ParseOffset ( const std::string &input, int &offset )
{
    std::string t = Lower ( Trim ( input ) );
    int base = 10;
    if ( t.compare ( 0, 2, "0x" ) == 0 ) { t = t.substr ( 2 ); base = 16; }
    else if ( !t.empty () && t[0] == '$' ) { t = t.substr ( 1 ); base = 16; }
    else if ( !t.empty () && t[t.size () - 1] == 'h' ) { t = t.substr ( 0, t.size () - 1 ); base = 16; }
    else {
        for ( size_t i = 0; i < t.size (); ++i ) if ( isalpha ( (unsigned char) t[i] ) ) base = 16;
    }
    if ( t.empty () || t.size () > 8 ) return false;
    char *end = NULL;
    long v = strtol ( t.c_str (), &end, base );
    if ( !end || *end || v < 0 ) return false;
    offset = (int) v;
    return true;
}

int RiC5Dump::FreeSpot ( int length, std::vector<bool> &used, RiRng &rng ) const
{
    int size = (int) bytes.size ();
    if ( length + 2 >= size ) return -1;
    for ( int tries = 0; tries < 400; ++tries ) {
        int at = 16 + rng.Range ( size - length - 32 );
        at &= ~3;                                           // 4-byte aligned, like real structures
        bool ok = at >= 0 && at + length + 2 <= size;
        for ( int i = at - 2; ok && i < at + length + 2; ++i )
            if ( i >= 0 && i < size && used[i] ) ok = false;
        if ( ok ) return at;
    }
    return -1;
}

bool RiC5Dump::Place ( int offset, const std::string &text, std::vector<bool> &used, std::string &error )
{
    if ( offset < 0 || offset + (int) text.size () > (int) bytes.size () ) { error = "a planted string does not fit in the dump"; return false; }
    for ( size_t i = 0; i < text.size (); ++i ) {
        if ( used[offset + i] ) { error = "planted strings overlap"; return false; }
        bytes[offset + i] = (unsigned char) text[i];
        used[offset + i] = true;
    }
    if ( offset + (int) text.size () < (int) bytes.size () ) {         // a NUL after each string
        bytes[offset + text.size ()] = 0;
        used[offset + text.size ()] = true;
    }
    return true;
}

bool RiC5Dump::Build ( const RiJson &layout, RiRng &rng, std::string &error )
{
    int size = layout.GetInt ( "size", 4096 );
    if ( size < 1024 ) size = 1024;
    if ( size > 16384 ) size = 16384;
    bytes.assign ( size, 0 );
    std::vector< std::pair<std::string, std::string> > picks = PickVariants ( layout, rng );
    chain.clear ();
    decoys.clear ();
    std::vector<bool> used ( size, false );

    // Noise: mostly binary, some printable runs, a few stray words.
    for ( int i = 0; i < size; ++i ) {
        int r = rng.Range ( 100 );
        if ( r < 35 )      bytes[i] = 0;
        else if ( r < 60 ) bytes[i] = (unsigned char) ( 0x20 + rng.Range ( 95 ) );
        else               bytes[i] = (unsigned char) rng.Range ( 256 );
    }
    // The key, and decoys that look exactly like it.
    std::vector<std::string> words = StringList ( layout.Get ( "key_words" ) );
    if ( words.empty () ) words.push_back ( "KESTREL" );
    std::string format = layout.GetString ( "key_format", "{word}-{nn}" );
    struct KeyMaker {
        static std::string Make ( const std::string &fmt, const std::vector<std::string> &w, RiRng &r ) {
            std::string k = fmt;
            char nn [8];
            snprintf ( nn, sizeof ( nn ), "%02d", r.Range ( 100 ) );
            ReplaceAll ( k, "{word}", w[r.Range ( (int) w.size () )] );
            ReplaceAll ( k, "{nn}", nn );
            return k;
        }
    };
    key = KeyMaker::Make ( format, words, rng );

    // Fixed story plants first (they may sit at chosen offsets).
    const RiJson *plants = layout.Get ( "plants" );
    if ( plants && plants->IsArray () ) {
        for ( size_t i = 0; i < plants->items.size (); ++i ) {
            std::string text = ApplyVariants ( plants->items[i].GetString ( "text", "" ), picks );
            std::string where = plants->items[i].GetString ( "offset", "auto" );
            if ( text.empty () || where == "auto" ) continue;          // auto plants go after the chain
            int at = -1;
            if ( !ParseOffset ( where, at ) ) { error = "bad plant offset \"" + where + "\""; return false; }
            if ( at < 0 ) { error = "no room for a plant"; return false; }
            if ( !Place ( at, text, used, error ) ) return false;
        }
    }

    // The chain: step i names step i+1's offset as {next}; the last holds {key}.
    std::vector<std::string> steps = StringList ( layout.Get ( "chain" ) );
    for ( size_t i = 0; i < steps.size (); ++i ) steps[i] = ApplyVariants ( steps[i], picks );
    if ( steps.size () < 2 ) { error = "\"chain\" needs at least 2 steps"; return false; }
    int start = 0;
    std::string startText = layout.GetString ( "chain_start", "auto" );
    if ( startText != "auto" && !ParseOffset ( startText, start ) ) { error = "bad chain_start"; return false; }

    // Choose offsets first (each step is at most its template length + 16).
    chain.assign ( steps.size (), -1 );
    std::vector<bool> reserve = used;
    for ( size_t i = 0; i < steps.size (); ++i ) {
        int len = (int) steps[i].size () + 16;
        int at = -1;
        if ( i == 0 && startText != "auto" ) at = start;
        else at = FreeSpot ( len, reserve, rng );
        if ( at < 0 || at + len > size ) { error = "no room for the chain"; return false; }
        for ( int b = at; b < at + len && b < size; ++b ) reserve[b] = true;
        chain[i] = at;
    }
    for ( size_t i = 0; i < steps.size (); ++i ) {
        std::string text = steps[i];
        char next [16];
        snprintf ( next, sizeof ( next ), "0x%04X", i + 1 < steps.size () ? chain[i + 1] : 0 );
        ReplaceAll ( text, "{next}", next );
        ReplaceAll ( text, "{key}", key );
        if ( !Place ( chain[i], text, used, error ) ) return false;
    }
    if ( steps.back ().find ( "{key}" ) == std::string::npos ) { error = "the last chain step has no {key}"; return false; }

    if ( plants && plants->IsArray () ) {
        for ( size_t i = 0; i < plants->items.size (); ++i ) {
            std::string text = ApplyVariants ( plants->items[i].GetString ( "text", "" ), picks );
            if ( text.empty () || plants->items[i].GetString ( "offset", "auto" ) != "auto" ) continue;
            int at = FreeSpot ( (int) text.size (), used, rng );
            if ( at < 0 ) { error = "no room for a plant"; return false; }
            if ( !Place ( at, text, used, error ) ) return false;
        }
    }

    std::string decoyFormat = layout.GetString ( "decoy_format", "" );
    if ( decoyFormat.empty () ) {
        // Default: the last step's wording with a different key.
        decoyFormat = steps.back ();
    }
    int ndecoys = layout.GetInt ( "decoys", 5 );
    for ( int i = 0; i < ndecoys && i < 32; ++i ) {
        std::string fake;
        for ( int tries = 0; tries < 20; ++tries ) {
            fake = KeyMaker::Make ( format, words, rng );
            if ( fake != key ) break;
        }
        if ( fake == key ) continue;
        std::string text = decoyFormat;
        ReplaceAll ( text, "{key}", fake );
        ReplaceAll ( text, "{fake}", fake );
        int at = FreeSpot ( (int) text.size (), used, rng );
        if ( at < 0 ) continue;
        if ( Place ( at, text, used, error ) ) decoys.push_back ( at );
    }

    // Stray words last, in whatever room is left.
    std::vector<std::string> noise = StringList ( layout.Get ( "noise_words" ) );
    for ( size_t i = 0; i < noise.size () && i < 40; ++i ) {
        int at = FreeSpot ( (int) noise[i].size (), used, rng );
        if ( at >= 0 ) Place ( at, noise[i], used, error );
    }

    error.clear ();
    return true;
}

static bool HexDigit ( char c ) { return isxdigit ( (unsigned char) c ) != 0; }

int RiC5Dump::Search ( const std::string &query, int from ) const
{
    std::string q = Trim ( query );
    if ( q.empty () || bytes.empty () ) return -1;

    std::vector<unsigned char> needle;
    bool caseless = true;
    std::string hex;
    if ( q.compare ( 0, 4, "hex:" ) == 0 ) hex = q.substr ( 4 );
    else if ( q[0] == '$' ) hex = q.substr ( 1 );
    if ( !hex.empty () ) {
        std::string digits;
        for ( size_t i = 0; i < hex.size (); ++i ) {
            if ( HexDigit ( hex[i] ) ) digits += hex[i];
            else if ( hex[i] != ' ' ) return -1;
        }
        if ( digits.empty () || digits.size () % 2 ) return -1;
        for ( size_t i = 0; i < digits.size (); i += 2 )
            needle.push_back ( (unsigned char) strtol ( digits.substr ( i, 2 ).c_str (), NULL, 16 ) );
        caseless = false;
    }
    else {
        for ( size_t i = 0; i < q.size (); ++i ) needle.push_back ( (unsigned char) q[i] );
    }

    int size = (int) bytes.size ();
    int n = (int) needle.size ();
    if ( n > size ) return -1;
    if ( from < 0 || from >= size ) from = 0;
    for ( int k = 0; k < size; ++k ) {
        int at = ( from + k ) % size;
        if ( at + n > size ) continue;
        bool match = true;
        for ( int j = 0; j < n && match; ++j ) {
            unsigned char a = bytes[at + j], b = needle[j];
            if ( caseless ) { a = (unsigned char) tolower ( a ); b = (unsigned char) tolower ( b ); }
            if ( a != b ) match = false;
        }
        if ( match ) return at;
    }
    return -1;
}

bool RiC5Dump::CheckKey ( const std::string &guess ) const
{
    return !key.empty () && Lower ( Trim ( guess ) ) == Lower ( key );
}

bool RiC5Dump::IsPrintable ( int offset ) const
{
    if ( offset < 0 || offset >= (int) bytes.size () ) return false;
    return bytes[offset] >= 0x20 && bytes[offset] < 0x7F;
}

std::vector<int> RiC5Dump::PointerSpots () const
{
    std::vector<int> out;
    for ( int i = 0; i + 6 <= (int) bytes.size (); ++i ) {
        if ( bytes[i] == '0' && ( bytes[i + 1] == 'x' || bytes[i + 1] == 'X' ) &&
             HexDigit ( (char) bytes[i + 2] ) && HexDigit ( (char) bytes[i + 3] ) &&
             HexDigit ( (char) bytes[i + 4] ) && HexDigit ( (char) bytes[i + 5] ) )
            out.push_back ( i );
    }
    return out;
}


// ---- Coordinated Breach ------------------------------------------------------------------

bool RiC5Breach::Load ( const RiJson &layout, unsigned int seed, std::string &error )
{
    nodes.clear ();
    rules.clear ();
    window = layout.GetInt ( "window", 90 );
    if ( window < 10 ) window = 10;
    const RiJson *list = layout.Get ( "nodes" );
    if ( !list || !list->IsArray () ) { error = "layout has no \"nodes\""; return false; }
    RiRng rng ( seed );
    std::vector< std::pair<std::string, std::string> > picks = PickVariants ( layout, rng );
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &e = list->items[i];
        RiC5BreachNode n;
        char def [32];
        snprintf ( def, sizeof ( def ), "Node %d", (int) i + 1 );
        n.name  = ApplyVariants ( e.GetString ( "name", def ), picks );
        n.arm   = e.GetString ( "arm", "lightsout" );
        n.code  = ApplyVariants ( e.GetString ( "code", "" ), picks );
        n.notes = ApplyVariants ( e.GetString ( "notes", "" ), picks );
        n.size  = e.GetInt ( "size", 4 );
        if ( n.arm != "lightsout" && n.arm != "code" ) { error = "bad arm type \"" + n.arm + "\""; return false; }
        if ( n.arm == "code" && n.code.empty () ) { error = "a code node has no \"code\""; return false; }
        nodes.push_back ( n );
    }
    if ( nodes.size () < 2 || nodes.size () > 4 ) { error = "a breach needs 2 to 4 nodes"; return false; }
    const RiJson *r = layout.Get ( "rules" );
    if ( r && r->IsArray () ) {
        for ( size_t i = 0; i < r->items.size (); ++i ) {
            RiC5BreachRule rule;
            rule.a   = r->items[i].GetInt ( "a", 0 );
            rule.b   = r->items[i].GetInt ( "b", 1 );
            rule.min = r->items[i].GetInt ( "min", -1000 );
            rule.max = r->items[i].GetInt ( "max", 1000 );
            if ( rule.a < 0 || rule.b < 0 || rule.a >= (int) nodes.size () || rule.b >= (int) nodes.size () || rule.a == rule.b ) {
                error = "a timing rule names a node that does not exist";
                return false;
            }
            rules.push_back ( rule );
        }
    }
    Reset ();
    offsets.assign ( nodes.size (), 0 );
    solved = false;
    return true;
}

bool RiC5Breach::AllArmed () const
{
    for ( size_t i = 0; i < nodes.size (); ++i ) if ( !Armed ( (int) i ) ) return false;
    return !nodes.empty ();
}

void RiC5Breach::SetOffset ( int i, int seconds )
{
    if ( i < 0 || i >= (int) offsets.size () ) return;
    if ( seconds < 0 ) seconds = 0;
    if ( seconds > window ) seconds = window;
    offsets[i] = seconds;
}

void RiC5Breach::Arm ( int i )
{
    if ( i >= 0 && i < (int) armed.size () ) armed[i] = 1;
}

bool RiC5Breach::CheckCode ( int i, const std::string &code ) const
{
    if ( i < 0 || i >= (int) nodes.size () || nodes[i].arm != "code" ) return false;
    return Lower ( Trim ( code ) ) == Lower ( nodes[i].code );
}

bool RiC5Breach::RulesHold ( const std::vector<int> &times, int *brokenrule ) const
{
    for ( size_t r = 0; r < rules.size (); ++r ) {
        const RiC5BreachRule &rule = rules[r];
        if ( rule.a >= (int) times.size () || rule.b >= (int) times.size () ) continue;
        int d = times[rule.b] - times[rule.a];
        if ( d < rule.min || d > rule.max ) {
            if ( brokenrule ) *brokenrule = (int) r;
            return false;
        }
    }
    for ( size_t i = 0; i < times.size (); ++i )
        if ( times[i] < 0 || times[i] > window ) { if ( brokenrule ) *brokenrule = -1; return false; }
    return true;
}

RiC5Breach::Fire RiC5Breach::FireNode ( int i, int now )
{
    if ( solved ) return FIRE_COMPLETE;
    if ( !Armed ( i ) ) return FIRE_NOTARMED;
    if ( fired[i] >= 0 ) return FIRE_DONE;
    if ( windowstart < 0 ) windowstart = now;
    fired[i] = now - windowstart;
    if ( fired[i] > window ) return FIRE_FAILED;
    for ( size_t k = 0; k < fired.size (); ++k ) if ( fired[k] < 0 ) return FIRE_OK;
    if ( !RulesHold ( fired ) ) return FIRE_FAILED;
    solved = true;
    return FIRE_COMPLETE;
}

RiC5Breach::Fire RiC5Breach::RunSchedule ( int now )
{
    if ( solved ) return FIRE_COMPLETE;
    if ( !AllArmed () ) return FIRE_NOTARMED;
    // The earliest scheduled node fires at once; the rest follow at their offsets.
    int first = *std::min_element ( offsets.begin (), offsets.end () );
    windowstart = now;
    for ( size_t i = 0; i < fired.size (); ++i ) fired[i] = offsets[i] - first;
    if ( !RulesHold ( fired ) ) return FIRE_FAILED;
    solved = true;
    return FIRE_COMPLETE;
}

bool RiC5Breach::Expired ( int now ) const
{
    return !solved && windowstart >= 0 && now - windowstart > window;
}

void RiC5Breach::Reset ()
{
    armed.assign ( nodes.size (), 0 );
    fired.assign ( nodes.size (), -1 );
    windowstart = -1;
}

std::vector<int> RiC5Breach::FindSchedule () const
{
    int n = (int) nodes.size ();
    int step = 5;
    int slots = window / step + 1;
    std::vector<int> t ( n, 0 );
    long total = 1;
    for ( int i = 0; i < n; ++i ) total *= slots;
    for ( long c = 0; c < total; ++c ) {
        long v = c;
        for ( int i = 0; i < n; ++i ) { t[i] = (int) ( v % slots ) * step; v /= slots; }
        if ( RulesHold ( t ) ) return t;
    }
    return std::vector<int> ();
}

bool RiC5Breach::Perfect () const
{
    if ( !solved || fired.empty () ) return false;
    int lo = *std::min_element ( fired.begin (), fired.end () );
    int hi = *std::max_element ( fired.begin (), fired.end () );
    return hi - lo <= window / 2;
}

std::string RiC5Breach::SaveProgress () const
{
    RiC5Kv kv;
    kv["armed"] = RiC5JoinInts ( armed );
    kv["offsets"] = RiC5JoinInts ( offsets );
    kv["fired"] = RiC5JoinInts ( fired );
    char buf [16];
    snprintf ( buf, sizeof ( buf ), "%d", windowstart );
    kv["start"] = buf;
    kv["solved"] = solved ? "1" : "0";
    return RiC5KvWrite ( kv );
}

void RiC5Breach::LoadProgress ( const std::string &text )
{
    RiC5Kv kv = RiC5KvRead ( text );
    std::vector<int> a = RiC5SplitInts ( kv["armed"] ), o = RiC5SplitInts ( kv["offsets"] ), f = RiC5SplitInts ( kv["fired"] );
    if ( a.size () == nodes.size () ) armed = a;
    if ( o.size () == nodes.size () ) offsets = o;
    if ( f.size () == nodes.size () ) fired = f;
    windowstart = kv.count ( "start" ) ? atoi ( kv["start"].c_str () ) : -1;
    solved = kv["solved"] == "1";
}


// ---- Switchboard ------------------------------------------------------------------------

int RiC5Switch::NodeIndex ( const std::string &id ) const
{
    for ( size_t i = 0; i < nodes.size (); ++i ) if ( nodes[i].id == id ) return (int) i;
    return -1;
}

bool RiC5Switch::Load ( const RiJson &layout, std::string &error )
{
    nodes.clear ();
    patches.clear ();
    goaltrunks.clear ();
    emergency.clear ();
    solved = false;
    sinkport = -1;

    const char *lists [3] = { "trunks", "junctions", "ports" };
    const char  types [3] = { 'T', 'J', 'P' };
    for ( int l = 0; l < 3; ++l ) {
        const RiJson *arr = layout.Get ( lists[l] );
        if ( !arr || !arr->IsArray () ) { error = std::string ( "layout has no \"" ) + lists[l] + "\""; return false; }
        for ( size_t i = 0; i < arr->items.size (); ++i ) {
            RiC5SwitchNode n;
            n.type = types[l];
            if ( arr->items[i].IsString () ) n.id = arr->items[i].string;
            else {
                n.id = arr->items[i].GetString ( "id", "" );
                n.label = arr->items[i].GetString ( "label", "" );
                const RiJson *row = arr->items[i].Get ( "row" ), *col = arr->items[i].Get ( "col" );
                if ( row && row->IsNumber () ) n.row = row->number;
                if ( col && col->IsNumber () ) n.col = col->number;
            }
            if ( n.id.empty () || NodeIndex ( n.id ) >= 0 ) { error = "missing or duplicate switchboard id \"" + n.id + "\""; return false; }
            nodes.push_back ( n );
        }
    }

    const RiJson *p = layout.Get ( "patches" );
    if ( !p || !p->IsArray () ) { error = "layout has no \"patches\""; return false; }
    for ( size_t i = 0; i < p->items.size (); ++i ) {
        const RiJson &e = p->items[i];
        if ( !e.IsArray () || e.items.size () != 2 || !e.items[0].IsString () || !e.items[1].IsString () ) { error = "a patch is not [\"a\", \"b\"]"; return false; }
        int a = NodeIndex ( e.items[0].string ), b = NodeIndex ( e.items[1].string );
        if ( a < 0 || b < 0 || a == b ) { error = "a patch names an unknown point"; return false; }
        patches.push_back ( std::make_pair ( a, b ) );
    }
    if ( patches.size () > 24 ) { error = "too many patches (24 at most)"; return false; }

    active.assign ( patches.size (), 0 );
    const RiJson *act = layout.Get ( "active" );
    if ( act && act->IsArray () ) {
        for ( size_t i = 0; i < act->items.size (); ++i ) {
            const RiJson &e = act->items[i];
            if ( !e.IsArray () || e.items.size () != 2 ) continue;
            int a = NodeIndex ( e.items[0].string ), b = NodeIndex ( e.items[1].string );
            bool found = false;
            for ( size_t k = 0; k < patches.size (); ++k )
                if ( ( patches[k].first == a && patches[k].second == b ) || ( patches[k].first == b && patches[k].second == a ) ) { active[k] = 1; found = true; }
            if ( !found ) { error = "an active patch is not in \"patches\""; return false; }
        }
    }
    initial = active;

    const RiJson *em = layout.Get ( "emergency" );
    if ( em && em->IsArray () ) {
        for ( size_t i = 0; i < em->items.size (); ++i ) {
            int t = NodeIndex ( em->items[i].GetString ( "trunk", "" ) );
            int port = NodeIndex ( em->items[i].GetString ( "port", "" ) );
            if ( t < 0 || port < 0 || nodes[t].type != 'T' || nodes[port].type != 'P' ) { error = "bad emergency line"; return false; }
            emergency[t] = port;
        }
    }

    const RiJson *goal = layout.Get ( "goal" );
    if ( !goal || !goal->IsObject () ) { error = "layout has no \"goal\""; return false; }
    sinkport = NodeIndex ( goal->GetString ( "port", "" ) );
    if ( sinkport < 0 || nodes[sinkport].type != 'P' ) { error = "goal port is not a port"; return false; }
    std::vector<std::string> gt = StringList ( goal->Get ( "trunks" ) );
    for ( size_t i = 0; i < gt.size (); ++i ) {
        int t = NodeIndex ( gt[i] );
        if ( t < 0 || nodes[t].type != 'T' ) { error = "goal trunk \"" + gt[i] + "\" is not a trunk"; return false; }
        if ( emergency.count ( t ) ) { error = "an emergency trunk cannot be a goal trunk"; return false; }
        goaltrunks.push_back ( t );
    }
    if ( goaltrunks.empty () ) { error = "goal has no trunks"; return false; }
    return true;
}

bool RiC5Switch::IsEmergencyTrunk ( int node ) const { return emergency.count ( node ) > 0; }

int RiC5Switch::EmergencyPort ( int trunk ) const
{
    std::map<int,int>::const_iterator it = emergency.find ( trunk );
    return it == emergency.end () ? -1 : it->second;
}

// Every node connected to 'start' through active patches (BFS).
static std::set<int> Component ( int start, const std::vector< std::pair<int,int> > &patches, const std::vector<int> &state )
{
    std::set<int> seen;
    std::vector<int> stack ( 1, start );
    seen.insert ( start );
    while ( !stack.empty () ) {
        int n = stack.back ();
        stack.pop_back ();
        for ( size_t p = 0; p < patches.size (); ++p ) {
            if ( !state[p] ) continue;
            int other = patches[p].first == n ? patches[p].second : patches[p].second == n ? patches[p].first : -1;
            if ( other >= 0 && !seen.count ( other ) ) { seen.insert ( other ); stack.push_back ( other ); }
        }
    }
    return seen;
}

std::set<int> RiC5Switch::ReachWith ( int trunk, const std::vector<int> &state ) const
{
    std::set<int> comp = Component ( trunk, patches, state ), ports;
    for ( std::set<int>::const_iterator it = comp.begin (); it != comp.end (); ++it )
        if ( nodes[*it].type == 'P' ) ports.insert ( *it );
    return ports;
}

std::set<int> RiC5Switch::Reach ( int trunk ) const { return ReachWith ( trunk, active ); }

bool RiC5Switch::PatchOnEmergency ( int p ) const
{
    if ( p < 0 || p >= (int) patches.size () ) return false;
    for ( std::map<int,int>::const_iterator it = emergency.begin (); it != emergency.end (); ++it ) {
        std::set<int> comp = Component ( it->first, patches, active );
        if ( comp.count ( patches[p].first ) || comp.count ( patches[p].second ) ) return true;
    }
    return false;
}

RiC5Switch::Toggle RiC5Switch::TogglePatch ( int p )
{
    if ( p < 0 || p >= (int) patches.size () ) return NOSUCHPATCH;
    if ( PatchOnEmergency ( p ) ) return EMERGENCY;
    active[p] = active[p] ? 0 : 1;
    return TOGGLED;
}

bool RiC5Switch::MetWith ( const std::vector<int> &state ) const
{
    for ( size_t g = 0; g < goaltrunks.size (); ++g ) {
        std::set<int> r = ReachWith ( goaltrunks[g], state );
        if ( r.size () != 1 || !r.count ( sinkport ) ) return false;
    }
    for ( size_t n = 0; n < nodes.size (); ++n ) {
        if ( nodes[n].type != 'T' ) continue;
        if ( std::find ( goaltrunks.begin (), goaltrunks.end (), (int) n ) != goaltrunks.end () ) continue;
        if ( ReachWith ( (int) n, state ).count ( sinkport ) ) return false;
    }
    for ( std::map<int,int>::const_iterator it = emergency.begin (); it != emergency.end (); ++it ) {
        std::set<int> r = ReachWith ( it->first, state );
        if ( r.size () != 1 || !r.count ( it->second ) ) return false;
    }
    return true;
}

bool RiC5Switch::GoalMet () const { return MetWith ( active ); }

bool RiC5Switch::EmergencyIntact () const
{
    for ( std::map<int,int>::const_iterator it = emergency.begin (); it != emergency.end (); ++it ) {
        std::set<int> comp = Component ( it->first, patches, active );
        std::set<int> r = ReachWith ( it->first, active );
        if ( r.size () != 1 || !r.count ( it->second ) ) return false;
        for ( std::set<int>::const_iterator c = comp.begin (); c != comp.end (); ++c )
            if ( *c != it->first && nodes[*c].type == 'T' ) return false;
    }
    return true;
}

bool RiC5Switch::Commit ()
{
    solved = GoalMet ();
    return solved;
}

std::string RiC5Switch::SaveProgress () const
{
    RiC5Kv kv;
    kv["active"] = RiC5JoinInts ( active );
    kv["solved"] = solved ? "1" : "0";
    return RiC5KvWrite ( kv );
}

void RiC5Switch::LoadProgress ( const std::string &text )
{
    RiC5Kv kv = RiC5KvRead ( text );
    std::vector<int> a = RiC5SplitInts ( kv["active"] );
    if ( a.size () == patches.size () ) active = a;
    solved = kv["solved"] == "1";
    if ( !EmergencyIntact () ) active = initial;        // a damaged save never leaves a broken line
}

std::vector<int> RiC5Switch::Solve () const
{
    std::vector<int> free;
    for ( size_t p = 0; p < patches.size (); ++p ) if ( !PatchOnEmergency ( (int) p ) ) free.push_back ( (int) p );
    if ( free.size () > 20 ) return std::vector<int> ();

    int best = -1;
    unsigned long bestmask = 0;
    std::vector<int> state = active;
    for ( unsigned long mask = 0; mask < ( 1ul << free.size () ); ++mask ) {
        int flips = 0;
        for ( size_t k = 0; k < free.size (); ++k ) {
            int on = ( mask >> k ) & 1;
            state[free[k]] = on;
            if ( on != active[free[k]] ) ++flips;
        }
        if ( best >= 0 && flips >= best ) continue;
        if ( MetWith ( state ) ) { best = flips; bestmask = mask; }
    }
    std::vector<int> toggles;
    if ( best <= 0 ) return toggles;
    // Turn patches off first, then on, so no intermediate state merges more than needed.
    for ( int pass = 0; pass < 2; ++pass )
        for ( size_t k = 0; k < free.size (); ++k ) {
            int on = ( bestmask >> k ) & 1;
            if ( on != active[free[k]] && on == pass ) toggles.push_back ( free[k] );
        }
    return toggles;
}


// ---- Log Forensics ------------------------------------------------------------------------

bool RiC5Forensics::ParseClock ( const std::string &hhmm, int &minutes )
{
    int h = 0, m = 0;
    if ( sscanf ( hhmm.c_str (), "%d:%d", &h, &m ) != 2 || h < 0 || h > 23 || m < 0 || m > 59 ) return false;
    minutes = h * 60 + m;
    return true;
}

bool RiC5Forensics::Load ( const RiJson &layout, RiRng &rng, std::string &error )
{
    events.clear ();
    order.clear ();
    tagged = -1;
    solved = false;
    named.clear ();

    std::vector< std::pair<std::string, std::string> > picks = PickVariants ( layout, rng );
    suspects = StringList ( layout.Get ( "suspects" ) );
    for ( size_t i = 0; i < suspects.size (); ++i ) suspects[i] = ApplyVariants ( suspects[i], picks );
    answer = ApplyVariants ( layout.GetString ( "answer", "" ), picks );
    const RiJson *list = layout.Get ( "events" );
    if ( !list || !list->IsArray () ) { error = "layout has no \"events\""; return false; }
    int forged = 0;
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &e = list->items[i];
        RiC5LogEvent ev;
        ev.time   = e.GetString ( "time", "" );
        ev.zone   = e.GetInt ( "zone", 0 );
        ev.system = ApplyVariants ( e.GetString ( "system", "" ), picks );
        ev.text   = ApplyVariants ( e.GetString ( "text", "" ), picks );
        ev.forged = e.GetBool ( "forged", false );
        int local = 0;
        if ( !ParseClock ( ev.time, local ) ) { error = "bad time \"" + ev.time + "\""; return false; }
        if ( ev.zone < -12 || ev.zone > 14 ) { error = "bad zone"; return false; }
        ev.utc = local - ev.zone * 60;
        if ( ev.forged ) ++forged;
        events.push_back ( ev );
    }
    if ( events.size () < 4 || events.size () > 24 ) { error = "forensics needs 4 to 24 events"; return false; }
    if ( forged != 1 ) { error = "exactly one event must be \"forged\""; return false; }
    if ( suspects.size () < 2 ) { error = "at least 2 suspects"; return false; }
    if ( std::find ( suspects.begin (), suspects.end (), answer ) == suspects.end () ) { error = "\"answer\" is not one of the suspects"; return false; }

    // Shuffled display order (never already sorted).
    for ( size_t i = 0; i < events.size (); ++i ) order.push_back ( (int) i );
    for ( int tries = 0; tries < 10; ++tries ) {
        for ( int i = (int) order.size () - 1; i > 0; --i ) std::swap ( order[i], order[rng.Range ( i + 1 )] );
        bool sortedalready = true;
        int last = -100000;
        for ( size_t i = 0; i < order.size (); ++i ) {
            const RiC5LogEvent &ev = events[order[i]];
            if ( ev.forged ) continue;
            if ( ev.utc < last ) sortedalready = false;
            last = ev.utc;
        }
        if ( !sortedalready ) break;
    }
    return true;
}

void RiC5Forensics::MoveUp ( int position )
{
    if ( position <= 0 || position >= (int) order.size () ) return;
    std::swap ( order[position], order[position - 1] );
}

void RiC5Forensics::MoveDown ( int position )
{
    if ( position < 0 || position + 1 >= (int) order.size () ) return;
    std::swap ( order[position], order[position + 1] );
}

void RiC5Forensics::Tag ( int event )
{
    if ( event < 0 || event >= (int) events.size () ) return;
    tagged = tagged == event ? -1 : event;
}

RiC5Forensics::Verdict RiC5Forensics::Check () const
{
    int last = -100000;
    for ( size_t i = 0; i < order.size (); ++i ) {
        const RiC5LogEvent &ev = events[order[i]];
        if ( ev.forged ) continue;
        if ( ev.utc < last ) return WRONGORDER;
        last = ev.utc;
    }
    if ( tagged < 0 || !events[tagged].forged ) return WRONGFORGED;
    return CORRECT;
}

RiC5Forensics::Verdict RiC5Forensics::Submit ( const std::string &suspect )
{
    if ( std::find ( suspects.begin (), suspects.end (), suspect ) == suspects.end () ) return NOSUSPECT;
    Verdict v = Check ();
    if ( v != CORRECT ) return v;
    solved = true;
    named = suspect;
    return CORRECT;
}

void RiC5Forensics::SolveTimeline ()
{
    struct ByUtc {
        const std::vector<RiC5LogEvent> *e;
        bool operator() ( int a, int b ) const { return (*e)[a].utc < (*e)[b].utc; }
    } cmp = { &events };
    std::stable_sort ( order.begin (), order.end (), cmp );
    for ( size_t i = 0; i < events.size (); ++i ) if ( events[i].forged ) tagged = (int) i;
}

std::string RiC5Forensics::SaveProgress () const
{
    RiC5Kv kv;
    kv["order"] = RiC5JoinInts ( order );
    char buf [16];
    snprintf ( buf, sizeof ( buf ), "%d", tagged );
    kv["tagged"] = buf;
    kv["solved"] = solved ? "1" : "0";
    kv["named"] = named;
    return RiC5KvWrite ( kv );
}

void RiC5Forensics::LoadProgress ( const std::string &text )
{
    RiC5Kv kv = RiC5KvRead ( text );
    std::vector<int> o = RiC5SplitInts ( kv["order"] );
    if ( o.size () == events.size () ) {
        std::vector<int> check = o;
        std::sort ( check.begin (), check.end () );
        bool perm = true;
        for ( size_t i = 0; i < check.size (); ++i ) if ( check[i] != (int) i ) perm = false;
        if ( perm ) order = o;
    }
    if ( kv.count ( "tagged" ) ) {
        int t = atoi ( kv["tagged"].c_str () );
        tagged = t >= 0 && t < (int) events.size () ? t : -1;
    }
    solved = kv["solved"] == "1";
    named = kv["named"];
}
