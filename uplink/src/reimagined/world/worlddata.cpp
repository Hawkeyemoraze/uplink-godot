// ReImagined (D2-b): companies, servers, LANs and per-person records defined in data.
// See worlddata.h and docs/reimagined/MODDING.md.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "app/app.h"
#include "options/options.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/lancomputer.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/disconnectedscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/linksscreen.h"
#include "world/computer/computerscreen/shareslistscreen.h"
#include "world/computer/computerscreen/cypherscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/langenerator.h"
#include "world/generator/namegenerator.h"
#include "world/generator/numbergenerator.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/world/worlddata.h"
#include "reimagined/world/landata.h"
#include "reimagined/world/worlddescribe.h"
#include "reimagined/tutorial/training.h"

namespace {

// ---- merged definitions ------------------------------------------------------

struct Entry
{
    std::string key;
    std::string source;      // file (and mod) that first defined it
    RiJson json;
};

struct Collection
{
    const char *folder;      // "data/servers/"
    const char *list;        // "servers"
    const char *keyfield;    // "id"
    std::vector<Entry> entries;
};

Collection g_companies = { "data/companies/", "companies", "name", std::vector<Entry> () };
Collection g_servers   = { "data/servers/",   "servers",   "id",   std::vector<Entry> () };
Collection g_lans      = { "data/lans/",      "lans",      "id",   std::vector<Entry> () };
// Phase 2: the random-server templates (GeneratePublicAccessServer and friends), keyed by template id.
Collection g_templates = { "data/servertemplates/", "templates", "id", std::vector<Entry> () };
// B3 / F-BEATS: servers a story creates when it needs them (RiWorldEnsureServer), never at world generation.
Collection g_lazyServers = { "data/story/servers/", "servers", "id", std::vector<Entry> () };
RiJson     g_world;      // merged "world" object

void Warn ( const std::string &source, int line, const std::string &msg )
{
    if ( line > 0 ) printf ( "DATA : %s:%d: %s\n", source.c_str (), line, msg.c_str () );
    else            printf ( "DATA : %s: %s\n", source.c_str (), msg.c_str () );
}

// Field-by-field patch: every member of 'src' replaces the same member of 'dst'.
void Patch ( RiJson &dst, const RiJson &src )
{
    for ( size_t i = 0; i < src.members.size (); ++i ) {
        const std::string &name = src.members[i].first;
        if ( name == "remove" ) continue;
        bool found = false;
        for ( size_t k = 0; k < dst.members.size (); ++k ) {
            if ( dst.members[k].first == name ) { dst.members[k].second = src.members[i].second; found = true; break; }
        }
        if ( !found ) dst.members.push_back ( src.members[i] );
    }
}

void CollectFn ( const RiJson &root, const std::string &source, int layer, void *context )
{
    Collection *c = (Collection *) context;
    const RiJson *list = root.Get ( c->list );
    if ( !list ) return;                                  // a file may hold only other lists
    if ( !list->IsArray () ) { Warn ( source, list->line, std::string ( "\"" ) + c->list + "\" must be an array" ); return; }

    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &item = list->items[i];
        if ( !item.IsObject () ) { Warn ( source, item.line, "entry must be an object (skipped)" ); continue; }
        std::string key = item.GetString ( c->keyfield, "" );
        if ( key.empty () ) { Warn ( source, item.line, std::string ( "entry has no \"" ) + c->keyfield + "\" (skipped)" ); continue; }

        size_t at = c->entries.size ();
        for ( size_t k = 0; k < c->entries.size (); ++k ) if ( c->entries[k].key == key ) { at = k; break; }

        if ( item.GetBool ( "remove", false ) ) {
            if ( at < c->entries.size () ) c->entries.erase ( c->entries.begin () + at );
            continue;
        }
        if ( at < c->entries.size () ) {
            Patch ( c->entries[at].json, item );
        }
        else {
            Entry e;
            e.key = key;
            e.source = source;
            e.json = item;
            c->entries.push_back ( e );
        }
    }
}

void WorldFileFn ( const RiJson &root, const std::string &source, int layer, void *context )
{
    const RiJson *w = root.Get ( "world" );
    if ( !w ) return;
    if ( !w->IsObject () ) { Warn ( source, w->line, "\"world\" must be an object" ); return; }
    if ( !g_world.IsObject () ) g_world.type = RiJson::OBJECT;
    Patch ( g_world, *w );
}

// ---- small helpers -----------------------------------------------------------

std::string L1 ( const std::string &s ) { return RiUtf8ToLatin1 ( s ); }

// A string, or an array of lines joined with '\n'.
std::string Text ( const RiJson *v, const char *def = "" )
{
    if ( !v ) return def;
    if ( v->IsString () ) return L1 ( v->string );
    if ( v->IsNumber () ) { char b[32]; snprintf ( b, sizeof(b), "%d", (int) v->number ); return b; }
    if ( v->IsArray () ) {
        std::string out;
        for ( size_t i = 0; i < v->items.size (); ++i ) {
            if ( i ) out += "\n";
            if ( v->items[i].IsString () ) out += L1 ( v->items[i].string );
        }
        return out;
    }
    return def;
}

std::string Str ( const RiJson &j, const char *key, const char *def = "" ) { return Text ( j.Get ( key ), def ); }

char *Ch ( std::string &s ) { return (char *) s.c_str (); }

std::string Lower ( std::string s ) { for ( size_t i = 0; i < s.size (); ++i ) if ( s[i] >= 'A' && s[i] <= 'Z' ) s[i] += 32; return s; }

std::string IntStr ( int n ) { char b[32]; snprintf ( b, sizeof(b), "%d", n ); return b; }

// A number, or [min, max] for a random number in that range (inclusive).
int Num ( const RiJson *v, int def )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (int) v->number;
    if ( v->IsArray () && v->items.size () == 2 && v->items[0].IsNumber () && v->items[1].IsNumber () ) {
        int lo = (int) v->items[0].number, hi = (int) v->items[1].number;
        if ( hi < lo ) { int t = lo; lo = hi; hi = t; }
        return lo + NumberGenerator::RandomNumber ( hi - lo + 1 );
    }
    return def;
}

int Num ( const RiJson &j, const char *key, int def ) { return Num ( j.Get ( key ), def ); }

struct NamedValue { const char *name; int value; };

int Lookup ( const NamedValue *table, const RiJson *v, int def, const std::string &source, const char *what )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (int) v->number;
    if ( v->IsString () ) {
        std::string s = Lower ( v->string );
        for ( int i = 0; table[i].name; ++i ) if ( s == table[i].name ) return table[i].value;
    }
    Warn ( source, v->line, std::string ( "unknown " ) + what + " \"" + v->string + "\"" );
    return def;
}

const NamedValue kComputerTypes[] = {
    { "unknown", COMPUTER_TYPE_UNKNOWN }, { "publicaccess", COMPUTER_TYPE_PUBLICACCESSSERVER },
    { "internal", COMPUTER_TYPE_INTERNALSERVICESMACHINE }, { "mainframe", COMPUTER_TYPE_CENTRALMAINFRAME },
    { "bank", COMPUTER_TYPE_PUBLICBANKSERVER }, { "personal", COMPUTER_TYPE_PERSONALCOMPUTER },
    { "voicephone", COMPUTER_TYPE_VOICEPHONESYSTEM }, { "lan", COMPUTER_TYPE_LAN }, { NULL, 0 } };

const NamedValue kTraceActions[] = {
    { "none", COMPUTER_TRACEACTION_NONE }, { "disconnect", COMPUTER_TRACEACTION_DISCONNECT },
    { "warningmail", COMPUTER_TRACEACTION_WARNINGMAIL }, { "fine", COMPUTER_TRACEACTION_FINE },
    { "legal", COMPUTER_TRACEACTION_LEGAL }, { "tactical", COMPUTER_TRACEACTION_TACTICAL },
    { "covert", COMPUTER_TRACEACTION_COVERT }, { NULL, 0 } };

const NamedValue kSecurityTypes[] = {
    { "proxy", SECURITY_TYPE_PROXY }, { "firewall", SECURITY_TYPE_FIREWALL },
    { "encryption", SECURITY_TYPE_ENCRYPTION }, { "monitor", SECURITY_TYPE_MONITOR }, { NULL, 0 } };

const NamedValue kCompanyTypes[] = {
    { "unknown", COMPANYTYPE_UNKNOWN }, { "industrial", COMPANYTYPE_INDUSTRIAL },
    { "commercial", COMPANYTYPE_COMMERCIAL }, { "financial", COMPANYTYPE_FINANCIAL },
    { "academic", COMPANYTYPE_ACADEMIC }, { "government", COMPANYTYPE_GOVERNMENT }, { NULL, 0 } };

const NamedValue kWidgetTypes[] = {
    { "basic", WIDGET_BASIC }, { "caption", WIDGET_CAPTION }, { "textbox", WIDGET_TEXTBOX },
    { "passwordbox", WIDGET_PASSWORDBOX }, { "nextpage", WIDGET_NEXTPAGE }, { "image", WIDGET_IMAGE },
    { "imagebutton", WIDGET_IMAGEBUTTON }, { "scriptbutton", WIDGET_SCRIPTBUTTON },
    { "fieldvalue", WIDGET_FIELDVALUE }, { NULL, 0 } };

// GenericScreen types that need no data of their own.
const NamedValue kGenericScreens[] = {
    { "files", SCREEN_FILESERVERSCREEN }, { "records", SCREEN_RECORDSCREEN },
    { "security", SCREEN_SECURITYSCREEN }, { "console", SCREEN_CONSOLESCREEN },
    { "news", SCREEN_NEWSSCREEN }, { "companyinfo", SCREEN_COMPANYINFO },
    { "criminal", SCREEN_CRIMINALSCREEN }, { "socialsecurity", SCREEN_SOCSECSCREEN },
    { "academic", SCREEN_ACADEMICSCREEN }, { "contact", SCREEN_CONTACTSCREEN },
    { "swsales", SCREEN_SWSALESSCREEN }, { "hwsales", SCREEN_HWSALESSCREEN },
    { "rankings", SCREEN_RANKINGSCREEN }, { "accounts", SCREEN_ACCOUNTSCREEN },
    { "loans", SCREEN_LOANSSCREEN }, { "voiceanalysis", SCREEN_VOICEANALYSIS },
    { "voicephone", SCREEN_VOICEPHONE }, { "faith", SCREEN_FAITHSCREEN },
    { "nearestgateway", SCREEN_NEARESTGATEWAY }, { "changegateway", SCREEN_CHANGEGATEWAY },
    { "codecard", SCREEN_CODECARD }, { "radiotransmitter", SCREEN_RADIOTRANSMITTER },
    { "sharesview", SCREEN_SHARESVIEWSCREEN }, { "protovision", SCREEN_PROTOVISION },
    { "nuclearwar", SCREEN_NUCLEARWAR }, { NULL, 0 } };

int TraceAction ( const RiJson *v, int def, const std::string &source )
{
    if ( !v ) return def;
    if ( v->IsNumber () || v->IsString () ) return Lookup ( kTraceActions, v, def, source, "trace action" );
    if ( !v->IsArray () ) return def;
    int result = 0;
    for ( size_t i = 0; i < v->items.size (); ++i ) result |= Lookup ( kTraceActions, &v->items[i], 0, source, "trace action" );
    return result;
}

void AddSecurity ( Computer *comp, const RiJson *list, const std::string &source )
{
    if ( !list ) return;
    if ( !list->IsArray () ) { Warn ( source, list->line, "\"security\" must be an array" ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &s = list->items[i];
        int type = Lookup ( kSecurityTypes, s.Get ( "type" ), SECURITY_TYPE_NONE, source, "security type" );
        int level = Num ( s, "level", 1 );
        if ( type == SECURITY_TYPE_NONE ) continue;
        if ( level < 1 ) level = 1;
        if ( level > 5 ) level = 5;
        comp->security.AddSystem ( type, level );
    }
}

// ---- generated text ----------------------------------------------------------

struct PersonContext
{
    Person *person;      // NULL outside person records
    bool player;
    std::string dob;     // fixed per record so {dob} matches everywhere in it
    Computer *computer;  // set for computer_records (B1)
};

std::string Slug ( const std::string &in )
{
    std::string out;
    for ( size_t i = 0; i < in.size (); ++i ) {
        unsigned char c = (unsigned char) in[i];
        if ( c >= 'A' && c <= 'Z' ) out += (char) ( c + 32 );
        else if ( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) ) out += (char) c;
        else if ( ( c == ' ' || c == '-' || c == '_' || c == '.' ) && !out.empty () && out[out.size () - 1] != '-' ) out += '-';
    }
    while ( !out.empty () && out[out.size () - 1] == '-' ) out.erase ( out.size () - 1 );
    return out.empty () ? "host" : out;
}

}   // namespace

