// ReImagined (phase 2, random LANs): data/lantemplates/*.json builds the random LANs that
// LanGenerator (langenerator.cpp) used to build in C++. See landata.h and docs/reimagined/MODDING.md,
// "Random LANs". Random numbers are drawn in the order of the C++ functions:
//   computer  name, location, (cluster), databank size, files, logs, admin account (RiWorldBuildTemplateJson)
//   system    dial-up location (map position, number), screens (passwords), the LAN system (subnet)
//   layout    the steps in order: systems, links (port), picks, radio frequencies, rotations, merges

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "tosser.h"
#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/lancomputer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/langenerator.h"
#include "world/generator/numbergenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/world/worlddata.h"
#include "reimagined/world/landata.h"

namespace {

// ---- loading -------------------------------------------------------------------------------

struct Entry
{
    std::string key;
    std::string source;
    RiJson json;
};

struct Collection
{
    const char *list;
    const char *what;
    std::vector<Entry> entries;
};

Collection g_computers = { "computers", "LAN computer", std::vector<Entry> () };
Collection g_systems   = { "systems",   "LAN system",   std::vector<Entry> () };
Collection g_layouts   = { "layouts",   "LAN layout",   std::vector<Entry> () };

void Warn ( const std::string &source, int line, const std::string &msg )
{
    if ( line > 0 ) printf ( "DATA : %s:%d: %s\n", source.c_str (), line, msg.c_str () );
    else            printf ( "DATA : %s: %s\n", source.c_str (), msg.c_str () );
}

void Patch ( RiJson &dst, const RiJson &src )
{
    for ( size_t i = 0; i < src.members.size (); ++i ) {
        const std::string &name = src.members[i].first;
        if ( name == "remove" ) continue;
        bool found = false;
        for ( size_t k = 0; k < dst.members.size (); ++k )
            if ( dst.members[k].first == name ) { dst.members[k].second = src.members[i].second; found = true; break; }
        if ( !found ) dst.members.push_back ( src.members[i] );
    }
}

void CollectFn ( const RiJson &root, const std::string &source, int layer, void *context )
{
    Collection *c = (Collection *) context;
    const RiJson *list = root.Get ( c->list );
    if ( !list ) return;
    if ( !list->IsArray () ) { Warn ( source, list->line, std::string ( "\"" ) + c->list + "\" must be an array" ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &item = list->items[i];
        if ( !item.IsObject () ) { Warn ( source, item.line, "entry must be an object (skipped)" ); continue; }
        std::string key = item.GetString ( "id", "" );
        if ( key.empty () ) { Warn ( source, item.line, "entry has no \"id\" (skipped)" ); continue; }
        size_t at = c->entries.size ();
        for ( size_t k = 0; k < c->entries.size (); ++k ) if ( c->entries[k].key == key ) { at = k; break; }
        if ( item.GetBool ( "remove", false ) ) {
            if ( at < c->entries.size () ) c->entries.erase ( c->entries.begin () + at );
            continue;
        }
        if ( at < c->entries.size () ) Patch ( c->entries[at].json, item );
        else {
            Entry e;
            e.key = key;
            e.source = source;
            e.json = item;
            c->entries.push_back ( e );
        }
    }
}

// ---- state: switch, counts, warnings -------------------------------------------------------

int s_force = -1;
std::map<std::string, std::pair<int, int> > s_counts;        // "<part>:<id>" -> (data, code)
std::map<std::string, std::map<int, int> > s_variants;       // layout id -> variant -> times
std::set<std::string> s_warned;

bool FromCode ()
{
    if ( s_force >= 0 ) return s_force == 1;
    const char *v = getenv ( "RI_LANS_FROM_CODE" );
    return v && *v && strcmp ( v, "0" ) != 0;
}

void Count ( const char *part, const std::string &id, bool data )
{
    std::pair<int, int> &n = s_counts[std::string ( part ) + ":" + id];
    if ( data ) ++n.first; else ++n.second;
}

const Entry *Find ( const Collection &c, const std::string &key )
{
    for ( size_t i = 0; i < c.entries.size (); ++i ) if ( c.entries[i].key == key ) return &c.entries[i];
    return NULL;
}

// The entry to build from, or NULL (missing, removed or disabled: one warning per id, then the C++).
const Entry *Usable ( const Collection &c, const std::string &key )
{
    const Entry *e = Find ( c, key );
    if ( e && e->json.GetBool ( "enabled", true ) ) return e;
    std::string k = std::string ( c.list ) + ":" + key;
    if ( !s_warned.count ( k ) ) {
        s_warned.insert ( k );
        printf ( "DATA : data/lantemplates: %s \"%s\" is %s; the C++ builds it\n", c.what, key.c_str (), e ? "disabled" : "missing" );
    }
    return NULL;
}

void WarnOnce ( const std::string &source, int line, const std::string &msg )
{
    std::string k = source + "|" + msg;
    if ( s_warned.count ( k ) ) return;
    s_warned.insert ( k );
    Warn ( source, line, msg );
}

// ---- small helpers -------------------------------------------------------------------------

std::string IntStr ( int n ) { char b[32]; snprintf ( b, sizeof ( b ), "%d", n ); return b; }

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

// A string, or an array of lines joined with '\n' (UTF-8 as in the file).
std::string Text ( const RiJson *v )
{
    if ( !v ) return "";
    if ( v->IsString () ) return v->string;
    std::string out;
    if ( v->IsArray () )
        for ( size_t i = 0; i < v->items.size (); ++i ) { if ( i ) out += "\n"; if ( v->items[i].IsString () ) out += v->items[i].string; }
    return out;
}

int Num ( const RiJson *v, int def ) { return v && v->IsNumber () ? (int) v->number : def; }

struct NamedValue { const char *name; int value; };
const NamedValue kSystemTypes[] = {
    { "router", LANSYSTEM_ROUTER }, { "hub", LANSYSTEM_HUB }, { "terminal", LANSYSTEM_TERMINAL },
    { "mainserver", LANSYSTEM_MAINSERVER }, { "authentication", LANSYSTEM_AUTHENTICATION }, { "lock", LANSYSTEM_LOCK },
    { "isolationbridge", LANSYSTEM_ISOLATIONBRIDGE }, { "sessionkeyserver", LANSYSTEM_SESSIONKEYSERVER },
    { "radiotransmitter", LANSYSTEM_RADIOTRANSMITTER }, { "radioreceiver", LANSYSTEM_RADIORECEIVER },
    { "faxprinter", LANSYSTEM_FAXPRINTER }, { "modem", LANSYSTEM_MODEM }, { "logserver", LANSYSTEM_LOGSERVER }, { NULL, 0 } };

int SystemType ( const std::string &name )
{
    for ( int i = 0; kSystemTypes[i].name; ++i ) if ( name == kSystemTypes[i].name ) return kSystemTypes[i].value;
    return -1;
}

// {company}, {phone}, {lb}, {rb} in every string value of a copy (UTF-8 values).
void ExpandAll ( RiJson &j, const std::map<std::string, std::string> &tokens )
{
    if ( j.IsString () ) {
        if ( j.string.find ( '{' ) == std::string::npos ) return;
        std::string out;
        const std::string &in = j.string;
        for ( size_t i = 0; i < in.size (); ++i ) {
            size_t end = in[i] == '{' ? in.find ( '}', i ) : std::string::npos;
            if ( end == std::string::npos ) { out += in[i]; continue; }
            std::string tok = in.substr ( i + 1, end - i - 1 );
            std::map<std::string, std::string>::const_iterator it = tokens.find ( tok );
            if ( it != tokens.end () ) out += it->second;
            else if ( tok == "lb" ) out += "{";
            else if ( tok == "rb" ) out += "}";
            else out += "{" + tok + "}";
            i = end;
        }
        j.string = out;
        return;
    }
    for ( size_t i = 0; i < j.items.size (); ++i ) ExpandAll ( j.items[i], tokens );
    for ( size_t i = 0; i < j.members.size (); ++i ) ExpandAll ( j.members[i].second, tokens );
}

// "password": { "by_security": { "1": "easy", ... }, "other": "complex" } -> the spec for this security.
void ResolvePasswords ( RiJson &j, int security )
{
    if ( j.IsObject () ) {
        for ( size_t i = 0; i < j.members.size (); ++i ) {
            RiJson &v = j.members[i].second;
            if ( j.members[i].first == "password" && v.IsObject () ) {
                const RiJson *by = v.Get ( "by_security" );
                const RiJson *pick = by ? by->Get ( IntStr ( security ).c_str () ) : NULL;
                std::string spec = pick && pick->IsString () ? pick->string : v.GetString ( "other", "complex" );
                v = RiJson::Str ( spec );
                continue;
            }
            ResolvePasswords ( v, security );
        }
    }
    for ( size_t i = 0; i < j.items.size (); ++i ) ResolvePasswords ( j.items[i], security );
}

// ---- systems -------------------------------------------------------------------------------

// Checks an entry before anything is drawn; false: the C++ builds the system (for a vanilla id).
bool SystemUsable ( const Entry &e, int &type )
{
    const RiJson &j = e.json;
    type = SystemType ( j.GetString ( "type", e.key.c_str () ) );
    const RiJson *screens = j.Get ( "screens" );
    int n = screens && screens->IsArray () ? (int) screens->items.size () : 0;
    std::string why;
    if ( type < 0 ) why = "unknown LAN system type \"" + j.GetString ( "type", e.key.c_str () ) + "\"";
    else if ( n == 0 ) why = "\"screens\" must be a non-empty array";
    else if ( Num ( j.Get ( "entry" ), 0 ) < 0 || Num ( j.Get ( "entry" ), 0 ) >= n ) why = "\"entry\" is not one of its screens";
    else if ( j.Has ( "data_screen" ) && ( Num ( j.Get ( "data_screen" ), -1 ) < 0 || Num ( j.Get ( "data_screen" ), -1 ) >= n ) ) why = "\"data_screen\" is not one of its screens";
    else if ( const RiJson *d = j.Get ( "dialup" ) ) {
        int s = Num ( d->Get ( "screen" ), 0 );
        if ( s < 0 || s >= n ) why = "\"dialup\" \"screen\" is not one of its screens";
    }
    if ( why.empty () ) return true;
    WarnOnce ( e.source, j.line, "LAN system \"" + e.key + "\": " + why + " (skipped)" );
    return false;
}

// A dial-up number: each '#' of the pattern is a random digit, drawn as GenerateModem draws its ten.
std::string DialupNumber ( const std::string &pattern )
{
    int hashes = 0;
    for ( size_t i = 0; i < pattern.size (); ++i ) if ( pattern[i] == '#' ) ++hashes;
    std::string digits;
    if ( hashes == 10 ) {
        // One call with ten RandomNumber arguments, like the C++, so they are evaluated in the same order.
        char d [16];
        UplinkSnprintf ( d, sizeof ( d ), "%d%d%d%d%d%d%d%d%d%d", NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10),
                         NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10), NumberGenerator::RandomNumber (10) );
        digits = d;
    }
    else for ( int i = 0; i < hashes; ++i ) digits += (char) ( '0' + NumberGenerator::RandomNumber ( 10 ) );
    std::string out;
    size_t k = 0;
    for ( size_t i = 0; i < pattern.size (); ++i ) out += pattern[i] == '#' ? digits[k++] : pattern[i];
    return out;
}

