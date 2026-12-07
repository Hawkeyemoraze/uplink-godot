// ReImagined (phase 2, people): people and agent generation from data/people/*.json.
// See peopledata.h; format in docs/reimagined/MODDING.md ("People and agents").
//
// Every data function below is a copy of its C++ original (WorldGenerator::GeneratePerson /
// GenerateAgent, NameGenerator::GeneratePersonName / GenerateAgentAlias / LoadNames,
// RecordGenerator::GenerateRecord_*) with the tables, texts and ranges read from data. The random
// numbers are drawn in exactly the same order (tools/ci/people-parity.sh checks it), so keep the two
// in step when either changes.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <set>
#include <string>
#include <vector>

#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/person.h"
#include "world/agent.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/bankaccount.h"
#include "world/computer/recordbank.h"

#include "world/generator/worldgenerator.h"
#include "world/generator/recordgenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/world/worlddata.h"
#include "reimagined/world/peopledata.h"

// NameGenerator's lists are protected; it names RiPeopleNames a friend (namegenerator.h).
LList<char *> *RiPeopleNames::List ( const std::string &which )
{
    if ( which == "forenames" )     return &NameGenerator::fornames;
    if ( which == "surnames" )      return &NameGenerator::surnames;
    if ( which == "agent_handles" ) return &NameGenerator::agentaliases;
    return NULL;
}

void RiPeopleNames::Load () { NameGenerator::LoadNames (); }

namespace {

// ---- the parsed data -----------------------------------------------------------------

struct Dist { float normal, range; Dist () : normal ( 0 ), range ( 0 ) {} };      // RandomNormalNumber ( normal, range )

struct NameList
{
    bool given;                         // the section has this list
    std::string file;                   // read like the 2001 loader
    std::vector<std::string> list;      // or these
    bool inline_list;
    std::vector<std::string> add;       // appended
    NameList () : given ( false ), inline_list ( false ) {}
};

struct Names { bool ok; NameList lists [3]; std::string format; Names () : ok ( false ) {} };
const char *kLists [3] = { "forenames", "surnames", "agent_handles" };

struct PersonSec
{
    bool ok;
    Dist age;
    int photo_count, voice_count, voice_first;
    Dist rating;                        // agents only
    PersonSec () : ok ( false ), photo_count ( 1 ), voice_count ( 1 ), voice_first ( 1 ) {}
};

struct SocSec
{
    bool ok;
    std::string dob;                    // {day} {month} {year}
    int day, month, year, number_base, number_random;
    std::vector<std::string> marital, personal;
    SocSec () : ok ( false ), day ( 1 ), month ( 1 ), year ( 0 ), number_base ( 0 ), number_random ( 1 ) {}
};

struct CrimTable
{
    int chance, age_divide, rating_times, random;
    Dist roll;
    std::vector<std::string> convictions;   // by roll; "" = no conviction
    CrimTable () : chance ( 0 ), age_divide ( 0 ), rating_times ( 0 ), random ( 1 ) {}
};

struct CrimSec { bool ok; std::string none; CrimTable person, agent; CrimSec () : ok ( false ) {} };

struct AcadSec
{
    bool ok;
    std::string none;
    Dist brains;
    int iq_offset;
    int college_min_age, per_brains;
    std::vector<std::string> college_subjects, grades;
    std::string college_line;           // {subject} {grade}
    int uni_min_age, uni_brains_above;
    std::vector<std::string> uni_subjects;
    std::string uni_text;               // {subject} {class}
    int other_min_age, other_brains_above;
    std::vector<std::string> qualifications;
    AcadSec () : ok ( false ), iq_offset ( 0 ), college_min_age ( 0 ), per_brains ( 1 ), uni_min_age ( 0 ), uni_brains_above ( 0 ),
                 other_min_age ( 0 ), other_brains_above ( 0 ) {}
};

struct FinSec { bool ok; Dist situation; FinSec () : ok ( false ) {} };

struct PlayerRec { std::string computer; std::vector<std::pair<std::string, std::string> > fields; };
struct PlayerSec { bool ok; PlayerRec recs [3]; PlayerSec () : ok ( false ) {} };
const char *kPlayerRecs [3] = { "social_security", "criminal", "academic" };
const char *kPlayerComputers [3] = { "International Social Security Database", "Global Criminal Database", "International Academic Database" };

const char *kSections [] = { "names", "person", "agent", "social_security", "criminal", "academic", "financial", "player" };
const int kNumSections = 8;

RiJson    g_json;                       // merged "people" object
bool      g_loaded = false;
bool      g_any = false;                // any data/people file had a "people" object
int       g_force = -1;
Names     g_names;
PersonSec g_person, g_agent;
SocSec    g_soc;
CrimSec   g_crim;
AcadSec   g_acad;
FinSec    g_fin;
PlayerSec g_player;
std::set<std::string> g_warned;
int g_built_people = 0, g_built_agents = 0, g_built_records = 0, g_built_player = 0, g_built_lists = 0;

void Warn ( const std::string &msg ) { printf ( "DATA : people: %s\n", msg.c_str () ); }

void WarnOnce ( const std::string &key, const std::string &msg )
{
    if ( g_warned.count ( key ) ) return;
    g_warned.insert ( key );
    Warn ( msg );
}

std::string L1 ( const std::string &s ) { return RiUtf8ToLatin1 ( s ); }
char *Ch ( const std::string &s ) { return (char *) s.c_str (); }

// ---- merging: two levels, section by section and field by field ------------------------------

void Patch ( RiJson &dst, const RiJson &src )
{
    for ( size_t i = 0; i < src.members.size (); ++i ) {
        const std::string &name = src.members [i].first;
        bool found = false;
        for ( size_t k = 0; k < dst.members.size (); ++k )
            if ( dst.members [k].first == name ) { dst.members [k].second = src.members [i].second; found = true; break; }
        if ( !found ) dst.members.push_back ( src.members [i] );
    }
}

void LoadFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    const RiJson *p = root.Get ( "people" );
    if ( !p ) return;
    if ( !p->IsObject () ) { Warn ( source + ": \"people\" must be an object (skipped)" ); return; }
    g_any = true;
    if ( !g_json.IsObject () ) g_json = RiJson::Object ();
    for ( size_t i = 0; i < p->members.size (); ++i ) {
        const std::string &name = p->members [i].first;
        const RiJson &v = p->members [i].second;
        if ( name.empty () || name [0] == '_' ) continue;
        bool remove = v.IsNull () || ( v.IsObject () && v.GetBool ( "remove", false ) );
        if ( remove ) { g_json.Remove ( name.c_str () ); continue; }
        RiJson *have = g_json.GetMutable ( name.c_str () );
        if ( have && have->IsObject () && v.IsObject () ) Patch ( *have, v );
        else g_json.Set ( name.c_str (), v );
    }
}