// Host name of a computer for DNS records (B1/B8): <role>.<company>.net, or
// <name>.gov for Government systems. Stable: depends only on name, type, company.
std::string RiWorldHostName ( Computer *comp )
{
    if ( !comp ) return "";
    std::string company = comp->companyname.str ();
    if ( company == "Government" ) return Slug ( comp->name.str () ) + ".gov";
    const char *role = NULL;
    switch ( comp->TYPE ) {
        case COMPUTER_TYPE_PUBLICACCESSSERVER:      role = "www";       break;
        case COMPUTER_TYPE_INTERNALSERVICESMACHINE: role = "internal";  break;
        case COMPUTER_TYPE_CENTRALMAINFRAME:        role = "mainframe"; break;
        case COMPUTER_TYPE_PUBLICBANKSERVER:        role = "bank";      break;
        case COMPUTER_TYPE_LAN:                     role = "lan";       break;
    }
    std::string domain = Slug ( company ) + ".net";
    if ( role ) return std::string ( role ) + "." + domain;
    std::string name = Slug ( comp->name.str () ), cslug = Slug ( company );
    if ( name.compare ( 0, cslug.size (), cslug ) == 0 && name.size () > cslug.size () + 1 ) name = name.substr ( cslug.size () + 1 );
    return name + "." + domain;
}