int BuildSystem ( const Entry &e, int type, LanComputer *comp, LanCluster *cluster, int x, int y, int security, char *phone, size_t phonesize )
{
    const RiJson &j = e.json;

    // The dial-up location (modems): map position, then the number.
    VLocationSpecial *vl = NULL;
    std::string number;
    if ( const RiJson *d = j.Get ( "dialup" ) ) {
        int mapx, mapy;
        WorldGenerator::GenerateValidMapPos ( mapx, mapy );
        if ( phone && phone[0] == '0' ) number = phone;
        else number = DialupNumber ( d->GetString ( "number", "0####-######" ) );
        if ( number.size () >= SIZE_VLOCATION_IP ) number.resize ( SIZE_VLOCATION_IP - 1 );
        vl = new VLocationSpecial ();
        vl->SetPLocation ( mapx, mapy );
        vl->SetIP ( (char *) number.c_str () );
        game->GetWorld ()->CreateVLocation ( vl );
        vl->SetListed ( false );
        vl->SetComputer ( comp->name );
        if ( phone ) UplinkStrncpy ( phone, number.c_str (), phonesize );
    }

    std::map<std::string, std::string> tokens;
    tokens["company"] = Latin1ToUtf8 ( comp->companyname.str () );
    tokens["phone"] = Latin1ToUtf8 ( number );
    RiJson x2 = *j.Get ( "screens" );
    ExpandAll ( x2, tokens );
    ResolvePasswords ( x2, security );

    // LAN screens are appended one after the other: number them from the first free index.
    int base = 0;
    while ( comp->screens.ValidIndex ( base ) ) ++base;
    std::string title = comp->companyname.str ();
    for ( size_t i = 0; i < x2.items.size (); ++i ) {
        ComputerScreen *cs = RiWorldBuildScreenJson ( x2.items[i], base, title, e.source );
        if ( !cs ) {
            MessageScreen *ms = new MessageScreen ();
            ms->SetMainTitle ( comp->companyname );
            ms->SetSubTitle ( "" );
            ms->SetTextMessage ( "This screen is not available." );
            cs = ms;
        }
        int at = comp->AddComputerScreen ( cs );
        if ( at != base + (int) i ) WarnOnce ( e.source, j.line, "LAN system \"" + e.key + "\": its screens are not in one block (links between them are off)" );
    }

    int entry = base + Num ( j.Get ( "entry" ), 0 );
    int data = j.Has ( "data_screen" ) ? base + Num ( j.Get ( "data_screen" ), 0 ) : -1;
    int index = cluster->AddLanSystem ( type, x, y, security, entry, data );
    LanComputerSystem *sys = cluster->systems.GetData ( index );
    if ( const RiJson *d = j.Get ( "data" ) ) {
        if ( d->IsArray () && d->items.size () > 0 ) sys->data1 = Num ( &d->items[0], sys->data1 );
        if ( d->IsArray () && d->items.size () > 1 ) sys->data2 = Num ( &d->items[1], sys->data2 );
        if ( d->IsArray () && d->items.size () > 2 ) sys->data3 = Num ( &d->items[2], sys->data3 );
    }
    if ( vl ) {
        vl->SetScreenIndex ( base + Num ( j.Get ( "dialup" )->Get ( "screen" ), 0 ) );
        vl->SetSecuritySystemIndex ( index );
    }
    return index;
}