// ---- parsing helpers (each returns false and fills 'why' on a bad value) -----------------------

bool GetInt ( const RiJson &j, const char *key, int &out, std::string &why )
{
    const RiJson *v = j.Get ( key );
    if ( !v || !v->IsNumber () ) { why = std::string ( "\"" ) + key + "\" must be a number"; return false; }
    out = (int) v->number;
    return true;
}

bool GetDist ( const RiJson &j, const char *key, Dist &out, std::string &why )
{
    const RiJson *v = j.Get ( key );
    if ( !v || !v->IsObject () ) { why = std::string ( "\"" ) + key + "\" must be { \"normal\": n, \"range\": r }"; return false; }
    const RiJson *n = v->Get ( "normal" ), *r = v->Get ( "range" );
    if ( !n || !n->IsNumber () || !r || !r->IsNumber () ) { why = std::string ( "\"" ) + key + "\" must be { \"normal\": n, \"range\": r }"; return false; }
    out.normal = (float) n->number;
    out.range = (float) r->number;
    return true;
}

// A list of strings. allow_empty_items: "" entries are fine (conviction rolls with no conviction).
bool GetList ( const RiJson &j, const char *key, std::vector<std::string> &out, std::string &why, bool allow_empty_items = false )
{
    const RiJson *v = j.Get ( key );
    out.clear ();
    bool ok = v && v->IsArray () && !v->items.empty ();
    for ( size_t i = 0; ok && i < v->items.size (); ++i ) {
        if ( !v->items [i].IsString () || ( !allow_empty_items && v->items [i].string.empty () ) ) ok = false;
        else out.push_back ( L1 ( v->items [i].string ) );
    }
    if ( !ok ) { why = std::string ( "\"" ) + key + "\" must be a non-empty array of " + ( allow_empty_items ? "strings" : "non-empty strings" ); out.clear (); }
    return ok;
}

// Every {token} of 'text' must be one of 'allowed' ({{ and }} are literal braces).
bool CheckTokens ( const std::string &text, const char *const *allowed, std::string &why )
{
    for ( size_t i = 0; i < text.size (); ++i ) {
        if ( text [i] == '{' && i + 1 < text.size () && text [i + 1] == '{' ) { ++i; continue; }
        if ( text [i] == '}' && i + 1 < text.size () && text [i + 1] == '}' ) { ++i; continue; }
        if ( text [i] != '{' ) continue;
        size_t e = text.find ( '}', i );
        if ( e == std::string::npos ) { why = "unclosed { in \"" + text + "\""; return false; }
        std::string tok = text.substr ( i + 1, e - i - 1 );
        bool known = false;
        for ( int a = 0; allowed [a]; ++a ) if ( tok == allowed [a] ) known = true;
        if ( !known ) { why = "unknown token {" + tok + "} in \"" + text + "\""; return false; }
        i = e;
    }
    return true;
}

bool GetText ( const RiJson &j, const char *key, std::string &out, const char *const *allowed, std::string &why )
{
    const RiJson *v = j.Get ( key );
    if ( !v || !v->IsString () ) { why = std::string ( "\"" ) + key + "\" must be a string"; return false; }
    out = L1 ( v->string );
    return CheckTokens ( out, allowed, why );
}

std::string Fill ( const std::string &text, const char *const *names, const std::string *values )
{
    std::string out;
    for ( size_t i = 0; i < text.size (); ++i ) {
        if ( ( text [i] == '{' || text [i] == '}' ) && i + 1 < text.size () && text [i + 1] == text [i] ) { out += text [i]; ++i; continue; }
        if ( text [i] == '{' ) {
            size_t e = text.find ( '}', i );
            if ( e != std::string::npos ) {
                std::string tok = text.substr ( i + 1, e - i - 1 );
                for ( int a = 0; names [a]; ++a ) if ( tok == names [a] ) { out += values [a]; break; }
                i = e;
                continue;
            }
        }
        out += text [i];
    }
    return out;
}