namespace {

std::string RandomPersonName ()
{
    Person *p = WorldGenerator::GetRandomPerson ();
    return p ? p->name : "John Smith";
}

std::string Expand ( const std::string &in, PersonContext &ctx )
{
    std::string out;
    for ( size_t i = 0; i < in.size (); ++i ) {
        if ( in[i] != '{' ) { out += in[i]; continue; }
        size_t end = in.find ( '}', i );
        if ( end == std::string::npos ) { out += in.substr ( i ); break; }
        std::string tok = in.substr ( i + 1, end - i - 1 );
        Person *p = ctx.person;
        int age = p ? p->age : 30;
        if      ( tok == "name" )      out += p ? p->name : "";
        else if ( tok == "age" )       out += IntStr ( age );
        else if ( tok == "birthyear" ) out += IntStr ( 2010 - age );
        else if ( tok == "dob" ) {
            if ( ctx.dob.empty () ) {
                char b[64];
                snprintf ( b, sizeof(b), "%d - %d - %d", NumberGenerator::RandomNumber ( 28 ) + 1,
                           NumberGenerator::RandomNumber ( 12 ) + 1, 2010 - age );
                ctx.dob = b;
            }
            out += ctx.dob;
        }
        else if ( tok == "phone" )     out += p ? p->phonenumber : "";
        else if ( tok == "ip" )        out += p ? p->localhost : "";
        else if ( tok == "person" )    out += RandomPersonName ();
        else if ( tok == "company" ) {
            Company *c = WorldGenerator::GetRandomCompany ();
            out += c ? c->name : "";
        }
        else if ( tok.compare ( 0, 7, "random:" ) == 0 ) {
            int lo = 0, hi = 0;
            if ( sscanf ( tok.c_str () + 7, "%d:%d", &lo, &hi ) == 2 && hi >= lo )
                out += IntStr ( lo + NumberGenerator::RandomNumber ( hi - lo + 1 ) );
        }
        else if ( tok == "computer" )   out += ctx.computer ? ctx.computer->name : "";
        else if ( tok == "computerip" ) out += ctx.computer ? ctx.computer->ip : "";
        else if ( tok == "owner" )      out += ctx.computer ? ctx.computer->companyname : "";
        else if ( tok == "host" )       out += RiWorldHostName ( ctx.computer );
        else if ( tok == "lb" )        out += "{";
        else if ( tok == "rb" )        out += "}";
        else { out += "{" + tok + "}"; }
        i = end;
    }
    return out;
}

int Weight ( const RiJson &v ) { return v.IsObject () && v.Has ( "weight" ) ? v.GetInt ( "weight", 1 ) : 1; }

std::string Generate ( const RiJson *v, PersonContext &ctx, const std::string &source );

int PickWeighted ( const std::vector<RiJson> &items, const std::vector<bool> *taken )
{
    int total = 0;
    for ( size_t i = 0; i < items.size (); ++i ) if ( !taken || !(*taken)[i] ) total += Weight ( items[i] ) > 0 ? Weight ( items[i] ) : 0;
    if ( total <= 0 ) return -1;
    int r = NumberGenerator::RandomNumber ( total );
    for ( size_t i = 0; i < items.size (); ++i ) {
        if ( taken && (*taken)[i] ) continue;
        int w = Weight ( items[i] ) > 0 ? Weight ( items[i] ) : 0;
        if ( r < w ) return (int) i;
        r -= w;
    }
    return -1;
}

// A value generator: see "Generated values" in MODDING.md.
std::string Generate ( const RiJson *v, PersonContext &ctx, const std::string &source )
{
    if ( !v ) return "";
    if ( v->IsString () ) return Expand ( L1 ( v->string ), ctx );
    if ( v->IsNumber () ) return IntStr ( (int) v->number );
    if ( v->IsArray () ) {
        int i = PickWeighted ( v->items, NULL );
        return i < 0 ? "" : Generate ( &v->items[i], ctx, source );
    }
    if ( !v->IsObject () ) return "";

    if ( const RiJson *t = v->Get ( "text" ) ) return Generate ( t, ctx, source );       // {"text": ..., "weight": n}
    if ( const RiJson *o = v->Get ( "one_of" ) ) {
        if ( !o->IsArray () ) { Warn ( source, o->line, "\"one_of\" must be an array" ); return ""; }
        int i = PickWeighted ( o->items, NULL );
        return i < 0 ? "" : Generate ( &o->items[i], ctx, source );
    }
    if ( const RiJson *s = v->Get ( "some_of" ) ) {
        if ( !s->IsArray () ) { Warn ( source, s->line, "\"some_of\" must be an array" ); return ""; }
        int lo = v->GetInt ( "min", 0 ), hi = v->GetInt ( "max", (int) s->items.size () );
        if ( hi > (int) s->items.size () ) hi = (int) s->items.size ();
        if ( lo > hi ) lo = hi;
        int n = lo + NumberGenerator::RandomNumber ( hi - lo + 1 );
        std::string sep = Str ( *v, "separator", "\n" );
        std::vector<bool> taken ( s->items.size (), false );
        std::string out;
        int picked = 0;
        for ( int k = 0; k < n; ++k ) {
            int i = PickWeighted ( s->items, &taken );
            if ( i < 0 ) break;
            taken[i] = true;
            std::string part = Generate ( &s->items[i], ctx, source );
            if ( part.empty () ) continue;
            if ( picked++ ) out += sep;
            out += part;
        }
        if ( picked == 0 ) return Generate ( v->Get ( "none" ), ctx, source );
        return out;
    }
    if ( const RiJson *c = v->Get ( "chance" ) ) {
        int pct = c->IsNumber () ? (int) c->number : 50;
        if ( NumberGenerator::RandomNumber ( 100 ) < pct ) return Generate ( v->Get ( "value" ), ctx, source );
        return Generate ( v->Get ( "else" ), ctx, source );
    }
    if ( const RiJson *n = v->Get ( "number" ) ) return IntStr ( Num ( n, 0 ) );
    if ( const RiJson *j = v->Get ( "join" ) ) {
        if ( !j->IsArray () ) return Generate ( j, ctx, source );
        std::string sep = Str ( *v, "separator", "" ), out;
        for ( size_t i = 0; i < j->items.size (); ++i ) {
            std::string part = Generate ( &j->items[i], ctx, source );
            if ( part.empty () ) continue;
            if ( !out.empty () ) out += sep;
            out += part;
        }
        return out;
    }
    if ( const RiJson *pl = v->Get ( "player" ) ) {                                       // {"player": a, "other": b}
        if ( ctx.player ) return Generate ( pl, ctx, source );
        return Generate ( v->Get ( "other" ), ctx, source );
    }
    Warn ( source, v->line, "value object needs one of: text, one_of, some_of, chance, number, join, player" );
    return "";
}

// ---- locations ---------------------------------------------------------------

std::string RandomFreeIP ()
{
    for ( int tries = 0; tries < 100; ++tries ) {
        char ip [SIZE_VLOCATION_IP];
        snprintf ( ip, sizeof(ip), "%d.%d.%d.%d", NumberGenerator::RandomNumber (1000), NumberGenerator::RandomNumber (1000),
                   NumberGenerator::RandomNumber (1000), NumberGenerator::RandomNumber (1000) );
        if ( !game->GetWorld ()->GetVLocation ( ip ) ) return ip;
    }
    return "";
}

VLocation *MakeLocation ( const RiJson &j, const std::string &source )
{
    std::string ip = Str ( j, "ip" );
    if ( !ip.empty () ) {
        if ( ip.size () >= SIZE_VLOCATION_IP ) { Warn ( source, j.line, "ip \"" + ip + "\" is too long; using a random one" ); ip.clear (); }
        else if ( game->GetWorld ()->GetVLocation ( Ch ( ip ) ) ) { Warn ( source, j.line, "ip " + ip + " is already used; using a random one" ); ip.clear (); }
    }
    if ( ip.empty () ) ip = RandomFreeIP ();
    if ( ip.empty () ) return NULL;

    int x = Num ( j, "x", -1 ), y = Num ( j, "y", -1 );
    if ( !VLocation::VerifyPLocation ( x, y ) ) {
        if ( j.Has ( "x" ) || j.Has ( "y" ) ) Warn ( source, j.line, "map position is off the map; using a random one" );
        WorldGenerator::GenerateValidMapPos ( x, y );
    }
    VLocation *vl = game->GetWorld ()->CreateVLocation ( Ch ( ip ), x, y );
    vl->SetListed ( j.GetBool ( "listed", true ) );
    return vl;
}

// ---- accounts, files, logs, records -------------------------------------------

typedef std::map<std::string, std::string> PasswordMap;

std::string MakePassword ( const std::string &spec, const PasswordMap &accounts )
{
    if ( spec.empty () || spec == "random" ) return NameGenerator::GeneratePassword ();
    if ( spec == "complex" )                return NameGenerator::GenerateComplexPassword ();
    if ( spec == "easy" )                   return NameGenerator::GenerateEasyPassword ();     // phase 2 (LAN systems)
    if ( spec[0] == '@' ) {
        PasswordMap::const_iterator it = accounts.find ( spec.substr ( 1 ) );
        if ( it != accounts.end () ) return it->second;
        return NameGenerator::GenerateComplexPassword ();
    }
    return spec;
}

void AddRecordFields ( Record *rec, const RiJson &fields, PersonContext &ctx, const std::string &source )
{
    for ( size_t i = 0; i < fields.members.size (); ++i ) {
        std::string name = L1 ( fields.members[i].first );
        if ( name == RECORDBANK_NAME ) continue;            // set by the caller
        std::string value = Generate ( &fields.members[i].second, ctx, source );
        rec->AddField ( Ch ( name ), Ch ( value ) );
    }
}

void AddAccounts ( Computer *comp, const RiJson *list, PasswordMap &passwords, const std::string &source )
{
    if ( !list ) return;
    if ( !list->IsArray () ) { Warn ( source, list->line, "\"accounts\" must be an array" ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &a = list->items[i];
        std::string name = Str ( a, "name" );
        if ( name.empty () ) { Warn ( source, a.line, "account without \"name\" (skipped)" ); continue; }
        std::string password = MakePassword ( Str ( a, "password", "random" ), passwords );
        passwords[name] = password;
        std::string security = IntStr ( Num ( a, "security", 1 ) );

        Record *rec = new Record ();
        rec->AddField ( RECORDBANK_NAME, Ch ( name ) );
        rec->AddField ( RECORDBANK_PASSWORD, Ch ( password ) );
        rec->AddField ( RECORDBANK_SECURITY, Ch ( security ) );
        if ( const RiJson *f = a.Get ( "fields" ) ) {
            PersonContext ctx = { NULL, false, "", NULL };
            if ( f->IsObject () ) AddRecordFields ( rec, *f, ctx, source );
        }
        comp->recordbank.AddRecord ( rec );
    }
}

void AddFiles ( Computer *comp, const RiJson &j, const std::string &source )
{
    struct File { std::string title; int type, size, enc, comp; float version; int swtype; };
    std::vector<File> files;
    const RiJson *list = j.Get ( "files" );
    if ( list && list->IsArray () ) {
        for ( size_t i = 0; i < list->items.size (); ++i ) {
            const RiJson &f = list->items[i];
            int count = Num ( f, "count", 1 );
            for ( int c = 0; c < count; ++c ) {
                File file;
                file.type = Lower ( Str ( f, "type", "data" ) ) == "program" ? DATATYPE_PROGRAM : DATATYPE_DATA;
                PersonContext ctx = { NULL, false, "", NULL };
                file.title = f.Has ( "title" ) ? Generate ( f.Get ( "title" ), ctx, source )
                                               : std::string ( NameGenerator::GenerateDataName ( comp->companyname, file.type ) );
                file.size = Num ( f, "size", 1 + NumberGenerator::RandomNumber ( 8 ) );
                file.enc  = Num ( f, "encrypted", 0 );
                file.comp = Num ( f, "compressed", 0 );
                const RiJson *ver = f.Get ( "version" );                 // phase 2: as vanilla's SetDetails
                file.version = ver && ver->IsNumber () ? (float) ver->number : 1.0f;
                file.swtype = Num ( f, "software_type", SOFTWARETYPE_NONE );
                if ( file.title.empty () || file.size < 1 ) continue;
                files.push_back ( file );
            }
        }
    }
    else if ( list ) Warn ( source, list->line, "\"files\" must be an array" );

    int randomfiles = Num ( j, "random_files", 0 );
    for ( int i = 0; i < randomfiles; ++i ) {
        File file;
        file.type = NumberGenerator::RandomNumber ( 2 ) + 1;
        file.title = NameGenerator::GenerateDataName ( comp->companyname, file.type );
        file.size = (int) NumberGenerator::RandomNormalNumber ( 6, 4 );
        if ( file.size < 1 ) file.size = 1;
        file.enc  = NumberGenerator::RandomNumber ( 2 ) ? NumberGenerator::RandomNumber ( 5 ) : 0;
        file.comp = NumberGenerator::RandomNumber ( 2 ) ? NumberGenerator::RandomNumber ( 5 ) : 0;
        file.version = 1.0f;
        file.swtype = SOFTWARETYPE_NONE;
        files.push_back ( file );
    }

    int needed = 0;
    for ( size_t i = 0; i < files.size (); ++i ) needed += files[i].size;
    int size = Num ( j, "databank_size", 0 );
    if ( size < needed ) size = needed + needed / 2 + 10;
    if ( files.empty () && !j.Has ( "databank_size" ) ) return;
    comp->databank.SetSize ( size );

    for ( size_t i = 0; i < files.size (); ++i ) {
        Data *data = new Data ();
        data->SetTitle ( Ch ( files[i].title ) );
        data->SetDetails ( files[i].type, files[i].size, files[i].enc, files[i].comp, files[i].version, files[i].swtype );
        if ( !comp->databank.PutData ( data ) ) delete data;
    }
}

void AddLogs ( Computer *comp, const RiJson &j )
{
    int n = Num ( j, "random_logs", 0 );
    for ( int i = 0; i < n; ++i ) {
        VLocation *from = WorldGenerator::GetRandomLocation ();
        if ( !from ) break;
        AccessLog *al = new AccessLog ();
        al->SetProperties ( &(game->GetWorld ()->date), from->ip, " " );
        al->SetData1 ( "Accessed File" );
        comp->logbank.AddLog ( al );
    }
}

void AddStaticRecords ( Computer *comp, const RiJson &j, const std::string &source )
{
    const RiJson *list = j.Get ( "records" );
    if ( !list ) return;
    if ( !list->IsArray () ) { Warn ( source, list->line, "\"records\" must be an array" ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &r = list->items[i];
        if ( !r.IsObject () ) continue;
        PersonContext ctx = { NULL, false, "", NULL };
        Record *rec = new Record ();
        std::string name = Generate ( r.Get ( RECORDBANK_NAME ), ctx, source );
        if ( !name.empty () ) rec->AddField ( RECORDBANK_NAME, Ch ( name ) );
        AddRecordFields ( rec, r, ctx, source );
        comp->recordbank.AddRecord ( rec );
    }
}

// ---- screens -----------------------------------------------------------------

struct ScreenBuild
{
    const std::string *source;
    std::map<std::string, int> ids;
    std::string title;
    const PasswordMap *passwords;
    int base;                // phase 2 (LAN systems): screen numbers and ids count from this index
    ScreenBuild () : source ( NULL ), passwords ( NULL ), base ( 0 ) {}
};

int Page ( const RiJson &s, const char *key, int def, ScreenBuild &b )
{
    const RiJson *v = s.Get ( key );
    if ( !v ) return def;
    if ( v->IsNumber () ) { int n = (int) v->number; return n >= 0 ? n + b.base : n; }
    if ( v->IsString () ) {
        std::map<std::string, int>::const_iterator it = b.ids.find ( v->string );
        if ( it != b.ids.end () ) return it->second + b.base;
    }
    Warn ( *b.source, v->line, std::string ( "\"" ) + key + "\" names no screen of this server" );
    return def;
}

void Titles ( ComputerScreen *cs, const RiJson &s, ScreenBuild &b )
{
    // Phase 2: null keeps the screen's own default title (vanilla's local machine sets none on some dialogs).
    const RiJson *t = s.Get ( "title" ), *u = s.Get ( "subtitle" );
    if ( !t || !t->IsNull () ) { std::string title = Str ( s, "title", b.title.c_str () ); cs->SetMainTitle ( Ch ( title ) ); }
    if ( !u || !u->IsNull () ) { std::string sub = Str ( s, "subtitle" ); cs->SetSubTitle ( Ch ( sub ) ); }
}

int Difficulty ( const RiJson &s )
{
    const RiJson *d = s.Get ( "difficulty" );
    if ( !d ) return 100;
    if ( d->IsArray () ) return Num ( d, 100 );
    int base = (int) d->number;
    if ( base <= 0 || !s.GetBool ( "vary", true ) ) return base;
    return (int) NumberGenerator::RandomNormalNumber ( (float) base, (float) ( base * HACKDIFFICULTY_VARIANCE ) );
}

ComputerScreen *BuildScreen ( const RiJson &s, ScreenBuild &b )
{
    const std::string &src = *b.source;
    std::string type = Lower ( s.GetString ( "type", "" ) );

    if ( type == "message" ) {
        MessageScreen *ms = new MessageScreen ();
        Titles ( ms, s, b );
        std::string text = Str ( s, "text" );
        ms->SetTextMessage ( Ch ( text ) );
        if ( s.Has ( "button" ) || s.Has ( "next" ) ) { std::string btn = Str ( s, "button", "OK" ); ms->SetButtonMessage ( Ch ( btn ) ); }
        ms->SetNextPage ( Page ( s, "next", -1, b ) );
        ms->SetMailThisToMe ( s.GetBool ( "mail_to_me", false ) );
        return ms;
    }
    if ( type == "password" ) {
        PasswordScreen *ps = new PasswordScreen ();
        Titles ( ps, s, b );
        std::string pw = MakePassword ( Str ( s, "password", "random" ), *b.passwords );
        ps->SetPassword ( Ch ( pw ) );
        ps->SetDifficulty ( Difficulty ( s ) );
        ps->SetNextPage ( Page ( s, "next", -1, b ) );
        return ps;
    }
    if ( type == "userid" ) {
        UserIDScreen *us = new UserIDScreen ();
        Titles ( us, s, b );
        us->SetDifficulty ( Difficulty ( s ) );
        us->SetNextPage ( Page ( s, "next", -1, b ) );
        return us;
    }
    if ( type == "cypher" ) {
        CypherScreen *cs = new CypherScreen ();
        Titles ( cs, s, b );
        cs->SetDifficulty ( Difficulty ( s ) );
        cs->SetNextPage ( Page ( s, "next", -1, b ) );
        return cs;
    }
    if ( type == "highsecurity" ) {
        HighSecurityScreen *hs = new HighSecurityScreen ();
        Titles ( hs, s, b );
        const RiJson *list = s.Get ( "systems" );
        if ( list && list->IsArray () ) {
            for ( size_t i = 0; i < list->items.size (); ++i ) {
                std::string name = Str ( list->items[i], "name", "Security system" );
                hs->AddSystem ( Ch ( name ), Page ( list->items[i], "page", -1, b ) );
            }
        }
        hs->SetNextPage ( Page ( s, "next", -1, b ) );
        return hs;
    }
    if ( type == "menu" ) {
        MenuScreen *ms = new MenuScreen ();
        Titles ( ms, s, b );
        const RiJson *list = s.Get ( "options" );
        if ( list && list->IsArray () ) {
            for ( size_t i = 0; i < list->items.size (); ++i ) {
                const RiJson &o = list->items[i];
#ifndef TESTGAME
                if ( o.GetBool ( "testgame", false ) ) continue;      // phase 2: options vanilla only had in TESTGAME builds
#endif
                std::string caption = Str ( o, "caption", "?" ), tip = Str ( o, "tooltip" );
                ms->AddOption ( Ch ( caption ), Ch ( tip ), Page ( o, "next", 0, b ), Num ( o, "security", 10 ) );
            }
        }
        else Warn ( src, s.line, "menu screen without \"options\"" );
        return ms;
    }
    if ( type == "dialog" ) {
        DialogScreen *ds = new DialogScreen ();
        Titles ( ds, s, b );
        const RiJson *list = s.Get ( "widgets" );
        if ( list && list->IsArray () ) {
            for ( size_t i = 0; i < list->items.size (); ++i ) {
                const RiJson &w = list->items[i];
                std::string name = Str ( w, "name" );
                if ( name.empty () ) name = "widget" + IntStr ( (int) i );
                int wtype = Lookup ( kWidgetTypes, w.Get ( "type" ), WIDGET_BASIC, src, "widget type" );
                std::string caption = Str ( w, "caption" ), tip = Str ( w, "tooltip" );
                int data1 = Num ( w, "data1", -1 ), data2 = Num ( w, "data2", -1 );
                if ( wtype == WIDGET_NEXTPAGE || wtype == WIDGET_IMAGEBUTTON ) data1 = Page ( w, "next", data1, b );
                if ( wtype == WIDGET_SCRIPTBUTTON ) { data1 = Num ( w, "script", data1 ); data2 = Page ( w, "next", data2, b ); }
#ifdef TESTGAME
                if ( wtype == WIDGET_SCRIPTBUTTON && w.Has ( "script_testgame" ) ) data1 = Num ( w, "script_testgame", data1 );
#endif
                // Phase 2: "x_from_right" / "y_from_bottom" place a widget from the screen edge, as vanilla's
                // "connecting" caption does (screen size from the options when the world is made).
                int wx = Num ( w, "x", 0 ), wy = Num ( w, "y", 0 );
                if ( w.Has ( "x_from_right" ) )  wx = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" ) - Num ( w, "x_from_right", 0 );
                if ( w.Has ( "y_from_bottom" ) ) wy = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" ) - Num ( w, "y_from_bottom", 0 );
                std::string s1 = Str ( w, "string1" ), s2 = Str ( w, "string2" );
                // An explicit "" (as vanilla passes for some buttons) is kept; a missing string is NULL.
                ds->AddWidget ( Ch ( name ), wtype, wx, wy, Num ( w, "width", 80 ), Num ( w, "height", 15 ),
                                Ch ( caption ), Ch ( tip ), data1, data2, s1.empty () && !w.Has ( "string1" ) ? NULL : Ch ( s1 ),
                                s2.empty () && !w.Has ( "string2" ) ? NULL : Ch ( s2 ) );
            }
        }
        std::string ret = Str ( s, "return_key" ), esc = Str ( s, "escape_key" );
        if ( !ret.empty () ) ds->SetReturnKeyButton ( Ch ( ret ) );
        if ( !esc.empty () ) ds->SetEscapeKeyButton ( Ch ( esc ) );
        return ds;
    }
    if ( type == "disconnected" ) {
        // Phase 2: the local machine's "connection terminated" screens.
        DisconnectedScreen *ds = new DisconnectedScreen ();
        Titles ( ds, s, b );
        std::string text = Str ( s, "text" );
        ds->SetTextMessage ( Ch ( text ) );
        ds->SetNextPage ( Page ( s, "next", -1, b ) );
        return ds;
    }
    if ( type == "logs" ) {
        LogScreen *ls = new LogScreen ();
        Titles ( ls, s, b );
        ls->SetTARGET ( Lower ( s.GetString ( "target", "access" ) ) == "account" ? LOGSCREEN_TARGET_ACCOUNTLOGS : LOGSCREEN_TARGET_ACCESSLOGS );
        ls->SetNextPage ( Page ( s, "next", -1, b ) );
        return ls;
    }
    if ( type == "links" ) {
        LinksScreen *ls = new LinksScreen ();
        Titles ( ls, s, b );
        std::string which = Lower ( s.GetString ( "links", "local" ) );
        ls->SetScreenType ( which == "all" ? LINKSSCREENTYPE_ALLLINKS : which == "player" ? LINKSSCREENTYPE_PLAYERLINKS : LINKSSCREENTYPE_LOCALLINKS );
        ls->SetNextPage ( Page ( s, "next", -1, b ) );
        return ls;
    }
    if ( type == "bbs" ) {
        BBSScreen *bs = new BBSScreen ();
        Titles ( bs, s, b );
        bs->SetNextPage ( Page ( s, "next", -1, b ) );
        bs->SetContactPage ( Page ( s, "contact", -1, b ) );
        return bs;
    }
    if ( type == "shares" ) {
        SharesListScreen *ss = new SharesListScreen ();
        Titles ( ss, s, b );
        ss->SetScreenType ( Lower ( s.GetString ( "shares", "all" ) ) == "user" ? SHARESLISTSCREENTYPE_USERSHARES : SHARESLISTSCREENTYPE_ALLSHARES );
        ss->SetNextPage ( Page ( s, "next", -1, b ) );
        ss->SetViewPage ( Page ( s, "view", -1, b ) );
        return ss;
    }

    int screentype = -1;
    if ( type == "generic" ) screentype = Num ( s, "screen_type", -1 );
    else {
        for ( int i = 0; kGenericScreens[i].name; ++i ) if ( type == kGenericScreens[i].name ) { screentype = kGenericScreens[i].value; break; }
    }
    if ( screentype < 0 ) { Warn ( src, s.line, "unknown screen type \"" + type + "\" (replaced by a message screen)" ); return NULL; }

    GenericScreen *gs = new GenericScreen ();
    Titles ( gs, s, b );
    gs->SetScreenType ( screentype );
    gs->SetNextPage ( Page ( s, "next", -1, b ) );
    return gs;
}

void AddScreens ( Computer *comp, const RiJson &j, const PasswordMap &passwords, const std::string &source )
{
    const RiJson *list = j.Get ( "screens" );
    ScreenBuild b;
    b.source = &source;
    b.title = Str ( j, "title", comp->name );
    b.passwords = &passwords;

    if ( !list || !list->IsArray () || list->items.empty () ) {
        if ( list ) Warn ( source, list->line, "\"screens\" must be a non-empty array" );
        MessageScreen *ms = new MessageScreen ();
        ms->SetMainTitle ( Ch ( b.title ) );
        ms->SetSubTitle ( "" );
        ms->SetTextMessage ( "No public log-ons permitted" );
        comp->AddComputerScreen ( ms, 0 );
        return;
    }

    for ( size_t i = 0; i < list->items.size (); ++i ) {
        std::string id = list->items[i].GetString ( "id", "" );
        if ( !id.empty () ) b.ids[id] = (int) i;
    }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        // Phase 2: "type": "none" leaves the index empty (vanilla's stock market has no screen 6).
        if ( Lower ( list->items[i].GetString ( "type", "" ) ) == "none" ) continue;
        ComputerScreen *cs = BuildScreen ( list->items[i], b );
        if ( !cs ) {
            MessageScreen *ms = new MessageScreen ();
            ms->SetMainTitle ( Ch ( b.title ) );
            ms->SetSubTitle ( "" );
            ms->SetTextMessage ( "This screen is not available." );
            cs = ms;
        }
        comp->AddComputerScreen ( cs, (int) i );
    }
}

// ---- builders ----------------------------------------------------------------

bool CheckCompany ( std::string &company, const RiJson &j, const std::string &source )
{
    if ( company.empty () ) company = "Government";
    if ( game->GetWorld ()->GetCompany ( Ch ( company ) ) ) return true;
    Warn ( source, j.line, "company \"" + company + "\" does not exist (entry skipped)" );
    return false;
}

void ApplyComputerFields ( Computer *comp, const RiJson &j, int deftype, int deftrace, int defaction, const std::string &source )
{
    comp->SetTYPE ( Lookup ( kComputerTypes, j.Get ( "type" ), deftype, source, "computer type" ) );
    comp->SetTraceSpeed ( Num ( j, "trace_speed", deftrace ) );
    comp->SetTraceAction ( TraceAction ( j.Get ( "trace_action" ), defaction, source ) );
    comp->SetIsTargetable ( j.GetBool ( "targetable", false ) );
    comp->SetIsExternallyOpen ( j.GetBool ( "externally_open", true ) );
    AddSecurity ( comp, j.Get ( "security" ), source );
}

// Every COMMERCIAL company needs "internal@<name>.net": the vanilla mission generators use it as
// the contact of any job they offer for it (Mission::SetContact asserts that the Person exists).
void EnsureInternalContact ( const std::string &company, Computer *pas )
{
    char personname [SIZE_PERSON_NAME];
    snprintf ( personname, sizeof(personname), "internal@%s.net", company.c_str () );
    if ( game->GetWorld ()->GetPerson ( personname ) ) return;
    Person *p = game->GetWorld ()->CreatePerson ( personname, pas ? pas->ip : (char *) IP_UPLINKINTERNALSERVICES );
    p->SetIsTargetable ( false );
}

// 'lazy': built on demand for a story (possibly in an old save): a missing company is created bare.
Computer *BuildServer ( const Entry &e, bool lazy = false )
{
    const RiJson &j = e.json;
    if ( !j.GetBool ( "enabled", true ) ) return NULL;
    if ( !lazy && j.GetBool ( "lazy", false ) ) return NULL;

    std::string name = Str ( j, "name" );
    if ( name.empty () || name.size () >= SIZE_COMPUTER_NAME ) { Warn ( e.source, j.line, "server \"" + e.key + "\" needs a \"name\" of 1 to 63 characters (skipped)" ); return NULL; }
    if ( game->GetWorld ()->GetComputer ( Ch ( name ) ) ) { Warn ( e.source, j.line, "a computer called \"" + name + "\" already exists (skipped)" ); return NULL; }
    std::string company = Str ( j, "company", "Government" );
    if ( lazy && !company.empty () && company.size () < SIZE_COMPANY_NAME && !game->GetWorld ()->GetCompany ( Ch ( company ) ) ) {
        Company *c = new Company ();
        c->SetName ( Ch ( company ) );
        // A shell: type "unknown", like the companies behind personal computers. The mission
        // generator never picks those as employers (it would look for internal@<name>.net).
        c->SetSize ( COMPANYSIZE_AVERAGE );
        c->SetTYPE ( COMPANYTYPE_UNKNOWN );
        c->SetGrowth ( COMPANYGROWTH_AVERAGE );
        c->SetAlignment ( COMPANYALIGNMENT_AVERAGE );
        game->GetWorld ()->CreateCompany ( c );
        EnsureInternalContact ( company, NULL );    // mission generators pick it as an employer
    }
    if ( !CheckCompany ( company, j, e.source ) ) return NULL;

    // Phase 2 (story servers): "location": "generated" takes WorldGenerator::GenerateLocation, as
    // PlotGenerator::Initialise_Andromeda does (map position first, then the address).
    VLocation *vl = Str ( j, "location" ) == "generated" ? WorldGenerator::GenerateLocation () : MakeLocation ( j, e.source );
    if ( !vl ) return NULL;

    Computer *comp = new Computer ();
    comp->SetName ( Ch ( name ) );
    comp->SetCompanyName ( Ch ( company ) );
    comp->SetIP ( vl->ip );
    ApplyComputerFields ( comp, j, COMPUTER_TYPE_UNKNOWN, 15, COMPUTER_TRACEACTION_DISCONNECT, e.source );
    game->GetWorld ()->CreateComputer ( comp );

    // Phase 2: "contact": true puts the company's "internal@<company>.net" address on this server.
    if ( j.GetBool ( "contact", false ) ) EnsureInternalContact ( company, comp );

    PasswordMap passwords;
    AddAccounts ( comp, j.Get ( "accounts" ), passwords, e.source );
    AddScreens ( comp, j, passwords, e.source );
    AddStaticRecords ( comp, j, e.source );
    AddFiles ( comp, j, e.source );
    AddLogs ( comp, j );
    return comp;
}

// Phase 2 (story companies): a "staff" step picks a random CEO, then a random administrator, as
// PlotGenerator::Initialise_ARC does at that point of the company ("targetable": false hides both).
void BuildCompanyStaff ( const std::string &company, const RiJson &spec, const std::string &source )
{
    std::string c = company;
    Company *co = game->GetWorld ()->GetCompany ( Ch ( c ) );
    bool targetable = spec.GetBool ( "targetable", true );
    Person *ceo = WorldGenerator::GetRandomPerson ();
    if ( ceo && !targetable ) ceo->SetIsTargetable ( false );
    if ( ceo && co ) co->SetBoss ( ceo->name );
    Person *admin = WorldGenerator::GetRandomPerson ();
    if ( admin && !targetable ) admin->SetIsTargetable ( false );
    if ( admin && co ) co->SetAdmin ( admin->name );
    if ( !ceo || !admin ) Warn ( source, spec.line, "no random person for the CEO or administrator of \"" + company + "\"" );
}

// Phase 2 (story companies): what a server step changes on the computer it built: "targetable",
// "add_systems" (entries of an existing high-security screen) and "add_screens" (screens at an index).
void ApplyServerStep ( Computer *comp, const RiJson &spec, const std::string &source )
{
    if ( !comp || !spec.IsObject () ) return;
    if ( spec.Has ( "targetable" ) ) comp->SetIsTargetable ( spec.GetBool ( "targetable", true ) );
    if ( const RiJson *list = spec.Get ( "add_systems" ) ) {
        for ( size_t i = 0; list->IsArray () && i < list->items.size (); ++i ) {
            const RiJson &a = list->items[i];
            int screen = Num ( a, "screen", 0 );
            ComputerScreen *cs = comp->screens.ValidIndex ( screen ) ? comp->screens.GetData ( screen ) : NULL;
            HighSecurityScreen *hs = dynamic_cast<HighSecurityScreen *> ( cs );
            if ( !hs ) { Warn ( source, a.line, "\"add_systems\": screen " + IntStr ( screen ) + " of " + comp->name.str () + " is not a high-security screen" ); continue; }
            std::string name = Str ( a, "name", "Security system" );
            hs->AddSystem ( Ch ( name ), Num ( a, "page", -1 ) );
        }
    }
    if ( const RiJson *list = spec.Get ( "add_screens" ) ) {
        PasswordMap passwords;
        ScreenBuild b;
        b.source = &source;
        b.title = comp->companyname.str ();
        b.passwords = &passwords;
        for ( size_t i = 0; list->IsArray () && i < list->items.size (); ++i ) {
            const RiJson &a = list->items[i];
            int index = Num ( a, "index", -1 );
            if ( index < 0 ) { Warn ( source, a.line, "\"add_screens\" entry needs an \"index\"" ); continue; }
            if ( comp->screens.ValidIndex ( index ) ) { Warn ( source, a.line, "screen " + IntStr ( index ) + " of " + comp->name.str () + " is already used" ); continue; }
            ComputerScreen *cs = BuildScreen ( a, b );
            if ( cs ) comp->AddComputerScreen ( cs, index );
        }
    }
}

// Templates for a company's servers (the vanilla generators).
void BuildCompanyServer ( const std::string &company, const RiJson &spec, const std::string &source )
{
    if ( spec.IsObject () && spec.Has ( "staff" ) ) { BuildCompanyStaff ( company, spec, source ); return; }
    std::string kind = Lower ( spec.IsString () ? spec.string : spec.GetString ( "template", "" ) );
    int count = spec.IsObject () ? Num ( spec, "count", 1 ) : 1;
    std::string c = company;
    for ( int i = 0; i < count; ++i ) {
        Computer *made = NULL;
        if      ( kind == "publicaccess" ) made = WorldGenerator::GeneratePublicAccessServer ( Ch ( c ) );
        else if ( kind == "internal" )     made = WorldGenerator::GenerateInternalServicesMachine ( Ch ( c ) );
        else if ( kind == "mainframe" )    made = WorldGenerator::GenerateCentralMainframe ( Ch ( c ) );
        else if ( kind == "bank" )         made = WorldGenerator::GeneratePublicBankServer ( Ch ( c ) );
        else if ( kind == "terminal" )     made = WorldGenerator::GenerateComputer ( Ch ( c ) );
        else if ( kind == "lan" && spec.IsObject () && spec.GetString ( "difficulty", "" ) == "by_size" ) {
            made = WorldGenerator::GenerateLAN ( Ch ( c ) );       // phase 2: 4 above size 40, else size / 10
        }
        else if ( kind == "lan" ) {
            int difficulty = spec.IsObject () && spec.Has ( "difficulty" ) ? Num ( spec, "difficulty", 0 )
                                                                           : NumberGenerator::RandomNumber ( 5 );
            if ( difficulty < 0 ) difficulty = 0;
            if ( difficulty > 4 ) difficulty = 4;
            made = LanGenerator::GenerateLAN ( Ch ( c ), difficulty );
        }
        else if ( RiWorldHasTemplate ( kind.c_str () ) ) {
            // Phase 2: any other template id from data/servertemplates/ (a mod's own kind, or "fileserver").
            made = RiWorldBuildTemplateFromData ( kind.c_str (), c.c_str () );
            if ( !made ) { Warn ( source, spec.line, "server template \"" + kind + "\" built nothing" ); return; }
        }
        else { Warn ( source, spec.line, "unknown server template \"" + kind + "\"" ); return; }
        ApplyServerStep ( made, spec, source );
    }
}

void BuildCompany ( const Entry &e )
{
    const RiJson &j = e.json;
    if ( !j.GetBool ( "enabled", true ) ) return;
    std::string name = L1 ( e.key );
    if ( name.size () >= SIZE_COMPANY_NAME ) { Warn ( e.source, j.line, "company name \"" + name + "\" is too long (skipped)" ); return; }
    if ( game->GetWorld ()->GetCompany ( Ch ( name ) ) ) { Warn ( e.source, j.line, "company \"" + name + "\" already exists (skipped)" ); return; }

    // Without "exact_rand": true the three random defaults are drawn even when the entry gives the value
    // (as every world so far was made); with it, only for what it leaves out, as the C++ it stands in
    // for (phase 2, story companies: the same rand () sequence either way).
    bool exact = j.GetBool ( "exact_rand", false );
    int size      = exact && j.Has ( "size" )      ? Num ( j, "size", 0 )      : Num ( j, "size",      (int) NumberGenerator::RandomNormalNumber ( COMPANYSIZE_AVERAGE,      COMPANYSIZE_RANGE ) );
    int growth    = exact && j.Has ( "growth" )    ? Num ( j, "growth", 0 )    : Num ( j, "growth",    (int) NumberGenerator::RandomNormalNumber ( COMPANYGROWTH_AVERAGE,    COMPANYGROWTH_RANGE ) );
    int alignment = exact && j.Has ( "alignment" ) ? Num ( j, "alignment", 0 ) : Num ( j, "alignment", (int) NumberGenerator::RandomNormalNumber ( COMPANYALIGNMENT_AVERAGE, COMPANYALIGNMENT_RANGE ) );
    int type      = Lookup ( kCompanyTypes, j.Get ( "type" ), COMPANYTYPE_COMMERCIAL, e.source, "company type" );

    std::string boss = Str ( j, "boss" );
    if ( boss.size () >= SIZE_PERSON_NAME ) { Warn ( e.source, j.line, "boss name is too long (ignored)" ); boss.clear (); }

    const RiJson *servers = j.Get ( "servers" );
    if ( !servers ) {
        // The vanilla set: public access, internal services, mainframe, LAN, terminals, contact address.
        Company *c = WorldGenerator::GenerateCompany ( Ch ( name ), size, type, growth, alignment );
        if ( c && !boss.empty () ) c->SetBoss ( Ch ( boss ) );
        return;
    }

    Company *company = new Company ();
    company->SetName ( Ch ( name ) );
    company->SetSize ( size );
    company->SetTYPE ( type );
    company->SetGrowth ( growth );
    company->SetAlignment ( alignment );
    if ( !boss.empty () ) company->SetBoss ( Ch ( boss ) );
    game->GetWorld ()->CreateCompany ( company );

    if ( servers->IsArray () ) {
        for ( size_t i = 0; i < servers->items.size (); ++i ) BuildCompanyServer ( name, servers->items[i], e.source );
    }
    else Warn ( e.source, servers->line, "\"servers\" must be an array" );

    // Contact address on the public access server, as the vanilla generator does. "contact": false
    // leaves it to a server of the company ("contact": true there), like the vanilla OCP server.
    if ( j.GetBool ( "contact", true ) ) {
        char *pas = NameGenerator::GeneratePublicAccessServerName ( Ch ( name ) );
        Computer *comp = game->GetWorld ()->GetComputer ( pas );
        EnsureInternalContact ( name, comp );
    }
    company->Grow ( 0 );
}

const NamedValue kLanSystems[] = {
    { "router", 0 }, { "hub", 1 }, { "terminal", 2 }, { "mainserver", 3 }, { "authentication", 4 },
    { "lock", 5 }, { "isolationbridge", 6 }, { "sessionkeyserver", 7 }, { "radiotransmitter", 8 },
    { "radioreceiver", 9 }, { "faxprinter", 10 }, { "modem", 11 }, { "logserver", 12 }, { NULL, -1 } };

int AddLanSystem ( LanComputer *comp, LanCluster *cluster, const RiJson &s, const std::string &source )
{
    int kind = Lookup ( kLanSystems, s.Get ( "type" ), -1, source, "LAN system type" );
    int x = Num ( s, "x", 0 ), y = Num ( s, "y", 0 ), sec = Num ( s, "security", 1 );
    switch ( kind ) {
        case 0:  return LanGenerator::GenerateRouter           ( comp, cluster, x, y, sec );
        case 1:  return LanGenerator::GenerateHUB              ( comp, cluster, x, y, sec );
        case 2:  return LanGenerator::GenerateTerminal         ( comp, cluster, x, y, sec );
        case 3:  return LanGenerator::GenerateMainServer       ( comp, cluster, x, y, sec );
        case 4:  return LanGenerator::GenerateAuthentication   ( comp, cluster, x, y, sec );
        case 5:  return LanGenerator::GenerateLock             ( comp, cluster, x, y, sec );
        case 6:  return LanGenerator::GenerateIsolationBridge  ( comp, cluster, x, y, sec );
        case 7:  return LanGenerator::GenerateSessionKeyServer ( comp, cluster, x, y, sec );
        case 8:  return LanGenerator::GenerateRadioTransmitter ( comp, cluster, x, y, sec );
        case 9:  return LanGenerator::GenerateRadioReceiver    ( comp, cluster, x, y, sec );
        case 10: return LanGenerator::GenerateFaxPrinter       ( comp, cluster, x, y, sec );
        case 11: {
            std::string phone = Str ( s, "phone" );
            if ( phone.size () >= 3 ) return LanGenerator::GenerateModem ( comp, cluster, x, y, sec, Ch ( phone ), phone.size () + 1 );
            return LanGenerator::GenerateModem ( comp, cluster, x, y, sec );
        }
        case 12: return LanGenerator::GenerateLogServer        ( comp, cluster, x, y, sec );
    }
    return -1;
}

void BuildLan ( const Entry &e )
{
    const RiJson &j = e.json;
    if ( !j.GetBool ( "enabled", true ) ) return;

    std::string company = Str ( j, "company" );
    if ( company.empty () ) { Warn ( e.source, j.line, "LAN \"" + e.key + "\" needs a \"company\" (skipped)" ); return; }
    if ( !game->GetWorld ()->GetCompany ( Ch ( company ) ) ) {
        if ( company.size () >= SIZE_COMPANY_NAME ) { Warn ( e.source, j.line, "company name too long (skipped)" ); return; }
        int size      = (int) NumberGenerator::RandomNormalNumber ( COMPANYSIZE_AVERAGE,      COMPANYSIZE_RANGE );
        int growth    = (int) NumberGenerator::RandomNormalNumber ( COMPANYGROWTH_AVERAGE,    COMPANYGROWTH_RANGE );
        int alignment = (int) NumberGenerator::RandomNormalNumber ( COMPANYALIGNMENT_AVERAGE, COMPANYALIGNMENT_RANGE );
        WorldGenerator::GenerateCompany ( Ch ( company ), size, COMPANYTYPE_COMMERCIAL, growth, alignment );
    }

    const RiJson *systems = j.Get ( "systems" );
    if ( !systems ) {
        // A random cluster, like the LANs every company gets.
        int difficulty = Num ( j, "difficulty", NumberGenerator::RandomNumber ( 5 ) );
        if ( difficulty < 0 ) difficulty = 0;
        if ( difficulty > 4 ) difficulty = 4;
        Computer *comp = LanGenerator::GenerateLAN ( Ch ( company ), difficulty );
        if ( comp && j.Has ( "name" ) ) Warn ( e.source, j.line, "\"name\" is only used with \"systems\"; random LANs are named after the company" );
        return;
    }
    if ( !systems->IsArray () || systems->items.empty () ) { Warn ( e.source, systems->line, "\"systems\" must be a non-empty array (skipped)" ); return; }

    std::string name = Str ( j, "name" );
    if ( name.empty () ) name = NameGenerator::GenerateLANName ( Ch ( company ) );
    if ( name.size () >= SIZE_COMPUTER_NAME || game->GetWorld ()->GetComputer ( Ch ( name ) ) ) {
        Warn ( e.source, j.line, "LAN name \"" + name + "\" is too long or already used (skipped)" ); return;
    }

    RiJson lanDefaults = j;
    if ( !lanDefaults.Has ( "listed" ) ) { RiJson f; f.type = RiJson::BOOL; f.boolean = false; lanDefaults.members.push_back ( std::make_pair ( std::string ( "listed" ), f ) ); }
    VLocation *vl = MakeLocation ( lanDefaults, e.source );
    if ( !vl ) return;

    LanComputer *comp = new LanComputer ();
    comp->SetName ( Ch ( name ) );
    comp->SetCompanyName ( Ch ( company ) );
    comp->SetIP ( vl->ip );
    if ( !j.Has ( "security" ) ) {
        comp->security.AddSystem ( SECURITY_TYPE_PROXY, 5 );
        comp->security.AddSystem ( SECURITY_TYPE_MONITOR, 5 );
    }
    ApplyComputerFields ( comp, j, COMPUTER_TYPE_LAN, TRACESPEED_LAN, COMPUTER_TRACEACTION_DISCONNECT | COMPUTER_TRACEACTION_LEGAL, e.source );
    comp->SetTYPE ( COMPUTER_TYPE_LAN );
    game->GetWorld ()->CreateComputer ( comp );

    // Systems: ids map to cluster indices.
    LanCluster *cluster = new LanCluster ();
    std::map<std::string, int> ids;
    std::vector<int> indexOf ( systems->items.size (), -1 );
    for ( size_t i = 0; i < systems->items.size (); ++i ) {
        const RiJson &s = systems->items[i];
        int index = AddLanSystem ( comp, cluster, s, e.source );
        indexOf[i] = index;
        if ( index < 0 || !cluster->systems.ValidIndex ( index ) ) continue;
        LanComputerSystem *sys = cluster->systems.GetData ( index );
        const RiJson *data = s.Get ( "data" );
        if ( data && data->IsArray () ) {
            if ( data->items.size () > 0 ) sys->data1 = Num ( &data->items[0], sys->data1 );
            if ( data->items.size () > 1 ) sys->data2 = Num ( &data->items[1], sys->data2 );
            if ( data->items.size () > 2 ) sys->data3 = Num ( &data->items[2], sys->data3 );
        }
        std::string id = s.GetString ( "id", "" );
        if ( !id.empty () ) ids[id] = index;
        ids[IntStr ( (int) i )] = index;
    }

    struct Ref { static int Get ( const RiJson *v, const std::map<std::string, int> &ids ) {
        if ( !v ) return -1;
        std::string key = v->IsNumber () ? IntStr ( (int) v->number ) : v->string;
        std::map<std::string, int>::const_iterator it = ids.find ( key );
        return it == ids.end () ? -1 : it->second;
    } };

    const RiJson *links = j.Get ( "links" );
    if ( links && links->IsArray () ) {
        for ( size_t i = 0; i < links->items.size (); ++i ) {
            const RiJson &l = links->items[i];
            int from = Ref::Get ( l.Get ( "from" ), ids ), to = Ref::Get ( l.Get ( "to" ), ids );
            float fx = (float) ( l.Get ( "from_x" ) ? l.Get ( "from_x" )->number : 0.5 ), fy = (float) ( l.Get ( "from_y" ) ? l.Get ( "from_y" )->number : 1.0 );
            float tx = (float) ( l.Get ( "to_x" )   ? l.Get ( "to_x" )->number   : 0.5 ), ty = (float) ( l.Get ( "to_y" )   ? l.Get ( "to_y" )->number   : 0.0 );
            int sec = Num ( l, "security", 1 );
            if ( from < 0 || to < 0 || !cluster->VerifyLanLink ( from, fx, fy, to, tx, ty, sec ) ) {
                Warn ( e.source, l.line, "invalid LAN link (skipped)" ); continue;
            }
            cluster->AddLanLink ( from, fx, fy, to, tx, ty, sec );
        }
    }

    for ( size_t i = 0; i < systems->items.size (); ++i ) {
        const RiJson *subnets = systems->items[i].Get ( "subnets" );
        if ( !subnets || !subnets->IsArray () || indexOf[i] < 0 ) continue;
        LanComputerSystem *sys = cluster->systems.GetData ( indexOf[i] );
        for ( size_t k = 0; k < subnets->items.size (); ++k ) {
            int target = Ref::Get ( &subnets->items[k], ids );
            if ( target >= 0 ) sys->validSubnets.PutData ( target );
        }
    }

    cluster->Merge ( comp );
    delete cluster;

    for ( size_t i = 0; i < systems->items.size (); ++i ) {
        std::string hide = Str ( systems->items[i], "hide" );
        if ( !hide.empty () && indexOf[i] >= 0 ) LanGenerator::HideData ( comp, indexOf[i], Ch ( hide ) );
    }

    PasswordMap passwords;
    const RiJson *accounts = j.Get ( "accounts" );
    if ( accounts ) AddAccounts ( comp, accounts, passwords, e.source );
    else {
        Record *record = new Record ();
        record->AddField ( RECORDBANK_NAME, RECORDBANK_ADMIN );
        record->AddField ( RECORDBANK_PASSWORD, NameGenerator::GenerateComplexPassword () );
        record->AddField ( RECORDBANK_SECURITY, "1" );
        comp->recordbank.AddRecord ( record );
    }
    if ( !j.Has ( "files" ) && !j.Has ( "random_files" ) ) {
        RiJson f; f.type = RiJson::NUMBER; f.number = (int) NumberGenerator::RandomNormalNumber ( 10, 5 );
        RiJson withFiles = j; withFiles.members.push_back ( std::make_pair ( std::string ( "random_files" ), f ) );
        AddFiles ( comp, withFiles, e.source );
    }
    else AddFiles ( comp, j, e.source );
    AddLogs ( comp, j );
}

bool Applies ( const RiJson &pr, Person *person, bool isplayer )
{
    std::string who = Lower ( pr.GetString ( "who", "everyone" ) );
    bool agent = person->rating.uplinkrating > 0 || isplayer;
    if ( who == "people" && agent ) return false;
    if ( who == "agents" && !agent ) return false;
    if ( isplayer && !pr.GetBool ( "player", true ) ) return false;
    int chance = Num ( pr, "chance", 100 );
    if ( !isplayer && NumberGenerator::RandomNumber ( 100 ) >= chance ) return false;
    return true;
}

} // namespace


// ---- public ------------------------------------------------------------------

void RiWorldDataLoad ()
{
    g_companies.entries.clear ();
    g_servers.entries.clear ();
    g_lans.entries.clear ();
    g_world = RiJson ();
    g_world.type = RiJson::OBJECT;

    RiForEachDataFile ( "data/world/", WorldFileFn, NULL );
    RiForEachDataFile ( g_companies.folder, CollectFn, &g_companies );
    RiForEachDataFile ( g_servers.folder, CollectFn, &g_servers );
    RiForEachDataFile ( g_lans.folder, CollectFn, &g_lans );
    g_lazyServers.entries.clear ();
    RiForEachDataFile ( g_lazyServers.folder, CollectFn, &g_lazyServers );
    g_templates.entries.clear ();
    RiForEachDataFile ( g_templates.folder, CollectFn, &g_templates );

    RiLanDataLoad ();      // phase 2: data/lantemplates/ (landata.cpp)
    printf ( "DATA : world data: %d companies, %d servers, %d LANs, %d server templates\n",
             (int) g_companies.entries.size (), (int) g_servers.entries.size (), (int) g_lans.entries.size (),
             (int) g_templates.entries.size () );
}

int RiWorldSetting ( const char *key, int def )
{
    const RiJson *v = g_world.Get ( key );
    if ( !v || !v->IsNumber () ) return def;
    int n = (int) v->number;
    if ( n < 0 ) return def;
    // The generators pick random people and companies, so a world needs a few.
    if ( strcmp ( key, "people" ) == 0 && n < 10 ) n = 10;
    if ( strcmp ( key, "random_companies" ) == 0 && n < 1 ) n = 1;
    return n;
}

int RiWorldDataCount ( const char *kind )
{
    if ( strcmp ( kind, "companies" ) == 0 ) return (int) g_companies.entries.size ();
    if ( strcmp ( kind, "servers" ) == 0 )   return (int) g_servers.entries.size ();
    if ( strcmp ( kind, "lans" ) == 0 )      return (int) g_lans.entries.size ();
    if ( strcmp ( kind, "templates" ) == 0 ) return (int) g_templates.entries.size ();
    return 0;
}

// Phase 2: entries marked "vanilla": true stand in for a hand-written WorldGenerator function and
// are built at its place in GenerateSpecifics (RiWorldBuildVanilla), never in the loops below.
static bool IsVanilla ( const Entry &e ) { return e.json.GetBool ( "vanilla", false ); }

static bool VanillaFromCode ()
{
    const char *v = getenv ( "RI_VANILLA_FROM_CODE" );
    return v && *v && strcmp ( v, "0" ) != 0;
}

static const Entry *FindEntry ( const Collection &c, const std::string &key )
{
    for ( size_t i = 0; i < c.entries.size (); ++i ) if ( c.entries[i].key == key ) return &c.entries[i];
    return NULL;
}

// A group's name in the report: its company, else its first server id.
static std::string GroupKey ( const char *company, const char *const *serverIds )
{
    return company ? company : ( serverIds && serverIds[0] ? serverIds[0] : "?" );
}

// Which vanilla groups the last world built from data and which from code ("world vanilla").
static std::vector<std::string> s_vanillaReport;
static std::string s_probePending;      // RI_VANILLA_PROBE: the group whose rand_after is still to be taken

static bool VanillaResult ( const char *company, const char *const *serverIds, bool fromData )
{
    std::string line = "vanilla[" + GroupKey ( company, serverIds ) + "]=";
    // A group that is already in the report means a new world (the story companies come after
    // RiWorldAfterGenerateAll, so the end of GenerateAll cannot start the new report).
    for ( size_t i = 0; i < s_vanillaReport.size (); ++i )
        if ( s_vanillaReport[i].compare ( 0, line.size (), line ) == 0 ) { s_vanillaReport.clear (); break; }
    s_vanillaReport.push_back ( line + ( fromData ? "data" : "code" ) );
    return fromData;
}

std::string RiWorldVanillaReport ()
{
    std::string out;
    for ( size_t i = 0; i < s_vanillaReport.size (); ++i ) out += s_vanillaReport[i] + "\n";
    return out;
}

// Phase 2 (story companies): RI_VANILLA_PROBE=1 (tools/ci/vanilla-parity.sh only) checks that a group
// draws exactly the random numbers its C++ did, in a world that is otherwise the same (RI_VANILLA_ONLY:
// a group's map positions depend on the locations already there). Each group starts from srand (its
// name and UPLINK_SEED), and the next rand () after it ("rand_after[<group>]=N" in "world vanilla") is
// taken where the next group starts, at RiWorldGenerateSpecifics (after the Uplink group) and after the
// story companies (RiWorldVanillaProbe). The data and the code world of a seed must give the same numbers. It changes
// the world, so it is never on in a game.
static bool VanillaProbeOn ()
{
    const char *v = getenv ( "RI_VANILLA_PROBE" );
    return v && *v && strcmp ( v, "0" ) != 0;
}

static std::string s_probeSnapshot;

static void VanillaProbeTake ()
{
    if ( s_probePending.empty () || !VanillaProbeOn () ) return;
    s_vanillaReport.push_back ( "rand_after[" + s_probePending + "]=" + IntStr ( rand () ) );
    s_probePending.clear ();
}

void RiWorldVanillaProbe ()
{
    if ( !VanillaProbeOn () ) return;
    VanillaProbeTake ();
    s_probeSnapshot = RiWorldDescribeAll () + RiWorldDescribeFixed () + RiWorldDescribePeople ();
}

std::string RiWorldVanillaSnapshot () { return s_probeSnapshot; }

static void VanillaProbeStart ( const std::string &key )
{
    if ( !VanillaProbeOn () ) return;
    VanillaProbeTake ();
    unsigned int h = 2166136261u;
    const char *seed = getenv ( "UPLINK_SEED" );
    std::string text = key + "/" + ( seed ? seed : "" );
    for ( size_t i = 0; i < text.size (); ++i ) h = ( h ^ (unsigned char) text[i] ) * 16777619u;
    srand ( h );
    s_probePending = key;
}

static bool BuildVanilla ( const char *company, const char *const *serverIds );

bool RiWorldBuildVanilla ( const char *company, const char *const *serverIds )
{
    VanillaProbeStart ( GroupKey ( company, serverIds ) );
    return VanillaResult ( company, serverIds, BuildVanilla ( company, serverIds ) );
}

static bool BuildVanilla ( const char *company, const char *const *serverIds )
{
    if ( VanillaFromCode () ) return false;
    // RI_VANILLA_ONLY=<group>,<group>...: only these groups come from data, the rest from code
    // (tools/ci/vanilla-parity.sh compares whole worlds that differ in nothing else).
    if ( const char *only = getenv ( "RI_VANILLA_ONLY" ) ) {
        std::string list = std::string ( "," ) + only + ",";
        if ( list.find ( "," + GroupKey ( company, serverIds ) + "," ) == std::string::npos ) return false;
    }
    // The whole group comes from data or none of it does, so a mod that removes one entry
    // gets the vanilla function back instead of half a company.
    const Entry *ce = company ? FindEntry ( g_companies, company ) : NULL;
    if ( company && ( !ce || !IsVanilla ( *ce ) || !ce->json.GetBool ( "enabled", true ) ) ) return false;
    for ( int i = 0; serverIds && serverIds[i]; ++i ) {
        const Entry *se = FindEntry ( g_servers, serverIds[i] );
        if ( !se || !IsVanilla ( *se ) || !se->json.GetBool ( "enabled", true ) ) return false;
    }
    if ( ce ) BuildCompany ( *ce );
    for ( int i = 0; serverIds && serverIds[i]; ++i ) BuildServer ( *FindEntry ( g_servers, serverIds[i] ) );
    return true;
}

void RiWorldGenerateSpecifics ()
{
    VanillaProbeTake ();            // phase 2: the Uplink group's rand_after (RI_VANILLA_PROBE only)
    for ( size_t i = 0; i < g_companies.entries.size (); ++i ) if ( !IsVanilla ( g_companies.entries[i] ) ) BuildCompany ( g_companies.entries[i] );
    for ( size_t i = 0; i < g_servers.entries.size (); ++i )   if ( !IsVanilla ( g_servers.entries[i] ) ) BuildServer ( g_servers.entries[i] );
    for ( size_t i = 0; i < g_lans.entries.size (); ++i )      BuildLan ( g_lans.entries[i] );
}

void RiWorldAfterGenerateAll ()
{
    Player *player = game->GetWorld ()->GetPlayer ();
    for ( size_t i = 0; i < g_servers.entries.size (); ++i ) {
        const RiJson &j = g_servers.entries[i].json;
        if ( !j.GetBool ( "player_link", false ) ) continue;
        std::string name = Str ( j, "name" );
        Computer *comp = game->GetWorld ()->GetComputer ( Ch ( name ) );
        if ( comp && player && !player->HasLink ( comp->ip ) ) player->GiveLink ( comp->ip );
    }

    // computer_records (B1): one record per computer that exists now.
    for ( size_t i = 0; i < g_servers.entries.size (); ++i ) {
        const Entry &e = g_servers.entries[i];
        const RiJson *cr = e.json.Get ( "computer_records" );
        if ( !cr || !cr->IsObject () ) continue;
        std::string name = Str ( e.json, "name" );
        Computer *server = game->GetWorld ()->GetComputer ( Ch ( name ) );
        if ( !server ) continue;
        const RiJson *fields = cr->Get ( "fields" );
        if ( !fields || !fields->IsObject () ) { Warn ( e.source, cr->line, "\"computer_records\" needs a \"fields\" object" ); continue; }
        int types = 0;
        const RiJson *t = cr->Get ( "types" );
        if ( t && t->IsArray () ) for ( size_t k = 0; k < t->items.size (); ++k ) {
            if ( t->items[k].IsString () && Lower ( t->items[k].string ) == "unknown" ) types |= 0x10000;
            else types |= Lookup ( kComputerTypes, &t->items[k], 0, e.source, "computer type" );
        }
        else types = COMPUTER_TYPE_PUBLICACCESSSERVER | COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME |
                     COMPUTER_TYPE_PUBLICBANKSERVER | COMPUTER_TYPE_LAN | 0x10000;
        bool listedOnly = cr->GetBool ( "listed_only", false );
        int chance = Num ( *cr, "chance", 100 );

        DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
        for ( int k = 0; k < comps->Size (); ++k ) {
            if ( !comps->ValidIndex ( k ) ) continue;
            Computer *c = comps->GetData ( k );
            if ( !c || c == server ) continue;
            bool match = c->TYPE == COMPUTER_TYPE_UNKNOWN ? ( types & 0x10000 ) != 0 : ( c->TYPE & types ) != 0;
            if ( !match ) continue;
            if ( strcmp ( c->companyname, "Player" ) == 0 ) continue;
            VLocation *vl = game->GetWorld ()->GetVLocation ( c->ip );
            if ( listedOnly && ( !vl || !vl->listed ) ) continue;
            if ( NumberGenerator::RandomNumber ( 100 ) >= chance ) continue;

            PersonContext ctx = { NULL, false, "", c };
            Record *rec = new Record ();
            std::string first = Generate ( cr->Get ( "name" ), ctx, e.source );
            if ( first.empty () ) first = RiWorldHostName ( c );
            rec->AddField ( RECORDBANK_NAME, Ch ( first ) );
            AddRecordFields ( rec, *fields, ctx, e.source );
            server->recordbank.AddRecordSorted ( rec );
        }
        delete comps;
    }

    const char *dump = getenv ( "UPLINK_DUMP_WORLD" );
    if ( !dump || !*dump ) return;
    FILE *f = fopen ( dump, "w" );
    if ( !f ) return;
    for ( size_t i = 0; i < g_companies.entries.size (); ++i ) {
        std::string name = L1 ( g_companies.entries[i].key );
        Company *c = game->GetWorld ()->GetCompany ( Ch ( name ) );
        fprintf ( f, "company\t%s\t%s\n", name.c_str (), c ? "created" : "missing" );
    }
    Collection *cols[2] = { &g_servers, &g_lans };
    for ( int k = 0; k < 2; ++k ) {
        for ( size_t i = 0; i < cols[k]->entries.size (); ++i ) {
            const Entry &e = cols[k]->entries[i];
            if ( k == 1 && !e.json.Has ( "systems" ) ) { fprintf ( f, "lan\t%s\trandom cluster\n", e.key.c_str () ); continue; }
            std::string name = Str ( e.json, "name" );
            Computer *c = name.empty () ? NULL : game->GetWorld ()->GetComputer ( Ch ( name ) );
            if ( !c ) { fprintf ( f, "%s\t%s\tmissing\n", k == 0 ? "server" : "lan", e.key.c_str () ); continue; }
            fprintf ( f, "%s\t%s\t%s\t%s\t%s\tscreens=%d\trecords=%d\tfiles=%d\tlogs=%d\n", k == 0 ? "server" : "lan",
                      e.key.c_str (), c->name.c_str (), c->ip.c_str (), c->companyname.c_str (), c->screens.Size (), c->recordbank.records.Size (),
                      c->databank.NumDataFiles (), c->logbank.logs.Size () );
        }
    }
    fclose ( f );
}

void RiWorldGenerateRecordsForPerson ( const char *personname, bool isplayer )
{
    if ( g_servers.entries.empty () || !game || !game->GetWorld () ) return;
    Person *person = game->GetWorld ()->GetPerson ( (char *) personname );
    if ( !person ) return;

    for ( size_t i = 0; i < g_servers.entries.size (); ++i ) {
        const Entry &e = g_servers.entries[i];
        const RiJson *pr = e.json.Get ( "person_records" );
        if ( !pr || !pr->IsObject () ) continue;
        std::string name = Str ( e.json, "name" );
        Computer *comp = game->GetWorld ()->GetComputer ( Ch ( name ) );
        if ( !comp ) continue;                       // a world made before this server existed
        if ( !Applies ( *pr, person, isplayer ) ) continue;

        const RiJson *fields = isplayer && pr->Has ( "player_fields" ) ? pr->Get ( "player_fields" ) : pr->Get ( "fields" );
        if ( !fields || !fields->IsObject () ) { Warn ( e.source, pr->line, "\"person_records\" needs a \"fields\" object" ); continue; }

        PersonContext ctx = { person, isplayer, "", NULL };
        Record *rec = new Record ();
        rec->AddField ( RECORDBANK_NAME, person->name );
        AddRecordFields ( rec, *fields, ctx, e.source );
        std::string sortfield = Str ( *pr, "sort_by", RECORDBANK_NAME );
        comp->recordbank.AddRecordSorted ( rec, Ch ( sortfield ) );
    }
}

Computer *RiWorldEnsureServer ( const char *id )
{
    if ( !id || !game || !game->GetWorld () ) return NULL;
    Collection *cols [2] = { &g_lazyServers, &g_servers };
    for ( int c = 0; c < 2; ++c ) {
        for ( size_t i = 0; i < cols [c]->entries.size (); ++i ) {
            const Entry &e = cols [c]->entries [i];
            if ( e.key != id ) continue;
            std::string name = Str ( e.json, "name" );
            Computer *comp = game->GetWorld ()->GetComputer ( Ch ( name ) );
            return comp ? comp : BuildServer ( e, true );
        }
    }
    printf ( "DATA : no server with id \"%s\" in data/servers or data/story/servers\n", id );
    return NULL;
}

std::string RiWorldServerName ( const char *id )
{
    Collection *cols [2] = { &g_lazyServers, &g_servers };
    for ( int c = 0; c < 2; ++c )
        for ( size_t i = 0; i < cols [c]->entries.size (); ++i )
            if ( cols [c]->entries [i].key == ( id ? id : "" ) ) return Str ( cols [c]->entries [i].json, "name" );
    return "";
}

bool RiWorldIsExcludedCompany ( const char *companyname )
{
    if ( RiIsTrainingCompany ( companyname ) ) return true;          // C6: the Training Range never hosts a mission
    // Read from the data (not from generation state) so it also holds after a save is loaded.
    for ( size_t i = 0; i < g_companies.entries.size (); ++i ) {
        const Entry &e = g_companies.entries[i];
        if ( !e.json.GetBool ( "mission_target", true ) && L1 ( e.key ) == companyname ) return true;
    }
    return false;
}

// ---- server templates (phase 2) ------------------------------------------------------------
//
// data/servertemplates/*.json: the random servers every company (and person) gets. The builder runs
// in a fixed order that is the order the C++ templates drew random numbers in: name, (reuse an
// existing computer), location, trace speed, security, screens, databank size, random files, random
// logs, accounts. Format: docs/reimagined/MODDING.md, "Server templates".

namespace {

std::map<std::string, std::pair<int, int> > s_templateCounts;     // id -> (built from data, fell back to code)
int s_templateForce = -1;

bool TemplatesFromCode ()
{
    if ( s_templateForce >= 0 ) return s_templateForce == 1;
    const char *v = getenv ( "RI_TEMPLATES_FROM_CODE" );
    return v && *v && strcmp ( v, "0" ) != 0;
}

std::string Latin1ToUtf8 ( const std::string &in )
{
    std::string out;
    for ( size_t i = 0; i < in.size (); ++i ) {
        unsigned char c = (unsigned char) in[i];
        if ( c < 0x80 ) out += (char) c;
        else { out += (char) ( 0xC0 | ( c >> 6 ) ); out += (char) ( 0x80 | ( c & 0x3F ) ); }
    }
    return out;
}

struct TplTokens { std::string owner, computer, ip; };

// {company}, {person} and {owner}: the name the template was called with; {computer}: the new
// computer's name; {ip}: its address; {lb} / {rb}: braces. No token draws a random number.
std::string TplExpand ( const std::string &in, const TplTokens &t )
{
    std::string out;
    for ( size_t i = 0; i < in.size (); ++i ) {
        if ( in[i] != '{' ) { out += in[i]; continue; }
        size_t end = in.find ( '}', i );
        if ( end == std::string::npos ) { out += in.substr ( i ); break; }
        std::string tok = in.substr ( i + 1, end - i - 1 );
        if      ( tok == "company" || tok == "person" || tok == "owner" ) out += t.owner;
        else if ( tok == "computer" ) out += t.computer;
        else if ( tok == "ip" )       out += t.ip;
        else if ( tok == "lb" )       out += "{";
        else if ( tok == "rb" )       out += "}";
        else out += "{" + tok + "}";
        i = end;
    }
    return out;
}

// Expands the tokens in every string value (not the keys) of a copy of the template. The JSON holds
// UTF-8, so the (Latin-1) names go in as UTF-8 and come out as Latin-1 again through Str ().
void TplExpandAll ( RiJson &j, const TplTokens &utf8 )
{
    if ( j.IsString () ) { if ( j.string.find ( '{' ) != std::string::npos ) j.string = TplExpand ( j.string, utf8 ); return; }
    for ( size_t i = 0; i < j.items.size (); ++i ) TplExpandAll ( j.items[i], utf8 );
    for ( size_t i = 0; i < j.members.size (); ++i ) TplExpandAll ( j.members[i].second, utf8 );
}

// A number as Num () does it, or { "normal": mean, "range": r } / { "normal": mean, "variance": v }
// for (int) RandomNormalNumber ( mean, r ) with r = mean * v, as the C++ templates write it.
int TplNum ( const RiJson *v, int def )
{
    if ( v && v->IsObject () && v->Has ( "normal" ) ) {
        double mean = v->Get ( "normal" )->number;
        const RiJson *var = v->Get ( "variance" );
        const RiJson *range = v->Get ( "range" );
        float r = var && var->IsNumber () ? (float) ( mean * var->number ) : range && range->IsNumber () ? (float) range->number : 0.0f;
        return (int) NumberGenerator::RandomNormalNumber ( (float) mean, r );
    }
    return Num ( v, def );
}

// The voice phone system's address: a phone number, drawn exactly as GenerateVoicePhoneSystem does.
VLocation *TplPhoneLocation ()
{
	int x, y;
	WorldGenerator::GenerateValidMapPos ( x, y );
	char ip [SIZE_VLOCATION_IP];
	UplinkSnprintf ( ip, sizeof ( ip ), "(0%d%d%d%d)%d%d%d%d%d%d", NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10),
																	NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10) );
	VLocation *vl = new VLocation ();
	vl->SetPLocation ( x, y );
	vl->SetIP ( ip );
	game->GetWorld ()->CreateVLocation ( vl );
	return vl;
}