const char *const kVanillaSystems [] = { "router", "hub", "terminal", "lock", "authentication", "mainserver", "logserver",
    "isolationbridge", "sessionkeyserver", "modem", "radiotransmitter", "radioreceiver", "faxprinter", NULL };

bool IsVanillaSystem ( const std::string &id )
{
    for ( int i = 0; kVanillaSystems[i]; ++i ) if ( id == kVanillaSystems[i] ) return true;
    return false;
}

// A system step: vanilla ids go through their LanGenerator function (which asks the data first, so a
// removed entry falls back to the C++); other ids are a mod's own systems, built from data only.
int SystemStep ( const std::string &id, LanComputer *comp, LanCluster *cluster, int x, int y, int security, char *phone, size_t phonesize,
                 const std::string &source, int line )
{
    if      ( id == "router" )           return LanGenerator::GenerateRouter ( comp, cluster, x, y, security );
    else if ( id == "hub" )              return LanGenerator::GenerateHUB ( comp, cluster, x, y, security );
    else if ( id == "terminal" )         return LanGenerator::GenerateTerminal ( comp, cluster, x, y, security );
    else if ( id == "lock" )             return LanGenerator::GenerateLock ( comp, cluster, x, y, security );
    else if ( id == "authentication" )   return LanGenerator::GenerateAuthentication ( comp, cluster, x, y, security );
    else if ( id == "mainserver" )       return LanGenerator::GenerateMainServer ( comp, cluster, x, y, security );
    else if ( id == "logserver" )        return LanGenerator::GenerateLogServer ( comp, cluster, x, y, security );
    else if ( id == "isolationbridge" )  return LanGenerator::GenerateIsolationBridge ( comp, cluster, x, y, security );
    else if ( id == "sessionkeyserver" ) return LanGenerator::GenerateSessionKeyServer ( comp, cluster, x, y, security );
    else if ( id == "modem" )            return LanGenerator::GenerateModem ( comp, cluster, x, y, security, phone, phonesize );
    else if ( id == "radiotransmitter" ) return LanGenerator::GenerateRadioTransmitter ( comp, cluster, x, y, security );
    else if ( id == "radioreceiver" )    return LanGenerator::GenerateRadioReceiver ( comp, cluster, x, y, security );
    else if ( id == "faxprinter" )       return LanGenerator::GenerateFaxPrinter ( comp, cluster, x, y, security );
    const Entry *e = Find ( g_systems, id );
    int type = -1;
    if ( !e || !e->json.GetBool ( "enabled", true ) ) { WarnOnce ( source, line, "no LAN system \"" + id + "\" (step skipped)" ); return -1; }
    if ( !SystemUsable ( *e, type ) ) return -1;
    Count ( "system", id, true );
    return BuildSystem ( *e, type, comp, cluster, x, y, security, phone, phonesize );
}