std::string IntStr ( int n ) { char b [24]; snprintf ( b, sizeof b, "%d", n ); return b; }

const char *const kNoTokens [] = { NULL };
const char *const kNameTokens [] = { "forename", "surname", NULL };
const char *const kDobTokens [] = { "day", "month", "year", NULL };
const char *const kCollegeTokens [] = { "subject", "grade", NULL };
const char *const kUniTokens [] = { "subject", "class", NULL };

// ---- the sections ------------------------------------------------------------------------------

bool ParseNames ( const RiJson &s, std::string &why )
{
    if ( !GetText ( s, "format", g_names.format, kNameTokens, why ) ) return false;
    for ( int i = 0; i < 3; ++i ) {
        NameList &nl = g_names.lists [i];
        nl = NameList ();
        const RiJson *v = s.Get ( kLists [i] );
        if ( !v ) continue;                                  // that list comes from the C++ loader
        if ( !v->IsObject () ) { why = std::string ( "\"" ) + kLists [i] + "\" must be an object"; return false; }
        if ( v->Has ( "list" ) ) {
            if ( !GetList ( *v, "list", nl.list, why ) ) { why = std::string ( kLists [i] ) + ": " + why; return false; }
            nl.inline_list = true;
        }
        else if ( v->Has ( "file" ) ) {
            const RiJson *f = v->Get ( "file" );
            if ( !f->IsString () || f->string.empty () ) { why = std::string ( kLists [i] ) + ": \"file\" must be a file name"; return false; }
            nl.file = f->string;
        }
        else { why = std::string ( kLists [i] ) + " needs \"file\" or \"list\""; return false; }
        if ( v->Has ( "add" ) && !GetList ( *v, "add", nl.add, why ) ) { why = std::string ( kLists [i] ) + ": " + why; return false; }
        nl.given = true;
    }
    return true;
}

bool ParsePerson ( const RiJson &s, PersonSec &p, bool agent, std::string &why )
{
    if ( !GetDist ( s, "age", p.age, why ) ) return false;
    const RiJson *photo = s.Get ( "photo" ), *voice = s.Get ( "voice" );
    if ( !photo || !photo->IsObject () || !GetInt ( *photo, "count", p.photo_count, why ) ) { why = "\"photo\" must be { \"count\": n }"; return false; }
    if ( !voice || !voice->IsObject () || !GetInt ( *voice, "count", p.voice_count, why ) || !GetInt ( *voice, "first", p.voice_first, why ) ) {
        why = "\"voice\" must be { \"count\": n, \"first\": n }"; return false;
    }
    if ( p.photo_count < 1 || p.voice_count < 1 ) { why = "photo and voice counts must be at least 1"; return false; }
    if ( agent && !GetDist ( s, "uplink_rating", p.rating, why ) ) return false;
    return true;
}

bool ParseSoc ( const RiJson &s, std::string &why )
{
    SocSec &c = g_soc;
    if ( !GetText ( s, "dob", c.dob, kDobTokens, why ) || !GetInt ( s, "dob_day", c.day, why ) || !GetInt ( s, "dob_month", c.month, why ) ||
         !GetInt ( s, "dob_year", c.year, why ) ) return false;
    const RiJson *n = s.Get ( "number" );
    if ( !n || !n->IsObject () || !GetInt ( *n, "base", c.number_base, why ) || !GetInt ( *n, "random", c.number_random, why ) ) {
        why = "\"number\" must be { \"base\": n, \"random\": n }"; return false;
    }
    return GetList ( s, "marital_status", c.marital, why ) && GetList ( s, "personal_status", c.personal, why );
}

bool ParseCrimTable ( const RiJson *t, const char *name, CrimTable &c, std::string &why )
{
    if ( !t || !t->IsObject () ) { why = std::string ( "\"" ) + name + "\" must be an object"; return false; }
    const RiJson *count = t->Get ( "count" );
    if ( !GetInt ( *t, "chance", c.chance, why ) || !GetDist ( *t, "roll", c.roll, why ) || !GetList ( *t, "convictions", c.convictions, why, true ) ) {
        why = std::string ( name ) + ": " + why; return false;
    }
    if ( !count || !count->IsObject () ) { why = std::string ( name ) + ": \"count\" must be an object"; return false; }
    c.age_divide = count->GetInt ( "age_divide", 0 );
    c.rating_times = count->GetInt ( "rating", 0 );
    c.random = count->GetInt ( "random", 1 );
    if ( c.age_divide < 0 ) { why = std::string ( name ) + ": \"age_divide\" must not be negative"; return false; }
    return true;
}

bool ParseCrim ( const RiJson &s, std::string &why )
{
    if ( !GetText ( s, "none", g_crim.none, kNoTokens, why ) ) return false;
    return ParseCrimTable ( s.Get ( "person" ), "person", g_crim.person, why ) && ParseCrimTable ( s.Get ( "agent" ), "agent", g_crim.agent, why );
}