// "random_files": { "count", "size", "encrypted", "compressed" }: each file draws its type, size,
// encrypted and compressed flags, title, then the encryption and compression levels, like the
// internal services machine and central mainframe templates.
void TplRandomFiles ( Computer *comp, const RiJson &j )
{
    if ( j.Has ( "databank_size" ) ) comp->databank.SetSize ( TplNum ( j.Get ( "databank_size" ), 100 ) );
    const RiJson *rf = j.Get ( "random_files" );
    if ( !rf || !rf->IsObject () ) return;
    int numfiles = TplNum ( rf->Get ( "count" ), 0 );
    int encmax = Num ( *rf, "encrypted", 5 ), compmax = Num ( *rf, "compressed", 5 );
    if ( encmax < 1 ) encmax = 1;
    if ( compmax < 1 ) compmax = 1;
    for ( int i = 0; i < numfiles; ++i ) {
		int TYPE = NumberGenerator::RandomNumber ( 2 ) + 1;
		int size = TplNum ( rf->Get ( "size" ), 1 );
		int encrypted = NumberGenerator::RandomNumber ( 2 );
		int compressed = NumberGenerator::RandomNumber ( 2 );
		char *datatitle = NameGenerator::GenerateDataName ( comp->companyname, TYPE );

		Data *data = new Data ();
		data->SetTitle ( datatitle );
		data->SetDetails ( TYPE, size, (encrypted ? NumberGenerator::RandomNumber ( encmax ) : 0),
									   (compressed ? NumberGenerator::RandomNumber ( compmax ) : 0) );
		if ( !comp->databank.PutData ( data ) ) delete data;
    }
}