// ---- layouts -------------------------------------------------------------------------------

struct Ref { LanCluster *cluster; int index; };

struct Ctx                                          // one run of a layout
{
    LanComputer *comp;
    LList <int> *used;
    std::string layout;
    std::string source;
    std::map<std::string, Ref> ids;                 // system ids and captures
    std::map<std::string, int> vars;                // x, y, width, height and "let"
    std::map<std::string, std::string> phones;      // modem id -> its number
};

void RunLayout ( const Entry &e, LanComputer *comp, LanCluster *cluster, LList <int> *used, int x, int y, int width, int height );
void RunSteps ( const RiJson *steps, Ctx &c, LanCluster *cl );

// A system reference: an id, "input" / "output" (of the cluster), a number (an index), or { "pick": [...] }
// (one of them at random). -1 if it names nothing.
int Resolve ( const RiJson *v, Ctx &c, LanCluster *cl )
{
    if ( !v ) return -1;
    if ( v->IsNumber () ) return (int) v->number;
    if ( v->IsObject () && v->Has ( "pick" ) ) {
        const RiJson *list = v->Get ( "pick" );
        if ( !list->IsArray () || list->items.empty () ) { WarnOnce ( c.source, v->line, "\"pick\" needs a non-empty array" ); return -1; }
        int r = NumberGenerator::RandomNumber ( (int) list->items.size () );
        return Resolve ( &list->items[r], c, cl );
    }
    if ( !v->IsString () ) return -1;
    const std::string &s = v->string;
    if ( s == "input" )  return cl->input;
    if ( s == "output" ) return cl->output;
    std::map<std::string, Ref>::const_iterator it = c.ids.find ( s );
    if ( it == c.ids.end () ) { WarnOnce ( c.source, v->line, "layout \"" + c.layout + "\": no system \"" + s + "\"" ); return -1; }
    if ( it->second.cluster != cl ) { WarnOnce ( c.source, v->line, "layout \"" + c.layout + "\": \"" + s + "\" is in another group" ); return -1; }
    return it->second.index;
}

LanComputerSystem *SystemAt ( LanCluster *cl, int index )
{
    return index >= 0 && cl->systems.ValidIndex ( index ) ? cl->systems.GetData ( index ) : NULL;
}

// Integer expressions: numbers, + - * / ( ), x, y, width, height, "let" names and <system>.x / .y /
// .data1 / .data2 / .data3 (a system id, "input" or "output"). C++ int arithmetic.
struct Expr
{
    const std::string &s;
    size_t i;
    Ctx &c;
    LanCluster *cl;
    bool bad;
    Expr ( const std::string &str, Ctx &ctx, LanCluster *cluster ) : s ( str ), i ( 0 ), c ( ctx ), cl ( cluster ), bad ( false ) {}