bool ParseAcad ( const RiJson &s, std::string &why )
{
    AcadSec &a = g_acad;
    if ( !GetText ( s, "none", a.none, kNoTokens, why ) || !GetDist ( s, "brains", a.brains, why ) || !GetInt ( s, "iq_offset", a.iq_offset, why ) ) return false;
    const RiJson *col = s.Get ( "college" ), *uni = s.Get ( "university" ), *oth = s.Get ( "other" );
    if ( !col || !col->IsObject () || !uni || !uni->IsObject () || !oth || !oth->IsObject () ) { why = "\"college\", \"university\" and \"other\" must be objects"; return false; }
    if ( !GetInt ( *col, "min_age", a.college_min_age, why ) || !GetInt ( *col, "per_brains", a.per_brains, why ) ||
         !GetList ( *col, "subjects", a.college_subjects, why ) || !GetList ( *col, "grades", a.grades, why ) ||
         !GetText ( *col, "line", a.college_line, kCollegeTokens, why ) ) { why = "college: " + why; return false; }
    if ( a.per_brains < 1 ) { why = "college: \"per_brains\" must be at least 1"; return false; }
    if ( !GetInt ( *uni, "min_age", a.uni_min_age, why ) || !GetInt ( *uni, "brains_above", a.uni_brains_above, why ) ||
         !GetList ( *uni, "subjects", a.uni_subjects, why ) || !GetText ( *uni, "text", a.uni_text, kUniTokens, why ) ) { why = "university: " + why; return false; }
    if ( !GetInt ( *oth, "min_age", a.other_min_age, why ) || !GetInt ( *oth, "brains_above", a.other_brains_above, why ) ||
         !GetList ( *oth, "qualifications", a.qualifications, why ) ) { why = "other: " + why; return false; }
    return true;
}

bool ParseFin ( const RiJson &s, std::string &why ) { return GetDist ( s, "situation", g_fin.situation, why ); }

bool ParsePlayer ( const RiJson &s, std::string &why )
{
    for ( int i = 0; i < 3; ++i ) {
        PlayerRec &r = g_player.recs [i];
        r.computer = kPlayerComputers [i];
        r.fields.clear ();
        const RiJson *v = s.Get ( kPlayerRecs [i] );
        if ( !v || !v->IsObject () || v->members.empty () ) { why = std::string ( "\"" ) + kPlayerRecs [i] + "\" must be an object of record fields"; return false; }
        for ( size_t m = 0; m < v->members.size (); ++m ) {
            if ( !v->members [m].second.IsString () ) { why = std::string ( kPlayerRecs [i] ) + "." + v->members [m].first + " must be a string"; return false; }
            r.fields.push_back ( std::make_pair ( L1 ( v->members [m].first ), L1 ( v->members [m].second.string ) ) );
        }
    }
    return true;
}

bool *SectionOk ( int i )
{
    switch ( i ) {
        case 0: return &g_names.ok;   case 1: return &g_person.ok;  case 2: return &g_agent.ok;   case 3: return &g_soc.ok;
        case 4: return &g_crim.ok;    case 5: return &g_acad.ok;    case 6: return &g_fin.ok;     default: return &g_player.ok;
    }
}

void ParseAll ()
{
    for ( int i = 0; i < kNumSections; ++i ) {
        *SectionOk ( i ) = false;
        const RiJson *s = g_json.IsObject () ? g_json.Get ( kSections [i] ) : NULL;
        if ( !s ) continue;
        std::string why;
        bool ok = s->IsObject ();
        if ( !ok ) why = "must be an object";
        else switch ( i ) {
            case 0: ok = ParseNames ( *s, why ); break;
            case 1: ok = ParsePerson ( *s, g_person, false, why ); break;
            case 2: ok = ParsePerson ( *s, g_agent, true, why ); break;
            case 3: ok = ParseSoc ( *s, why ); break;
            case 4: ok = ParseCrim ( *s, why ); break;
            case 5: ok = ParseAcad ( *s, why ); break;
            case 6: ok = ParseFin ( *s, why ); break;
            default: ok = ParsePlayer ( *s, why ); break;
        }
        if ( ok ) *SectionOk ( i ) = true;
        else WarnOnce ( std::string ( "bad." ) + kSections [i], std::string ( "section \"" ) + kSections [i] + "\": " + why + " (the C++ is used for it)" );
    }
}

// The section is usable; otherwise one warning (the first time it is needed) and false.
bool Use ( int section )
{
    RiPeopleLoad ();
    if ( *SectionOk ( section ) ) return true;
    if ( !g_any ) WarnOnce ( "nodata", "no data/people/*.json with a \"people\" object; people come from the C++" );
    else if ( !g_json.Get ( kSections [section] ) )
        WarnOnce ( std::string ( "missing." ) + kSections [section], std::string ( "section \"" ) + kSections [section] + "\" is missing or removed (the C++ is used for it)" );
    return false;
}

// ---- names -------------------------------------------------------------------------------------

// The 2001 loader: fscanf ( "%s\n" ) until feof, then the last entry is dropped.
bool ReadNameFile ( const std::string &file, std::vector<std::string> &out )
{
    FILE *f = RsArchiveFileOpen ( Ch ( file ), (char *) "rt" );
    if ( !f ) return false;
    char word [128] = "";
    while ( !feof ( f ) ) {
        if ( fscanf ( f, "%127s\n", word ) != 1 ) out.push_back ( "" );   // as the original, an entry that is dropped below
        else out.push_back ( word );
    }
    if ( !out.empty () ) out.pop_back ();
    RsArchiveFileClose ( Ch ( file ), f );
    return true;
}