int TplClamp ( int v, const RiJson &r )
{
    int hi = Num ( r, "max", 5 ), lo = Num ( r, "min", 1 );
    if ( v > hi ) v = hi;
    if ( v < lo ) v = lo;
    return v;
}

// lanDifficulty: for a template of type "lan" (phase 2, data/lantemplates/), the difficulty of the random
// cluster LanGenerator::GenerateLANCluster builds right after the computer is created.
Computer *BuildTemplateJson ( const RiJson &j, const std::string &src, const std::string &kind, const char *owner, int lanDifficulty )
{
    if ( !owner || !*owner ) return NULL;

    TplTokens t;
    t.owner = owner;
    std::string name = TplExpand ( Str ( j, "name" ), t );
    if ( name.empty () ) { Warn ( src, j.line, "server template \"" + kind + "\" has no \"name\"" ); return NULL; }
    if ( name.size () >= MAX_COMPUTERNAME ) name.resize ( MAX_COMPUTERNAME - 1 );

    if ( j.GetBool ( "reuse_existing", false ) ) {
        Computer *existing = game->GetWorld ()->GetComputer ( Ch ( name ) );
        if ( existing ) return existing;
    }

    // Rules by company size need the company; check before drawing any random number.
    Company *company = NULL;
    if ( j.Has ( "security_by_size" ) || j.Has ( "trace_action_by_size" ) ) {
        company = game->GetWorld ()->GetCompany ( (char *) owner );
        if ( !company ) { Warn ( src, j.line, std::string ( "server template \"" ) + kind + "\": no company \"" + owner + "\"" ); return NULL; }
    }

    VLocation *vl = Lower ( Str ( j, "location" ) ) == "phone" ? TplPhoneLocation () : WorldGenerator::GenerateLocation ();
    if ( j.Has ( "listed" ) ) vl->SetListed ( j.GetBool ( "listed", true ) );
    if ( j.GetBool ( "create_owner_company", false ) ) game->GetWorld ()->CreateCompany ( (char *) owner );

    int type = Lookup ( kComputerTypes, j.Get ( "type" ), COMPUTER_TYPE_UNKNOWN, src, "computer type" );
    Computer *comp = type == COMPUTER_TYPE_PUBLICBANKSERVER ? new BankComputer () :
                     type == COMPUTER_TYPE_LAN ? new LanComputer () : new Computer ();
    comp->SetTYPE ( type );
    comp->SetName ( Ch ( name ) );
    comp->SetCompanyName ( (char *) owner );
    if ( j.Has ( "trace_speed" ) ) comp->SetTraceSpeed ( TplNum ( j.Get ( "trace_speed" ), 0 ) );
    if ( j.Has ( "trace_action" ) ) comp->SetTraceAction ( TraceAction ( j.Get ( "trace_action" ), COMPUTER_TRACEACTION_NONE, src ) );
    AddSecurity ( comp, j.Get ( "security" ), src );

    if ( const RiJson *rules = j.Get ( "security_by_size" ) ) {
        for ( size_t i = 0; rules->IsArray () && i < rules->items.size (); ++i ) {
            const RiJson &r = rules->items[i];
            if ( r.Has ( "size_above" ) && !( company->size > Num ( r, "size_above", 0 ) ) ) continue;
            int divide = Num ( r, "divide", 3 );
            if ( divide == 0 ) divide = 1;
            int level = TplClamp ( ( company->size - Num ( r, "size_minus", 0 ) ) / divide, r );
            int stype = Lookup ( kSecurityTypes, r.Get ( "type" ), SECURITY_TYPE_NONE, src, "security type" );
            if ( stype != SECURITY_TYPE_NONE ) comp->security.AddSystem ( stype, level );
        }
    }
    if ( const RiJson *rules = j.Get ( "trace_action_by_size" ) ) {
        for ( size_t i = 0; rules->IsArray () && i < rules->items.size (); ++i ) {
            const RiJson &r = rules->items[i];
            if ( r.Has ( "size_below" ) && !( company->size < Num ( r, "size_below", 0 ) ) ) continue;
            comp->SetTraceAction ( TraceAction ( r.Get ( "action" ), COMPUTER_TRACEACTION_DISCONNECT, src ) );
            break;
        }
    }
    if ( j.Has ( "targetable" ) ) comp->SetIsTargetable ( j.GetBool ( "targetable", true ) );
    if ( const RiJson *list = j.Get ( "untargetable_companies" ) ) {
        for ( size_t i = 0; list->IsArray () && i < list->items.size (); ++i )
            if ( list->items[i].IsString () && L1 ( list->items[i].string ) == owner ) comp->SetIsTargetable ( false );
    }
    if ( j.Has ( "externally_open" ) ) comp->SetIsExternallyOpen ( j.GetBool ( "externally_open", true ) );
    comp->SetIP ( vl->ip );
    game->GetWorld ()->CreateComputer ( comp );

    TplTokens utf8;
    utf8.owner = Latin1ToUtf8 ( owner );
    utf8.computer = Latin1ToUtf8 ( name );
    utf8.ip = Latin1ToUtf8 ( vl->ip.str () );
    RiJson x = j;
    TplExpandAll ( x, utf8 );

    PasswordMap passwords;
    // A LAN's screens come from its systems (LanGenerator::GenerateLANCluster), in the order the C++ makes them.
    if ( type == COMPUTER_TYPE_LAN ) LanGenerator::GenerateLANCluster ( (LanComputer *) comp, lanDifficulty );
    else AddScreens ( comp, x, passwords, src );
    TplRandomFiles ( comp, x );
    AddLogs ( comp, x );
    AddAccounts ( comp, x.Get ( "accounts" ), passwords, src );
    return comp;
}