    void Space () { while ( i < s.size () && s[i] == ' ' ) ++i; }
    int Atom ()
    {
        Space ();
        if ( i >= s.size () ) { bad = true; return 0; }
        if ( s[i] == '(' ) { ++i; int v = Sum (); Space (); if ( i < s.size () && s[i] == ')' ) ++i; else bad = true; return v; }
        if ( s[i] == '-' ) { ++i; return -Atom (); }
        if ( s[i] >= '0' && s[i] <= '9' ) { int v = 0; while ( i < s.size () && s[i] >= '0' && s[i] <= '9' ) v = v * 10 + ( s[i++] - '0' ); return v; }
        size_t a = i;
        while ( i < s.size () && ( isalnum ( (unsigned char) s[i] ) || s[i] == '_' || s[i] == '.' ) ) ++i;
        if ( a == i ) { bad = true; return 0; }
        return Name ( s.substr ( a, i - a ) );
    }
    int Name ( const std::string &n )
    {
        std::map<std::string, int>::const_iterator v = c.vars.find ( n );
        if ( v != c.vars.end () ) return v->second;
        size_t dot = n.rfind ( '.' );
        if ( dot != std::string::npos ) {
            RiJson ref = RiJson::Str ( n.substr ( 0, dot ) );
            std::string field = n.substr ( dot + 1 );
            LanComputerSystem *sys = SystemAt ( cl, Resolve ( &ref, c, cl ) );
            if ( sys ) {
                if ( field == "x" ) return sys->x;
                if ( field == "y" ) return sys->y;
                if ( field == "data1" ) return sys->data1;
                if ( field == "data2" ) return sys->data2;
                if ( field == "data3" ) return sys->data3;
            }
        }
        bad = true;
        return 0;
    }
    int Product ()
    {
        int v = Atom ();
        for ( ;; ) {
            Space ();
            if ( i < s.size () && ( s[i] == '*' || s[i] == '/' ) ) {
                char op = s[i++];
                int r = Atom ();
                if ( op == '*' ) v *= r;
                else if ( r != 0 ) v /= r;
                else bad = true;
            }
            else return v;
        }
    }
    int Sum ()
    {
        int v = Product ();
        for ( ;; ) {
            Space ();
            if ( i < s.size () && ( s[i] == '+' || s[i] == '-' ) ) { char op = s[i++]; int r = Product (); v = op == '+' ? v + r : v - r; }
            else return v;
        }
    }
};

int Eval ( const RiJson *v, Ctx &c, LanCluster *cl, int def = 0 )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (int) v->number;
    if ( !v->IsString () ) { WarnOnce ( c.source, v->line, "layout \"" + c.layout + "\": a number or an expression expected" ); return def; }
    Expr e ( v->string, c, cl );
    int r = e.Sum ();
    e.Space ();
    if ( e.bad || e.i != v->string.size () ) { WarnOnce ( c.source, v->line, "layout \"" + c.layout + "\": cannot work out \"" + v->string + "\"" ); return def; }
    return r;
}

// Hidden text: {<system>.data1} ..., {<modem>.phone}, {company}, {lb}, {rb}. Latin-1 out.
std::string HideText ( const RiJson *v, Ctx &c, LanCluster *cl )
{
    std::string in = RiUtf8ToLatin1 ( Text ( v ) ), out;
    for ( size_t i = 0; i < in.size (); ++i ) {
        size_t end = in[i] == '{' ? in.find ( '}', i ) : std::string::npos;
        if ( end == std::string::npos ) { out += in[i]; continue; }
        std::string tok = in.substr ( i + 1, end - i - 1 );
        size_t dot = tok.rfind ( '.' );
        if ( tok == "lb" ) out += "{";
        else if ( tok == "rb" ) out += "}";
        else if ( tok == "company" ) out += c.comp->companyname.str ();
        else if ( dot != std::string::npos && tok.substr ( dot + 1 ) == "phone" && c.phones.count ( tok.substr ( 0, dot ) ) ) out += c.phones[tok.substr ( 0, dot )];
        else {
            RiJson e = RiJson::Str ( tok );
            Expr x ( tok, c, cl );
            int n = x.Sum ();
            if ( x.bad ) { WarnOnce ( c.source, v ? v->line : 0, "layout \"" + c.layout + "\": unknown token {" + tok + "}" ); out += "{" + tok + "}"; }
            else out += IntStr ( n );
        }
        i = end;
    }
    return out;
}

const char *const kLevels [] = { "level0", "level1", "level2", "level3", "level4", NULL };

void ClusterStep ( const std::string &id, const RiJson &st, Ctx &c, LanCluster *cl )
{
    int box [4] = { 0, 0, 0, 0 };
    const RiJson *at = st.Get ( "at" );
    if ( at && at->IsArray () ) for ( size_t k = 0; k < 4 && k < at->items.size (); ++k ) box[k] = Eval ( &at->items[k], c, cl );
    if      ( id == "level0" ) LanGenerator::GenerateLAN_Level0Cluster ( c.comp, cl, c.used, box[0], box[1], box[2], box[3] );
    else if ( id == "level1" ) LanGenerator::GenerateLAN_Level1Cluster ( c.comp, cl, c.used, box[0], box[1], box[2], box[3] );
    else if ( id == "level2" ) LanGenerator::GenerateLAN_Level2Cluster ( c.comp, cl, c.used );
    else if ( id == "level3" ) LanGenerator::GenerateLAN_Level3Cluster ( c.comp, cl, c.used );
    else if ( id == "level4" ) LanGenerator::GenerateLAN_Level4Cluster ( c.comp, cl, c.used );
    else {
        const Entry *e = Find ( g_layouts, id );
        if ( !e || !e->json.GetBool ( "enabled", true ) ) { WarnOnce ( c.source, st.line, "no LAN layout \"" + id + "\" (step skipped)" ); return; }
        Count ( "layout", id, true );
        RunLayout ( *e, c.comp, cl, c.used, box[0], box[1], box[2], box[3] );
    }
}

void Capture ( const RiJson *cap, Ctx &c, LanCluster *from, LanCluster *into )
{
    if ( !cap || !cap->IsObject () ) return;
    for ( size_t k = 0; k < cap->members.size (); ++k ) {
        Ref r = { into, Resolve ( &cap->members[k].second, c, from ) };
        c.ids[cap->members[k].first] = r;
    }
}