// The NameGenerator list after LoadNames (which fills it from data through RiPeopleLoadNames).
LList<char *> &NameList_ ( int i ) { return *RiPeopleNames::List ( kLists [i] ); }

std::string TakeName ( LList<char *> &list, int index, bool remove )
{
    char *s = list.ValidIndex ( index ) ? list.GetData ( index ) : NULL;
    std::string out = s ? s : "";
    if ( s && remove ) { delete [] s; list.RemoveData ( index ); }
    return out;
}

// NameGenerator::GeneratePersonName with the data format.
std::string PersonName ()
{
    if ( !Use ( 0 ) ) return NameGenerator::GeneratePersonName ();
    RiPeopleNames::Load ();
    LList<char *> &fl = NameList_ ( 0 ), &sl = NameList_ ( 1 );
    int index_f = NumberGenerator::RandomNumber ( fl.Size () );
    int index_s = NumberGenerator::RandomNumber ( sl.Size () );
    std::string values [2];
    values [0] = TakeName ( fl, index_f, false );
    values [1] = TakeName ( sl, index_s, true );
    std::string name = Fill ( g_names.format, kNameTokens, values );
    if ( name.size () > MAX_PERSONNAME - 1 ) name.resize ( MAX_PERSONNAME - 1 );     // as the C++ copy into name [MAX_PERSONNAME]
    return name;
}

// NameGenerator::GenerateAgentAlias (the handle list may come from data through LoadNames).
std::string AgentHandle ()
{
    RiPeopleNames::Load ();
    LList<char *> &hl = NameList_ ( 2 );
    int index = NumberGenerator::RandomNumber ( hl.Size () );
    std::string handle = TakeName ( hl, index, true );
    if ( handle.size () > SIZE_AGENT_HANDLE - 1 ) handle.resize ( SIZE_AGENT_HANDLE - 1 );
    return handle;
}

// ---- records -----------------------------------------------------------------------------------

// One entry of a list, drawn like the C++ switch on RandomNumber ( n ).
std::string TakeOne ( const std::vector<std::string> &list )
{
    int i = NumberGenerator::RandomNumber ( (int) list.size () );
    return i >= 0 && i < (int) list.size () ? list [i] : std::string ();
}

// Field names stay in the code: missions, record screens and the bot look records up by them.
void AddF ( Record *r, const char *name, const std::string &value ) { r->AddField ( (char *) name, value.c_str () ); }

void AddToComputer ( const char *computer, Record *rec, const char *sortfield )
{
    Computer *comp = game->GetWorld ()->GetComputer ( (char *) computer );
    if ( !comp ) { delete rec; return; }                // a world without it: nothing to add to
    comp->recordbank.AddRecordSorted ( rec, (char *) sortfield );
}

// RecordGenerator::GenerateRecord_SocialSecurity
void SocialSecurity ( const char *personname, int age )
{
    const SocSec &c = g_soc;
    // The same call as the C++ (one snprintf with both random numbers as arguments), so the compiler
    // evaluates the two RandomNumber calls in the same order.
    char dob [64];
    UplinkSnprintf ( dob, sizeof ( dob ), "%d - %d - %d", NumberGenerator::RandomNumber ( c.day ) + 1,
                                                           NumberGenerator::RandomNumber ( c.month ) + 1,
                                                           c.year - age );
    int d = 0, m = 0, y = 0;
    sscanf ( dob, "%d - %d - %d", &d, &m, &y );
    std::string values [3] = { IntStr ( d ), IntStr ( m ), IntStr ( y ) };
    std::string dobtext = Fill ( c.dob, kDobTokens, values );

    std::string socialsecurity = IntStr ( c.number_base + NumberGenerator::RandomNumber ( c.number_random ) );
    std::string marital = TakeOne ( c.marital );
    std::string personal = TakeOne ( c.personal );

    Record *soc = new Record ();
    AddF ( soc, RECORDBANK_NAME, personname );
    AddF ( soc, "Social Security", socialsecurity );
    AddF ( soc, "D.O.B", dobtext );
    AddF ( soc, "Marital Status", marital );
    AddF ( soc, "Personal Status", personal );
    AddToComputer ( "International Social Security Database", soc, "Social Security" );
}


// RecordGenerator::GenerateRecord_Criminal
void Criminal ( const char *personname, int age )
{
    Person *person = game->GetWorld ()->GetPerson ( (char *) personname );
    if ( !person ) return;
    // An ordinary person (Uplink rating 0) or an Uplink agent: the same steps, different tables.
    const CrimTable &t = person->rating.uplinkrating == 0 ? g_crim.person : g_crim.agent;
    std::string convictions;
    if ( NumberGenerator::RandomNumber ( 100 ) < t.chance ) {
        int numconv = 0;
        int numconvictions = ( t.age_divide > 0 ? age / t.age_divide : 0 ) + t.rating_times * person->rating.uplinkrating +
                             NumberGenerator::RandomNumber ( t.random );
        for ( int i = 0; i < numconvictions; ++i ) {
            int roll = (int) NumberGenerator::RandomNormalNumber ( t.roll.normal, t.roll.range );
            if ( roll >= 0 && roll < (int) t.convictions.size () && !t.convictions [roll].empty () ) {
                convictions += t.convictions [roll] + "\n";
                numconv++;
            }
        }
        if ( numconv == 0 ) convictions += g_crim.none;
    }
    else {
        convictions += g_crim.none;
    }

    Record *crim = new Record ();
    AddF ( crim, RECORDBANK_NAME, personname );
    AddF ( crim, "Convictions", convictions );
    AddToComputer ( "Global Criminal Database", crim, RECORDBANK_NAME );
}