Computer *BuildTemplate ( const std::string &kind, const char *owner )
{
    const Entry *e = FindEntry ( g_templates, kind );
    if ( !e || !e->json.GetBool ( "enabled", true ) ) return NULL;
    return BuildTemplateJson ( e->json, e->source, kind, owner, 0 );
}

}   // namespace

Computer *RiWorldBuildTemplateJson ( const RiJson &j, const std::string &source, const char *kind, const char *owner, int lanDifficulty )
{
    if ( !game || !game->GetWorld () ) return NULL;
    return BuildTemplateJson ( j, source, kind ? kind : "", owner, lanDifficulty );
}

ComputerScreen *RiWorldBuildScreenJson ( const RiJson &s, int base, const std::string &title, const std::string &source )
{
    ScreenBuild b;
    PasswordMap none;
    b.source = &source;
    b.title = title;
    b.passwords = &none;
    b.base = base;
    return BuildScreen ( s, b );
}

Computer *RiWorldBuildTemplateFromData ( const char *kind, const char *owner )
{
    if ( !kind || !game || !game->GetWorld () ) return NULL;
    Computer *comp = BuildTemplate ( kind, owner );
    std::pair<int, int> &n = s_templateCounts[kind];
    if ( comp ) ++n.first; else ++n.second;
    return comp;
}

