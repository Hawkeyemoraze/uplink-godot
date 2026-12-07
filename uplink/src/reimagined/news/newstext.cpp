// ReImagined (phase 2, news texts): text of the news stories NewsGenerator writes, from
// data/newstexts/*.json. See newstext.h; format in docs/reimagined/MODDING.md ("News texts").
// The loader and renderer follow reimagined/missions/missiontext.cpp (same merge rules and tokens).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "world/company/news.h"

#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/localization/localization.h"
#include "reimagined/news/newstext.h"

#include "mmgr.h"

namespace {

struct TextValue
{
    std::vector<std::string> variants;      // one entry for a plain string
    bool list;                              // written as an array (the C++ picks an entry)
    bool base;                              // from the base game's files, unchanged by a mod
    TextValue () : list ( false ), base ( false ) {}
};

typedef std::map<std::string, TextValue> TextKind;

std::map<std::string, TextKind> g_kinds;
bool g_loaded = false;
int  g_force = -1;
int  g_applied = 0, g_fallbacks = 0, g_kept = 0, g_fromcode = 0, g_nodata = 0;
std::set<std::string> g_warned;                 // kind.field: warn about a fallback once per run
std::set<std::string> g_used;                   // kind.name[.n] really used from data (coverage)

const char *kFields [] = { "headline", "details" };
const int kNumFields = 2;

void Warn ( const std::string &msg )
{
    printf ( "DATA : %s\n", msg.c_str () );
}

void LoadFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    const RiJson *texts = root.Get ( "texts" );
    if ( !texts ) return;
    if ( !texts->IsObject () ) { Warn ( source + ": 'texts' must be an object (skipped)" ); return; }
    for ( size_t k = 0; k < texts->members.size (); ++k ) {
        const std::string &kind = texts->members [k].first;
        const RiJson &entry = texts->members [k].second;
        if ( !kind.empty () && kind [0] == '_' ) continue;
        if ( !entry.IsObject () ) {
            char buf [32]; snprintf ( buf, sizeof ( buf ), " line %d", entry.line );
            Warn ( source + buf + ": news text '" + kind + "' must be an object (skipped)" );
            continue;
        }
        if ( const RiJson *rm = entry.Get ( "remove" ) ) {
            if ( rm->IsBool () && rm->boolean ) { g_kinds.erase ( kind ); continue; }
        }
        TextKind &tk = g_kinds [kind];
        for ( size_t m = 0; m < entry.members.size (); ++m ) {
            const std::string &name = entry.members [m].first;
            const RiJson &v = entry.members [m].second;
            if ( name.empty () || name [0] == '_' || name == "remove" ) continue;
            char buf [32]; snprintf ( buf, sizeof ( buf ), " line %d", v.line );
            if ( v.IsNull () ) { tk.erase ( name ); continue; }           // back to the C++ text
            TextValue tv;
            tv.base = ( layer == 0 );
            bool ok = true;
            if ( v.IsString () ) tv.variants.push_back ( RiUtf8ToLatin1 ( v.string ) );
            else if ( v.IsArray () && !v.items.empty () ) {
                tv.list = true;
                for ( size_t i = 0; i < v.items.size () && ok; ++i ) {
                    if ( v.items [i].IsString () ) tv.variants.push_back ( RiUtf8ToLatin1 ( v.items [i].string ) );
                    else ok = false;
                }
            }
            else ok = false;
            if ( !ok ) { Warn ( source + buf + ": '" + kind + "." + name + "' must be a string or a non-empty array of strings (skipped)" ); continue; }
            tk [name] = tv;
        }
    }
}

const TextValue *Find ( const std::string &kind, const std::string &name )
{
    std::map<std::string, TextKind>::const_iterator k = g_kinds.find ( kind );
    if ( k == g_kinds.end () ) return NULL;
    TextKind::const_iterator v = k->second.find ( name );
    return v == k->second.end () ? NULL : &v->second;
}

bool IsField ( const char *name )
{
    for ( int i = 0; i < kNumFields; ++i ) if ( strcmp ( kFields [i], name ) == 0 ) return true;
    return false;
}

std::string EntryId ( const std::string &kind, const std::string &name, const TextValue &tv, int index )
{
    std::string id = kind + "." + name;
    if ( tv.list ) { char buf [16]; snprintf ( buf, sizeof ( buf ), ".%d", index ); id += buf; }
    return id;
}

}

// ---- loading -------------------------------------------------------------------

int RiNewsTextLoad ()
{
    if ( !g_loaded ) {
        g_loaded = true;
        g_kinds.clear ();
        RiForEachDataFile ( "data/newstexts/", LoadFile, NULL );
    }
    return (int) g_kinds.size ();
}