// RecordGenerator::GenerateRecord_Academic
void Academic ( const char *personname, int age )
{
    const AcadSec &a = g_acad;
    int brains = (int) NumberGenerator::RandomNormalNumber ( a.brains.normal, a.brains.range );

    std::string collegequals, universityquals, otherquals;

    if ( age >= a.college_min_age ) {
        std::vector<std::string> possiblequals = a.college_subjects;
        int numquals = NumberGenerator::RandomNumber ( brains / a.per_brains );
        if ( numquals > 0 ) {
            for ( int i = 0; i < numquals; ++i ) {
                int thisqualindex = NumberGenerator::RandomNumber ( (int) possiblequals.size () );
                int grade = (int) ( 1 + NumberGenerator::RandomNormalNumber ( 100.0f - brains, 40.0f ) / 15 );
                if ( grade < 0 ) grade = 0;
                if ( grade > 6 ) grade = 6;
                if ( grade >= (int) a.grades.size () ) grade = (int) a.grades.size () - 1;
                if ( thisqualindex < 0 || thisqualindex >= (int) possiblequals.size () ) continue;     // a mod's list ran out
                std::string values [2] = { possiblequals [thisqualindex], a.grades [grade] };
                collegequals += Fill ( a.college_line, kCollegeTokens, values );
                possiblequals.erase ( possiblequals.begin () + thisqualindex );
            }
        }
        else {
            collegequals += a.none;
        }
    }
    else {
        collegequals += a.none;
    }

    if ( age >= a.uni_min_age && brains > a.uni_brains_above ) {
        std::string values [2];
        values [0] = TakeOne ( a.uni_subjects );
        values [1] = IntStr ( 1 + ( 100 - brains ) / 25 );
        universityquals += Fill ( a.uni_text, kUniTokens, values );
    }
    else {
        universityquals += a.none;
    }

    if ( age >= a.other_min_age && brains > a.other_brains_above ) otherquals += TakeOne ( a.qualifications );
    else otherquals += a.none;

    Record *rec = new Record ();
    AddF ( rec, RECORDBANK_NAME, personname );
    rec->AddField ( (char *) "IQ", brains + a.iq_offset );
    AddF ( rec, "College", collegequals );
    AddF ( rec, "University", universityquals );
    AddF ( rec, "Other", otherquals );
    AddToComputer ( "International Academic Database", rec, RECORDBANK_NAME );
}

// RecordGenerator::GenerateRecord_Financial
void Financial ( const char *personname, int age )
{
    Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
    if ( !comp || comp->GetOBJECTID () != OID_BANKCOMPUTER ) return;          // a world without banks
    BankComputer *bank = (BankComputer *) comp;

    int financial_situation = (int) NumberGenerator::RandomNormalNumber ( g_fin.situation.normal, g_fin.situation.range );

    int balance = (int) ( (financial_situation - 6) * NumberGenerator::RandomNormalNumber ( 1000, 500 ) );
    int loan = financial_situation < 10 ? (int) ( NumberGenerator::RandomNormalNumber ( 10.0f - financial_situation, 5.0f ) * 1000 ) : 0;
    loan = ( loan / 100 ) * 100;
    if ( loan < 0 )
        loan = 0;

    Person *person = game->GetWorld ()->GetPerson ( (char *) personname );
    if ( !person ) return;
    int accno = person->CreateNewAccount ( bank->ip, (char *) personname, NameGenerator::GeneratePassword (), balance, loan );
    person->rating.SetCreditRating ( financial_situation );

    char accno_s [16];
    UplinkSnprintf ( accno_s, sizeof ( accno_s ), "%d", accno );
    BankAccount *myaccount = bank->accounts.GetData ( accno_s );
    if ( !myaccount ) return;

    if ( myaccount->balance > 0 ) {
        Date transferdate;
        Date nomoredate;
        transferdate.SetDate ( &(game->GetWorld ()->date) );
        nomoredate.SetDate ( GAME_START_DATE );

        while ( transferdate.Before ( &nomoredate ) ) {
            BankComputer *target_bank = (BankComputer *) WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
            BankAccount  *target_acc = target_bank ? target_bank->GetRandomAccount () : NULL;
            if ( target_acc ) {
                if ( strcmp ( target_acc->name.c_str (), game->GetWorld ()->GetPlayer ()->handle.c_str () ) != 0 ) {      // no transfers to the player
                    if ( target_acc != myaccount ) {                                    // nor to my own account
                        int amount = (int) NumberGenerator::RandomNormalNumber ( myaccount->balance * 0.3f, myaccount->balance * 0.2f );
                        amount = int ( amount / 50 ) * 50;
                        if ( amount > 0 ) {
                            char source_data [128];
                            char target_data [128];
                            char s_amount [16];
                            UplinkSnprintf ( source_data, sizeof ( source_data ), "%s %d", target_bank->ip.c_str (), target_acc->accountnumber );
                            UplinkSnprintf ( target_data, sizeof ( target_data ), "%s %d", bank->ip.c_str (), myaccount->accountnumber );
                            UplinkSnprintf ( s_amount, sizeof ( s_amount ), "%d", amount );

                            AccessLog *source_log = new AccessLog ();
                            source_log->SetProperties ( &transferdate, bank->ip, person->name, LOG_NOTSUSPICIOUS, LOG_TYPE_TRANSFERTO );
                            source_log->SetData1 ( source_data );
                            source_log->SetData2 ( s_amount );
                            source_log->SetData3 ( person->name );
                            myaccount->log.AddLog ( source_log );

                            AccessLog *target_log = new AccessLog ();
                            target_log->SetProperties ( &transferdate, bank->ip, person->name, LOG_NOTSUSPICIOUS, LOG_TYPE_TRANSFERFROM );
                            target_log->SetData1 ( target_data );
                            target_log->SetData2 ( s_amount );
                            target_log->SetData3 ( person->name );
                            target_acc->log.AddLog ( target_log );
                        }
                    }
                }
            }
            transferdate.AdvanceDay ( NumberGenerator::RandomNumber ( 14 ) );
            transferdate.AdvanceHour ( NumberGenerator::RandomNumber ( 24 ) );
            transferdate.AdvanceMinute ( NumberGenerator::RandomNumber ( 60 ) );
        }
    }
}