void Step ( const RiJson &st, Ctx &c, LanCluster *cl )
{
    if ( !st.IsObject () ) { WarnOnce ( c.source, st.line, "layout \"" + c.layout + "\": a step must be an object" ); return; }
    if ( const RiJson *v = st.Get ( "system" ) ) {
        std::string sid = v->IsString () ? v->string : "";
        int x = Eval ( st.Get ( "x" ), c, cl ), y = Eval ( st.Get ( "y" ), c, cl ), sec = Eval ( st.Get ( "security" ), c, cl, 1 );
        char phone [64];
        UplinkStrncpy ( phone, "UnInitialised", sizeof ( phone ) );
        int index = SystemStep ( sid, c.comp, cl, x, y, sec, phone, sizeof ( phone ), c.source, st.line );
        std::string id = st.GetString ( "id", sid.c_str () );
        if ( index < 0 ) return;
        Ref r = { cl, index };
        c.ids[id] = r;
        if ( SystemAt ( cl, index ) && SystemAt ( cl, index )->TYPE == LANSYSTEM_MODEM ) c.phones[id] = phone;
        return;
    }
    if ( const RiJson *l = st.Get ( "link" ) ) {
        if ( !l->IsArray () || l->items.size () < 6 ) { WarnOnce ( c.source, st.line, "\"link\": [from, from_x, from_y, to, to_x, to_y, security]" ); return; }
        int from = Resolve ( &l->items[0], c, cl ), to = Resolve ( &l->items[3], c, cl );
        float fx = (float) l->items[1].number, fy = (float) l->items[2].number, tx = (float) l->items[4].number, ty = (float) l->items[5].number;
        int sec = l->items.size () > 6 ? Num ( &l->items[6], 1 ) : 1;
        if ( !SystemAt ( cl, from ) || !SystemAt ( cl, to ) ) { WarnOnce ( c.source, st.line, "layout \"" + c.layout + "\": link between unknown systems (skipped)" ); return; }
        cl->AddLanLink ( from, fx, fy, to, tx, ty, sec );
        return;
    }
    if ( const RiJson *t = st.Get ( "set" ) ) {
        LanComputerSystem *sys = SystemAt ( cl, Resolve ( t, c, cl ) );
        const char *keys [3] = { "data1", "data2", "data3" };
        for ( int k = 0; k < 3; ++k ) {
            const RiJson *v = st.Get ( keys[k] );
            if ( !v || !sys ) continue;
            int value = v->IsNumber () ? (int) v->number : Resolve ( v, c, cl );
            if ( k == 0 ) sys->data1 = value; else if ( k == 1 ) sys->data2 = value; else sys->data3 = value;
        }
        return;
    }
    if ( const RiJson *t = st.Get ( "subnets" ) ) {
        LanComputerSystem *sys = SystemAt ( cl, Resolve ( t, c, cl ) );
        const RiJson *add = st.Get ( "add" );
        for ( size_t k = 0; sys && add && add->IsArray () && k < add->items.size (); ++k ) {
            int idx = Resolve ( &add->items[k], c, cl );
            if ( idx >= 0 ) sys->validSubnets.PutData ( idx );
        }
        return;
    }
    if ( const RiJson *v = st.Get ( "input" ) )  { cl->SetInput ( Resolve ( v, c, cl ) ); return; }
    if ( const RiJson *v = st.Get ( "output" ) ) { cl->SetOutput ( Resolve ( v, c, cl ) ); return; }
    if ( const RiJson *t = st.Get ( "radio" ) ) {
        LanComputerSystem *sys = SystemAt ( cl, Resolve ( t, c, cl ) );
        const RiJson *range = st.Get ( "range" );
        int lo = RADIOTRANSMITTER_MINRANGE, hi = RADIOTRANSMITTER_MAXRANGE;
        if ( range && range->IsArray () && range->items.size () == 2 ) { lo = Num ( &range->items[0], lo ); hi = Num ( &range->items[1], hi ); }
        if ( hi - lo < 1 ) { WarnOnce ( c.source, st.line, "\"range\" must be [low, high] with high above low" ); hi = lo + 1; }
        if ( !sys ) return;
        // As LanGenerator::GetRadioFrequency: a frequency no other receiver of this LAN uses.
        int f = -1;
        bool taken = true;
        for ( int tries = 0; taken && tries < 10000; ++tries ) {
            f = lo + NumberGenerator::RandomNumber ( hi - lo );
            taken = false;
            for ( int k = 0; k < c.used->Size (); ++k ) if ( c.used->GetData ( k ) == f ) { taken = true; break; }
        }
        c.used->PutData ( f );
        sys->data1 = f;
        sys->data2 = NumberGenerator::RandomNumber ( Num ( st.Get ( "fraction" ), 10 ) > 0 ? Num ( st.Get ( "fraction" ), 10 ) : 1 );
        return;
    }
    if ( const RiJson *t = st.Get ( "hide" ) ) {
        LanComputerSystem *sys = SystemAt ( cl, Resolve ( t, c, cl ) );
        std::string text = HideText ( st.Get ( "text" ), c, cl );
        if ( sys ) LanGenerator::HideData ( c.comp, sys, (char *) text.c_str () );
        return;
    }
    if ( const RiJson *v = st.Get ( "cluster" ) ) { ClusterStep ( v->IsString () ? v->string : "", st, c, cl ); return; }
    if ( const RiJson *g = st.Get ( "group" ) ) {
        // A cluster of its own: built, rotated, then merged into this one (LanCluster::Merge).
        LanCluster *group = new LanCluster ();
        RunSteps ( g, c, group );
        int angle = Eval ( st.Get ( "rotate" ), c, group, 0 );
        if ( angle > 0 ) group->Rotate ( angle );
        std::vector<std::pair<std::string, LanComputerSystem *> > moved;
        for ( std::map<std::string, Ref>::iterator it = c.ids.begin (); it != c.ids.end (); ++it )
            if ( it->second.cluster == group ) moved.push_back ( std::make_pair ( it->first, SystemAt ( group, it->second.index ) ) );
        group->Merge ( cl, c.comp );
        for ( size_t k = 0; k < moved.size (); ++k ) {
            Ref r = { cl, -1 };
            for ( int s = 0; moved[k].second && s < cl->systems.Size (); ++s )
                if ( cl->systems.ValidIndex ( s ) && cl->systems.GetData ( s ) == moved[k].second ) { r.index = s; break; }
            c.ids[moved[k].first] = r;
        }
        Capture ( st.Get ( "capture" ), c, group, cl );
        delete group;
        return;
    }
    if ( const RiJson *cap = st.Get ( "capture" ) ) { Capture ( cap, c, cl, cl ); return; }
    if ( const RiJson *r = st.Get ( "rotate" ) ) {
        int angle = r->IsObject () && r->Has ( "random" ) ? NumberGenerator::RandomNumber ( Num ( r->Get ( "random" ), 4 ) > 0 ? Num ( r->Get ( "random" ), 4 ) : 1 )
                                                         : Eval ( r, c, cl, 0 );
        cl->Rotate ( angle );
        return;
    }
    if ( const RiJson *ce = st.Get ( "centre" ) ) {
        if ( !ce->IsArray () || ce->items.size () != 2 ) { WarnOnce ( c.source, st.line, "\"centre\": [x, y]" ); return; }
        cl->centreX = Eval ( &ce->items[0], c, cl );
        cl->centreY = Eval ( &ce->items[1], c, cl );
        return;
    }
    if ( const RiJson *let = st.Get ( "let" ) ) {
        for ( size_t k = 0; let->IsObject () && k < let->members.size (); ++k ) c.vars[let->members[k].first] = Eval ( &let->members[k].second, c, cl );
        return;
    }
    if ( const RiJson *p = st.Get ( "pick" ) ) {
        // One variant at random by "weight" (default 1): RandomNumber ( total weight ), as the C++ "type" pick.
        if ( !p->IsArray () || p->items.empty () ) { WarnOnce ( c.source, st.line, "\"pick\" needs a non-empty array" ); return; }
        int total = 0;
        for ( size_t k = 0; k < p->items.size (); ++k ) total += Num ( p->items[k].Get ( "weight" ), 1 ) > 0 ? Num ( p->items[k].Get ( "weight" ), 1 ) : 0;
        if ( total <= 0 ) return;
        int r = NumberGenerator::RandomNumber ( total );
        for ( size_t k = 0; k < p->items.size (); ++k ) {
            int w = Num ( p->items[k].Get ( "weight" ), 1 );
            if ( w <= 0 ) continue;
            if ( r < w ) { ++s_variants[c.layout][(int) k]; RunSteps ( p->items[k].Get ( "steps" ), c, cl ); return; }
            r -= w;
        }
        return;
    }
    WarnOnce ( c.source, st.line, "layout \"" + c.layout + "\": unknown step" );
}