void RiNewsTextReload ()
{
    g_loaded = false;
    g_warned.clear ();
    RiNewsTextLoad ();
}

bool RiNewsTextFromCode ()
{
    if ( g_force >= 0 ) return g_force == 1;
    const char *env = getenv ( "RI_NEWSTEXT_FROM_CODE" );
    return env && strcmp ( env, "1" ) == 0;
}

void RiNewsTextForce ( int mode ) { g_force = mode < 0 ? -1 : mode ? 1 : 0; }

bool RiNewsTextOverride ( const char *kind, const char *name, int index, const char *text )
{
    RiNewsTextLoad ();
    std::map<std::string, TextKind>::iterator k = g_kinds.find ( kind ? kind : "" );
    if ( k == g_kinds.end () ) return false;
    TextKind::iterator v = k->second.find ( name ? name : "" );
    if ( v == k->second.end () ) return false;
    if ( index < 0 ) { v->second.variants.assign ( 1, text ? text : "" ); v->second.list = false; }
    else if ( index < (int) v->second.variants.size () ) v->second.variants [index] = text ? text : "";
    else return false;
    v->second.base = false;
    return true;
}

void RiNewsTextCoverageReset () { g_used.clear (); }

void RiNewsTextCoverage ( int &used, int &total, std::string &unused )
{
    RiNewsTextLoad ();
    used = total = 0;
    unused.clear ();
    for ( std::map<std::string, TextKind>::const_iterator k = g_kinds.begin (); k != g_kinds.end (); ++k ) {
        for ( TextKind::const_iterator v = k->second.begin (); v != k->second.end (); ++v ) {
            for ( size_t i = 0; i < v->second.variants.size (); ++i ) {
                std::string id = EntryId ( k->first, v->first, v->second, (int) i );
                ++total;
                if ( g_used.count ( id ) ) ++used;
                else unused += ( unused.empty () ? "" : "," ) + id;
            }
        }
    }
}

std::string RiNewsTextReport ()
{
    RiNewsTextLoad ();
    char buf [192];
    snprintf ( buf, sizeof ( buf ), "kinds=%d from_code=%d applied=%d fallbacks=%d nodata=%d kept=%d code_runs=%d\n", (int) g_kinds.size (),
               RiNewsTextFromCode () ? 1 : 0, g_applied, g_fallbacks, g_nodata, g_kept, g_fromcode );
    std::string out = buf;
    for ( std::map<std::string, TextKind>::const_iterator k = g_kinds.begin (); k != g_kinds.end (); ++k ) {
        out += "kind|" + k->first;
        for ( TextKind::const_iterator v = k->second.begin (); v != k->second.end (); ++v ) {
            snprintf ( buf, sizeof ( buf ), "|%s%s=%d%s", IsField ( v->first.c_str () ) ? "" : "part:", v->first.c_str (),
                       (int) v->second.variants.size (), v->second.base ? "" : "*" );
            out += buf;
        }
        out += "\n";
    }
    return out;
}

// ---- rendering -----------------------------------------------------------------

RiNewsText::RiNewsText ( const char *newkind ) : kind ( newkind ? newkind : "" ) {}

void RiNewsText::Set ( const char *token, const char *value )
{
    tokens.push_back ( std::make_pair ( std::string ( token ? token : "" ), std::string ( value ? value : "" ) ) );
}

void RiNewsText::Set ( const char *token, int value )
{
    char buf [24];
    snprintf ( buf, sizeof ( buf ), "%d", value );
    Set ( token, buf );
}

void RiNewsText::Pick ( const char *name, int index )
{
    picks.push_back ( std::make_pair ( std::string ( name ? name : "" ), index ) );
}

bool RiNewsText::PickOf ( const std::string &name, int &index ) const
{
    for ( size_t i = picks.size (); i-- > 0; ) if ( picks [i].first == name ) { index = picks [i].second; return true; }
    return false;
}