// WorldGenerator::GeneratePerson / GenerateAgent after the name: the shared part.
void FillPerson ( Person *person, const std::string &name, Computer *comp, Computer *phone, int age, int photo, int voice )
{
    person->SetName ( name.c_str () );
    person->SetAge ( age );
    person->SetPhotoIndex ( photo );
    person->SetVoiceIndex ( voice );
    person->SetLocalHost ( comp->ip );
    person->SetRemoteHost ( comp->ip );
    person->SetPhoneNumber ( phone->ip );
}

} // namespace

// ---- public ----------------------------------------------------------------------------------

void RiPeopleLoad ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    g_json = RiJson ();
    g_any = false;
    RiForEachDataFile ( "data/people/", LoadFile, NULL );
    ParseAll ();
}

void RiPeopleReload ()
{
    g_loaded = false;
    g_warned.clear ();
    RiPeopleLoad ();
}

bool RiPeopleFromCode ()
{
    if ( g_force >= 0 ) return g_force == 1;
    const char *env = getenv ( "RI_PEOPLE_FROM_CODE" );
    return env && strcmp ( env, "1" ) == 0;
}

void RiPeopleForce ( int mode ) { g_force = mode < 0 ? -1 : mode ? 1 : 0; }

bool RiPeopleLoadNames ( const char *which, LList<char *> &list )
{
    if ( RiPeopleFromCode () || !Use ( 0 ) ) return false;
    int i = 0;
    while ( i < 3 && strcmp ( kLists [i], which ) != 0 ) ++i;
    if ( i == 3 ) return false;
    const NameList &nl = g_names.lists [i];
    if ( !nl.given ) {
        WarnOnce ( std::string ( "nolist." ) + which, std::string ( "names." ) + which + " is missing (the C++ loader is used for it)" );
        return false;
    }
    std::vector<std::string> names;
    if ( nl.inline_list ) names = nl.list;
    else if ( !ReadNameFile ( nl.file, names ) ) {
        WarnOnce ( std::string ( "nofile." ) + which, std::string ( "names." ) + which + ": cannot open \"" + nl.file + "\" (the C++ loader is used for it)" );
        return false;
    }
    names.insert ( names.end (), nl.add.begin (), nl.add.end () );
    for ( size_t n = 0; n < names.size (); ++n ) {
        char *copy = new char [ names [n].size () + 1 ];
        memcpy ( copy, names [n].c_str (), names [n].size () + 1 );
        list.PutData ( copy );
    }
    ++g_built_lists;
    return true;
}

Person *RiPeopleGeneratePerson ()
{
    if ( RiPeopleFromCode () || !Use ( 1 ) ) return NULL;
    const PersonSec &p = g_person;

    std::string name = PersonName ();

    Computer *comp = WorldGenerator::GeneratePersonalComputer ( Ch ( name ) );
    Computer *phone = WorldGenerator::GenerateVoicePhoneSystem ( Ch ( name ) );
    if ( !comp || !phone ) { Warn ( "no personal computer or phone for \"" + name + "\"" ); return NULL; }

    int age = (int) NumberGenerator::RandomNormalNumber ( p.age.normal, p.age.range );
    int photo = NumberGenerator::RandomNumber ( p.photo_count );

    int voice = 1;
#ifndef DEMOGAME
    voice = NumberGenerator::RandomNumber ( p.voice_count ) + p.voice_first;
#endif

    Person *person = new Person ();
    FillPerson ( person, name, comp, phone, age, photo, voice );
    game->GetWorld ()->CreatePerson ( person );
    person->connection.Reset ();

    ++g_built_people;
    RecordGenerator::GenerateRecords ( Ch ( name ) );
    return person;
}