void RunSteps ( const RiJson *steps, Ctx &c, LanCluster *cl )
{
    if ( !steps ) return;
    if ( !steps->IsArray () ) { WarnOnce ( c.source, steps->line, "layout \"" + c.layout + "\": \"steps\" must be an array" ); return; }
    for ( size_t i = 0; i < steps->items.size (); ++i ) Step ( steps->items[i], c, cl );
}

void RunLayout ( const Entry &e, LanComputer *comp, LanCluster *cluster, LList <int> *used, int x, int y, int width, int height )
{
    Ctx c;
    c.comp = comp;
    c.used = used;
    c.layout = e.key;
    c.source = e.source;
    c.vars["x"] = x;
    c.vars["y"] = y;
    c.vars["width"] = width;
    c.vars["height"] = height;
    RunSteps ( e.json.Get ( "steps" ), c, cluster );
}

}   // namespace

// ---- hooks ---------------------------------------------------------------------------------

void RiLanDataLoad ()
{
    Collection *cols [3] = { &g_computers, &g_systems, &g_layouts };
    for ( int i = 0; i < 3; ++i ) {
        cols[i]->entries.clear ();
        RiForEachDataFile ( "data/lantemplates/", CollectFn, cols[i] );
    }
    s_warned.clear ();
    printf ( "DATA : LAN templates: %d computers, %d systems, %d layouts\n", (int) g_computers.entries.size (),
             (int) g_systems.entries.size (), (int) g_layouts.entries.size () );
}