bool RiNewsText::Render ( const std::string &name, int depth, std::string &out, std::string &why, State &st ) const
{
    const TextValue *tv = Find ( kind, name );
    if ( !tv ) { why = "no text '" + name + "'"; return false; }
    int index = 0;
    bool given = PickOf ( name, index );
    if ( given && index < 0 ) { out.clear (); return true; }               // the C++ wrote nothing here
    if ( tv->list ) {
        if ( !given ) { why = "'" + name + "' is a list but the code picks no entry"; return false; }
        if ( index >= (int) tv->variants.size () ) {
            char buf [96]; snprintf ( buf, sizeof ( buf ), "'%s' has %d entries, the code picked entry %d", name.c_str (),
                                      (int) tv->variants.size (), index + 1 );
            why = buf;
            return false;
        }
    }
    else index = 0;                                                         // one text for every choice
    std::string key = "news.text." + kind + "." + name;
    if ( tv->list ) { char buf [16]; snprintf ( buf, sizeof ( buf ), ".%d", index ); key += buf; }
    if ( !tv->base ) st.allbase = false;
    if ( UtHasTranslation ( key.c_str () ) ) st.translated = true;
    if ( st.record ) g_used.insert ( EntryId ( kind, name, *tv, index ) );
    const char *text = st.translate ? UT ( key.c_str (), tv->variants [index].c_str () ) : tv->variants [index].c_str ();
    return Expand ( text, depth, out, why, st );
}

bool RiNewsText::Expand ( const std::string &text, int depth, std::string &out, std::string &why, State &st ) const
{
    out.clear ();
    for ( size_t i = 0; i < text.size (); ++i ) {
        char c = text [i];
        if ( c == '{' && i + 1 < text.size () && text [i + 1] == '{' ) { out += '{'; ++i; continue; }
        if ( c == '}' && i + 1 < text.size () && text [i + 1] == '}' ) { out += '}'; ++i; continue; }
        if ( c != '{' ) { out += c; continue; }
        size_t end = text.find ( '}', i + 1 );
        if ( end == std::string::npos ) { out += c; continue; }
        std::string name = text.substr ( i + 1, end - i - 1 );
        bool found = false;
        for ( size_t t = tokens.size (); t-- > 0; ) {
            if ( tokens [t].first == name ) { out += tokens [t].second; found = true; break; }
        }
        if ( !found ) {
            if ( depth >= 4 || IsField ( name.c_str () ) || !Find ( kind, name ) ) { why = "unknown token {" + name + "}"; return false; }
            std::string part;
            if ( !Render ( name, depth + 1, part, why, st ) ) return false;
            out += part;
        }
        i = end;
    }
    return true;
}

bool RiNewsText::Field ( const char *field, std::string &out, std::string &why ) const
{
    RiNewsTextLoad ();
    if ( RiNewsTextFromCode () ) { why = "RI_NEWSTEXT_FROM_CODE"; return false; }
    if ( !Find ( kind, field ) ) { why = "no data"; return false; }
    const char *loc = UtGetLocale ();
    if ( loc && strcmp ( loc, UT_ENGLISH ) != 0 ) {
        // First without translating: which pieces are used, are they the base game's, has the locale its own text?
        State probe;
        probe.translate = false;
        if ( Render ( field, 0, out, why, probe ) && !probe.translated && probe.allbase ) {
            why = "kept for the locale";            // the C++ text carries the world.news.* translations (and qps)
            return false;
        }
    }
    State st;
    if ( !Render ( field, 0, out, why, st ) ) return false;
    State rec;                                      // the same render once more, now noting which entries were used
    rec.record = true;
    std::string again, ignore;
    Render ( field, 0, again, ignore, rec );
    return true;
}

int RiNewsText::Apply ( News *news )
{
    if ( !news ) return 0;
    if ( RiNewsTextFromCode () ) { ++g_fromcode; return 0; }
    RiNewsTextLoad ();
    if ( g_kinds.find ( kind ) == g_kinds.end () ) {
        // No data for this story at all (file missing, kind removed by a mod): the C++ text, said once.
        ++g_nodata;
        if ( g_warned.insert ( kind ).second ) Warn ( "newstexts: " + kind + ": no data; using the built-in text" );
        return 0;
    }
    int replaced = 0;
    for ( int f = 0; f < kNumFields; ++f ) {
        const char *field = kFields [f];
        if ( !Find ( kind, field ) ) continue;              // a field set to null by a mod: the C++ text
        std::string text, why;
        if ( !Field ( field, text, why ) ) {
            if ( why == "kept for the locale" ) { ++g_kept; continue; }
            ++g_fallbacks;
            std::string id = kind + "." + field;
            if ( g_warned.insert ( id ).second ) Warn ( "newstexts: " + id + ": " + why + "; using the built-in text" );
            continue;
        }
        if ( f == 0 ) news->SetHeadline ( text.c_str () );
        else {
            std::vector<char> buf ( text.begin (), text.end () );
            buf.push_back ( '\0' );
            news->SetDetails ( &buf [0] );
        }
        ++replaced;
        ++g_applied;
    }
    return replaced;
}
