// ReImagined (phase 2, mission texts): contract text of the vanilla mission kinds from
// data/missiontexts/*.json. See missiontext.h; format in docs/reimagined/MODDING.md ("Mission texts").

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "world/company/mission.h"

#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/localization/localization.h"
#include "reimagined/missions/missiontext.h"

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
int  g_applied = 0, g_fallbacks = 0, g_kept = 0, g_fromcode = 0;
std::set<std::string> g_warned;                 // kind.field: warn about a fallback once per run

const char *kFields [] = { "description", "details", "fulldetails", "whysomuchmoney", "howsecure", "whoisthetarget" };
const int kNumFields = 6;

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
            Warn ( source + buf + ": mission text '" + kind + "' must be an object (skipped)" );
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

}

// ---- loading -------------------------------------------------------------------

int RiMissionTextLoad ()
{
    if ( !g_loaded ) {
        g_loaded = true;
        g_kinds.clear ();
        RiForEachDataFile ( "data/missiontexts/", LoadFile, NULL );
    }
    return (int) g_kinds.size ();
}

void RiMissionTextReload ()
{
    g_loaded = false;
    g_warned.clear ();
    RiMissionTextLoad ();
}

bool RiMissionTextFromCode ()
{
    if ( g_force >= 0 ) return g_force == 1;
    const char *env = getenv ( "RI_MISSIONTEXT_FROM_CODE" );
    return env && strcmp ( env, "1" ) == 0;
}

void RiMissionTextForce ( int mode ) { g_force = mode < 0 ? -1 : mode ? 1 : 0; }

bool RiMissionTextOverride ( const char *kind, const char *name, int index, const char *text )
{
    RiMissionTextLoad ();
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

std::string RiMissionTextReport ()
{
    RiMissionTextLoad ();
    char buf [160];
    snprintf ( buf, sizeof ( buf ), "kinds=%d from_code=%d applied=%d fallbacks=%d kept=%d code_runs=%d\n", (int) g_kinds.size (),
               RiMissionTextFromCode () ? 1 : 0, g_applied, g_fallbacks, g_kept, g_fromcode );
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

RiMissionText::RiMissionText ( const char *newkind ) : kind ( newkind ? newkind : "" ) {}

void RiMissionText::Set ( const char *token, const char *value )
{
    tokens.push_back ( std::make_pair ( std::string ( token ? token : "" ), std::string ( value ? value : "" ) ) );
}

void RiMissionText::Set ( const char *token, int value )
{
    char buf [24];
    snprintf ( buf, sizeof ( buf ), "%d", value );
    Set ( token, buf );
}

void RiMissionText::Pick ( const char *name, int index )
{
    picks.push_back ( std::make_pair ( std::string ( name ? name : "" ), index ) );
}

bool RiMissionText::PickOf ( const std::string &name, int &index ) const
{
    for ( size_t i = picks.size (); i-- > 0; ) if ( picks [i].first == name ) { index = picks [i].second; return true; }
    return false;
}

bool RiMissionText::Render ( const std::string &name, int depth, std::string &out, std::string &why, State &st ) const
{
    const TextValue *tv = Find ( kind, name );
    if ( !tv ) { why = "no text '" + name + "'"; return false; }
    int index = 0;
    bool given = PickOf ( name, index );
    if ( given && index < 0 ) { out.clear (); return true; }               // a part the C++ left out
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
    std::string key = "missions.text." + kind + "." + name;
    if ( tv->list ) { char buf [16]; snprintf ( buf, sizeof ( buf ), ".%d", index ); key += buf; }
    if ( !tv->base ) st.allbase = false;
    if ( UtHasTranslation ( key.c_str () ) ) st.translated = true;
    const char *text = st.translate ? UT ( key.c_str (), tv->variants [index].c_str () ) : tv->variants [index].c_str ();
    return Expand ( text, depth, out, why, st );
}

bool RiMissionText::Expand ( const std::string &text, int depth, std::string &out, std::string &why, State &st ) const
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

bool RiMissionText::Field ( const char *field, std::string &out, std::string &why ) const
{
    RiMissionTextLoad ();
    if ( RiMissionTextFromCode () ) { why = "RI_MISSIONTEXT_FROM_CODE"; return false; }
    if ( !Find ( kind, field ) ) { why = "no data"; return false; }
    const char *loc = UtGetLocale ();
    if ( loc && strcmp ( loc, UT_ENGLISH ) != 0 ) {
        // First without translating: which pieces are used, are they the base game's, has the locale its own text?
        State probe;
        probe.translate = false;
        if ( Render ( field, 0, out, why, probe ) && !probe.translated && probe.allbase ) {
            why = "kept for the locale";            // the C++ text carries the missions.gen.* translations (and qps)
            return false;
        }
    }
    State st;
    return Render ( field, 0, out, why, st );
}

int RiMissionText::Apply ( Mission *m )
{
    if ( !m ) return 0;
    if ( RiMissionTextFromCode () ) { ++g_fromcode; return 0; }
    RiMissionTextLoad ();
    int replaced = 0;
    for ( int f = 0; f < kNumFields; ++f ) {
        const char *field = kFields [f];
        if ( !Find ( kind, field ) ) continue;
        if ( f == 3 && !m->GetWhySoMuchMoney () ) continue;           // only where the C++ asked the question
        if ( f == 4 && !m->GetHowSecure () ) continue;
        if ( f == 5 && !m->GetWhoIsTheTarget () ) continue;
        std::string text, why;
        if ( !Field ( field, text, why ) ) {
            if ( why == "kept for the locale" ) { ++g_kept; continue; }
            ++g_fallbacks;
            std::string id = kind + "." + field;
            if ( g_warned.insert ( id ).second ) Warn ( "missiontexts: " + id + ": " + why + "; using the built-in text" );
            continue;
        }
        std::vector<char> buf ( text.begin (), text.end () );
        buf.push_back ( '\0' );
        switch ( f ) {
            case 0: m->SetDescription    ( &buf [0] ); break;
            case 1: m->SetDetails        ( &buf [0] ); break;
            case 2: m->SetFullDetails    ( &buf [0] ); break;
            case 3: m->SetWhySoMuchMoney ( &buf [0] ); break;
            case 4: m->SetHowSecure      ( &buf [0] ); break;
            case 5: m->SetWhoIsTheTarget ( &buf [0] ); break;
        }
        ++replaced;
        ++g_applied;
    }
    return replaced;
}