Computer *RiLanBuildLan ( const char *company, int difficulty )
{
    if ( !company || !game || !game->GetWorld () ) return NULL;
    const Entry *e = FromCode () ? NULL : Usable ( g_computers, "random" );
    Computer *comp = e ? RiWorldBuildTemplateJson ( e->json, e->source, "lan", company, difficulty ) : NULL;
    Count ( "computer", "random", comp != NULL );
    return comp;
}

bool RiLanDifficultyForSize ( int size, int &difficulty )
{
    const Entry *e = FromCode () ? NULL : Usable ( g_computers, "random" );
    const RiJson *rule = e ? e->json.Get ( "difficulty_by_size" ) : NULL;
    if ( !rule || !rule->IsObject () ) { Count ( "difficulty", "random", false ); return false; }
    int divide = Num ( rule->Get ( "divide" ), 10 );
    if ( divide == 0 ) divide = 1;
    difficulty = size / divide;
    if ( rule->Has ( "max" ) && difficulty > Num ( rule->Get ( "max" ), 4 ) ) difficulty = Num ( rule->Get ( "max" ), 4 );
    Count ( "difficulty", "random", true );
    return true;
}

bool RiLanBuildRoot ( LanComputer *comp, int difficulty )
{
    std::string id = "difficulty" + IntStr ( difficulty );
    const Entry *e = FromCode () ? NULL : Usable ( g_layouts, id );
    Count ( "layout", id, e != NULL );
    if ( !e ) return false;
    LanCluster *cluster = new LanCluster ();
    LList <int> used;
    RunLayout ( *e, comp, cluster, &used, 0, 0, 0, 0 );
    if ( !cluster->systems.ValidIndex ( cluster->input ) || !cluster->systems.ValidIndex ( cluster->output ) )
        WarnOnce ( e->source, e->json.line, "LAN layout \"" + id + "\" has no valid input or output system" );
    cluster->Merge ( comp );
    delete cluster;
    return true;
}

bool RiLanBuildLayout ( const char *id, LanComputer *comp, LanCluster *cluster, LList <int> *used, int x, int y, int width, int height )
{
    const Entry *e = FromCode () || !id ? NULL : Usable ( g_layouts, id );
    Count ( "layout", id ? id : "?", e != NULL );
    if ( !e ) return false;
    RunLayout ( *e, comp, cluster, used, x, y, width, height );
    return true;
}

bool RiLanBuildSystem ( const char *id, LanComputer *comp, LanCluster *cluster, int x, int y, int security, char *phone, size_t phonesize, int &index )
{
    const Entry *e = FromCode () || !id ? NULL : Usable ( g_systems, id );
    int type = -1;
    if ( e && !SystemUsable ( *e, type ) ) e = NULL;
    Count ( "system", id ? id : "?", e != NULL );
    if ( !e ) return false;
    index = BuildSystem ( *e, type, comp, cluster, x, y, security, phone, phonesize );
    return true;
}

void RiLanForce ( int mode ) { s_force = mode; }

int RiLanDataBuilds ()
{
    int n = 0;
    for ( std::map<std::string, std::pair<int, int> >::const_iterator it = s_counts.begin (); it != s_counts.end (); ++it ) n += it->second.first;
    return n;
}

std::string RiLanReport ()
{
    std::string out = "lans from_code=" + std::string ( FromCode () ? "1" : "0" ) + " computers=" + IntStr ( (int) g_computers.entries.size () ) +
                      " systems=" + IntStr ( (int) g_systems.entries.size () ) + " layouts=" + IntStr ( (int) g_layouts.entries.size () ) + "\n";
    Collection *cols [3] = { &g_computers, &g_systems, &g_layouts };
    const char *parts [3] = { "computer", "system", "layout" };
    std::set<std::string> listed;
    for ( int i = 0; i < 3; ++i ) {
        for ( size_t k = 0; k < cols[i]->entries.size (); ++k ) {
            const Entry &e = cols[i]->entries[k];
            std::string key = std::string ( parts[i] ) + ":" + e.key;
            std::pair<int, int> n = s_counts.count ( key ) ? s_counts[key] : std::make_pair ( 0, 0 );
            listed.insert ( key );
            out += "lan[" + key + "] data=" + IntStr ( n.first ) + " code=" + IntStr ( n.second ) +
                   ( e.json.GetBool ( "enabled", true ) ? "" : " disabled" ) + " source=" + e.source + "\n";
        }
    }
    for ( std::map<std::string, std::pair<int, int> >::const_iterator it = s_counts.begin (); it != s_counts.end (); ++it )
        if ( !listed.count ( it->first ) )
            out += "lan[" + it->first + "] data=" + IntStr ( it->second.first ) + " code=" + IntStr ( it->second.second ) +
                   ( it->first.compare ( 0, 11, "difficulty:" ) == 0 ? "" : " missing" ) + "\n";
    return out;
}

std::string RiLanVariantReport ()
{
    std::string out;
    for ( std::map<std::string, std::map<int, int> >::const_iterator it = s_variants.begin (); it != s_variants.end (); ++it ) {
        out += "variant[" + it->first + "]";
        for ( std::map<int, int>::const_iterator v = it->second.begin (); v != it->second.end (); ++v ) out += " " + IntStr ( v->first ) + "=" + IntStr ( v->second );
        out += "\n";
    }
    return out;
}

void RiLanResetVariants () { s_variants.clear (); }