Agent *RiPeopleGenerateAgent ()
{
    if ( RiPeopleFromCode () || !Use ( 2 ) ) return NULL;
    const PersonSec &p = g_agent;

    // The C++ copies the name and the handle with UplinkStrncpy, a macro that evaluates its source twice
    // (strlen, then strncpy): each is drawn twice and the second draw is kept. Do the same, so the
    // name lists and the random numbers stay in step.
    PersonName ();
    std::string name = PersonName ();
    if ( name.size () > SIZE_PERSON_NAME - 1 ) name.resize ( SIZE_PERSON_NAME - 1 );
    AgentHandle ();
    std::string handle = AgentHandle ();

    Computer *comp = WorldGenerator::GeneratePersonalComputer ( Ch ( name ) );
    Computer *phone = WorldGenerator::GenerateVoicePhoneSystem ( Ch ( name ) );
    if ( !comp || !phone ) { Warn ( "no personal computer or phone for \"" + name + "\"" ); return NULL; }

    int age = (int) NumberGenerator::RandomNormalNumber ( p.age.normal, p.age.range );
    int photo = NumberGenerator::RandomNumber ( p.photo_count );

    int voice = 1;
#ifndef DEMOGAME
    voice = NumberGenerator::RandomNumber ( p.voice_count ) + p.voice_first;
#endif

    Agent *person = new Agent ();
    FillPerson ( person, name, comp, phone, age, photo, voice );
    person->SetHandle ( handle.c_str () );
    person->rating.SetUplinkRating ( (int) NumberGenerator::RandomNormalNumber ( p.rating.normal, p.rating.range ) );
    game->GetWorld ()->CreatePerson ( person );

    ++g_built_agents;
    RecordGenerator::GenerateRecords ( Ch ( name ) );
    return person;
}

bool RiPeopleGenerateRecords ( const char *personname )
{
    if ( RiPeopleFromCode () || !personname ) return false;
    RiPeopleLoad ();
    Person *person = game->GetWorld ()->GetPerson ( (char *) personname );
    if ( !person ) return false;
    if ( !Use ( 3 ) && !Use ( 4 ) && !Use ( 5 ) && !Use ( 6 ) ) return false;      // no record data at all: the C++ function
    int age = person->age;
    char *name = (char *) personname;

    // Section by section: a missing one runs its C++ function, in the same place.
    if ( Use ( 3 ) ) SocialSecurity ( personname, age ); else RecordGenerator::GenerateRecord_SocialSecurity ( name, age );
    if ( Use ( 4 ) ) Criminal ( personname, age );       else RecordGenerator::GenerateRecord_Criminal ( name, age );
    if ( Use ( 5 ) ) Academic ( personname, age );       else RecordGenerator::GenerateRecord_Academic ( name, age );
    if ( Use ( 6 ) ) Financial ( personname, age );      else RecordGenerator::GenerateRecord_Financial ( name, age );

    RiWorldGenerateRecordsForPerson ( personname, false );
    ++g_built_records;
    return true;
}

bool RiPeopleGeneratePlayerRecords ( const char *playername )
{
    if ( RiPeopleFromCode () || !playername || !Use ( 7 ) ) return false;
    for ( int i = 0; i < 3; ++i ) {
        Record *rec = new Record ();
        AddF ( rec, RECORDBANK_NAME, playername );
        for ( size_t f = 0; f < g_player.recs [i].fields.size (); ++f )
            AddF ( rec, g_player.recs [i].fields [f].first.c_str (), g_player.recs [i].fields [f].second );
        AddToComputer ( g_player.recs [i].computer.c_str (), rec, RECORDBANK_NAME );
    }
    RiWorldGenerateRecordsForPerson ( playername, true );
    ++g_built_player;
    return true;
}

int RiPeopleDataBuilds () { return g_built_people + g_built_agents + g_built_records + g_built_player + g_built_lists; }

std::string RiPeopleReport ()
{
    RiPeopleLoad ();
    int n = 0;
    for ( int i = 0; i < kNumSections; ++i ) if ( *SectionOk ( i ) ) ++n;
    char buf [256];
    snprintf ( buf, sizeof buf, "people=%d from_code=%d\n", n, RiPeopleFromCode () ? 1 : 0 );
    std::string out = buf;
    for ( int i = 0; i < kNumSections; ++i ) {
        out += std::string ( "section[" ) + kSections [i] + "]=" + ( *SectionOk ( i ) ? "data" : "code" );
        if ( i == 0 && g_names.ok ) {
            for ( int l = 0; l < 3; ++l ) {
                const NameList &nl = g_names.lists [l];
                out += std::string ( " " ) + kLists [l] + ":" + ( !nl.given ? "code" : nl.inline_list ? "list" : nl.file.c_str () );
                if ( !nl.add.empty () ) out += "+" + IntStr ( (int) nl.add.size () );
            }
        }
        out += "\n";
    }
    snprintf ( buf, sizeof buf, "built people=%d agents=%d records=%d player=%d name_lists=%d\n",
               g_built_people, g_built_agents, g_built_records, g_built_player, g_built_lists );
    out += buf;
    return out;
}