Computer *RiWorldBuildTemplate ( const char *kind, const char *owner )
{
    if ( !kind ) return NULL;
    if ( TemplatesFromCode () ) { ++s_templateCounts[kind].second; return NULL; }
    return RiWorldBuildTemplateFromData ( kind, owner );
}

bool RiWorldHasTemplate ( const char *kind )
{
    const Entry *e = kind ? FindEntry ( g_templates, kind ) : NULL;
    return e && e->json.GetBool ( "enabled", true );
}

void RiWorldTemplateForce ( int mode ) { s_templateForce = mode; }

std::string RiWorldTemplateReport ()
{
    std::string out = "templates=" + IntStr ( (int) g_templates.entries.size () ) + " from_code=" + ( TemplatesFromCode () ? "1" : "0" ) + "\n";
    for ( size_t i = 0; i < g_templates.entries.size (); ++i ) {
        const Entry &e = g_templates.entries[i];
        std::pair<int, int> n = s_templateCounts.count ( e.key ) ? s_templateCounts[e.key] : std::make_pair ( 0, 0 );
        out += "template[" + e.key + "] data=" + IntStr ( n.first ) + " code=" + IntStr ( n.second ) +
               ( e.json.GetBool ( "enabled", true ) ? "" : " disabled" ) + " source=" + e.source + "\n";
    }
    for ( std::map<std::string, std::pair<int, int> >::const_iterator it = s_templateCounts.begin (); it != s_templateCounts.end (); ++it )
        if ( !FindEntry ( g_templates, it->first ) )
            out += "template[" + it->first + "] data=0 code=" + IntStr ( it->second.second ) + " missing\n";
    return out;
}
