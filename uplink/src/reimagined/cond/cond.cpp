// ReImagined (F-COND): see cond.h. No engine dependencies, unit tested (ri_cond_tests).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <set>
#include <string>
#include <vector>

#include "reimagined/cond/cond.h"

enum { OP_CONST = 0, OP_LEAF, OP_ALL, OP_ANY, OP_NOT };

struct RiCond
{
    RiCond () : op ( OP_CONST ), constant ( false ), fn ( 0 ) {}
    int                   op;
    bool                  constant;
    std::string           key;
    RiJson                args;
    RiCondFn              fn;
    std::vector<RiCond *> kids;
};

namespace {

RiCondWorld  g_neutral;
RiCondWorld *g_world = &g_neutral;
int          g_warnings = 0;

std::map<std::string, RiCondFn> &Registry ()
{
    static std::map<std::string, RiCondFn> r;
    return r;
}

void Warn ( const char *where, int line, const std::string &msg )
{
    static std::set<std::string> seen;
    std::string key = std::string ( where ? where : "" ) + "|" + msg;
    if ( !seen.insert ( key ).second ) return;              // once per file and message
    ++g_warnings;
    if ( line > 0 ) printf ( "DATA : %s:%d: condition: %s\n", where ? where : "?", line, msg.c_str () );
    else            printf ( "DATA : %s: condition: %s\n", where ? where : "?", msg.c_str () );
}

RiCond *Const ( bool value )
{
    RiCond *c = new RiCond ();
    c->constant = value;
    return c;
}

// Returns NULL on error (already warned).
RiCond *Parse ( const RiJson &v, const char *where )
{
    if ( v.IsBool () ) return Const ( v.boolean );
    if ( !v.IsObject () ) { Warn ( where, v.line, "a condition must be an object, true or false" ); return 0; }
    if ( v.members.empty () ) return Const ( true );

    std::vector<RiCond *> parts;
    bool ok = true;

    for ( size_t i = 0; i < v.members.size () && ok; ++i ) {
        const std::string &key = v.members [i].first;
        const RiJson &arg = v.members [i].second;

        if ( key == "all" || key == "any" ) {
            if ( !arg.IsArray () ) { Warn ( where, arg.line, "\"" + key + "\" needs a list" ); ok = false; break; }
            RiCond *c = new RiCond ();
            c->op = key == "all" ? OP_ALL : OP_ANY;
            parts.push_back ( c );
            for ( size_t k = 0; k < arg.items.size (); ++k ) {
                RiCond *kid = Parse ( arg.items [k], where );
                if ( !kid ) { ok = false; break; }
                c->kids.push_back ( kid );
            }
        }
        else if ( key == "not" ) {
            RiCond *kid = Parse ( arg, where );
            if ( !kid ) { ok = false; break; }
            RiCond *c = new RiCond ();
            c->op = OP_NOT;
            c->kids.push_back ( kid );
            parts.push_back ( c );
        }
        else {
            std::map<std::string, RiCondFn>::iterator it = Registry ().find ( key );
            if ( it == Registry ().end () ) { Warn ( where, arg.line, "unknown key \"" + key + "\" (the whole condition is false)" ); ok = false; break; }
            RiCond *c = new RiCond ();
            c->op = OP_LEAF;
            c->key = key;
            c->args = arg;
            c->fn = it->second;
            parts.push_back ( c );
        }
    }

    if ( !ok ) {
        for ( size_t i = 0; i < parts.size (); ++i ) RiCondFree ( parts [i] );
        return 0;
    }
    if ( parts.size () == 1 ) return parts [0];
    RiCond *all = new RiCond ();
    all->op = OP_ALL;
    all->kids = parts;
    return all;
}

bool Contains ( const std::string &hay, const std::string &needle )
{
    return needle.empty () || hay.find ( needle ) != std::string::npos;
}

// ---- built-in predicates ---------------------------------------------------------

bool C_Flag ( const RiJson &a, const RiCondContext *ctx )
{
    int v = g_world->Flag ( RiCondArg ( a, "name", ctx ) );
    const RiJson *want = a.Get ( "value" );
    if ( !want ) return v != 0;
    if ( want->IsBool () ) return ( v != 0 ) == want->boolean;
    if ( want->IsNumber () ) return v == (int) want->number;
    return false;
}

bool InRange ( long long v, const RiJson &a, long long defmin )
{
    long long lo = RiCondNum ( a, "min", defmin );
    if ( v < lo ) return false;
    if ( a.Has ( "max" ) && v > RiCondNum ( a, "max", 0 ) ) return false;
    return true;
}

bool C_Stat      ( const RiJson &a, const RiCondContext *ctx ) { return InRange ( g_world->Stat ( RiCondArg ( a, "key", ctx ) ), a, 1 ); }
bool C_AgentStat ( const RiJson &a, const RiCondContext *ctx ) { return InRange ( g_world->AgentStat ( RiCondArg ( a, "key", ctx ) ), a, 1 ); }

std::string ServerArg ( const RiJson &a, const RiCondContext *ctx )
{
    std::string s = RiCondArg ( a, "server", ctx );
    if ( s.empty () && a.IsObject () ) s = RiCondArg ( a, "ip", ctx );
    return s;
}

bool C_ConnectedTo  ( const RiJson &a, const RiCondContext *ctx ) { return g_world->ConnectedTo ( ServerArg ( a, ctx ) ); }
bool C_RouteThrough ( const RiJson &a, const RiCondContext *ctx ) { return g_world->RouteThrough ( ServerArg ( a, ctx ) ); }

bool C_LoggedIn ( const RiJson &a, const RiCondContext *ctx )
{
    int level = g_world->AccountLevel ( ServerArg ( a, ctx ) );
    if ( level < 0 ) return false;
    return !a.Has ( "security_max" ) || level <= RiCondNum ( a, "security_max", 0 );
}

bool C_FileOn ( const RiJson &a, const RiCondContext *ctx )
{
    if ( RiCondHasArg ( a, "prefix" ) ) return g_world->FileOn ( RiCondArg ( a, "server", ctx ), RiCondArg ( a, "prefix", ctx ), true );
    return g_world->FileOn ( RiCondArg ( a, "server", ctx ), RiCondArg ( a, "title", ctx ), false );
}

bool C_FileOnGateway ( const RiJson &a, const RiCondContext *ctx )
{
    if ( RiCondHasArg ( a, "prefix" ) ) return g_world->FileOnGateway ( RiCondArg ( a, "prefix", ctx ), true );
    return g_world->FileOnGateway ( RiCondArg ( a, "title", ctx ), false );
}

bool C_LogOn ( const RiJson &a, const RiCondContext *ctx )
{
    return g_world->LogOn ( RiCondArg ( a, "server", ctx ), RiCondArg ( a, "from_ip", ctx ), RiCondArg ( a, "contains", ctx ) );
}

bool C_Record ( const RiJson &a, const RiCondContext *ctx )
{
    std::string value;
    if ( !g_world->RecordField ( RiCondArg ( a, "server", ctx ), RiCondArg ( a, "name", ctx ), RiCondArg ( a, "field", ctx ), value ) ) return false;
    if ( RiCondHasArg ( a, "equals" ) )   return value == RiCondArg ( a, "equals", ctx );
    if ( RiCondHasArg ( a, "contains" ) ) return Contains ( value, RiCondArg ( a, "contains", ctx ) );
    return true;                                    // the record and field exist
}

bool C_Person ( const RiJson &a, const RiCondContext *ctx )
{
    std::string name = RiCondArg ( a, "name", ctx );
    if ( a.IsObject () && a.Has ( "role" ) ) name = RiCondExpand ( "{cast:" + a.GetString ( "role", "" ) + "}", ctx );
    int status = g_world->PersonStatus ( name );
    std::string want = a.IsObject () ? a.GetString ( "status", "alive" ) : "alive";
    if ( want == "alive" )  return status == 0;
    if ( want == "jailed" ) return status == 1;
    if ( want == "dead" )   return status == 2;
    return false;
}

bool C_Money ( const RiJson &a, const RiCondContext * ) { return InRange ( g_world->Money (), a, -0x7fffffff ); }

bool C_Rating ( const RiJson &a, const RiCondContext *ctx )
{
    const RiJson *u = a.Get ( "uplink_min" );
    if ( u ) {
        int need = u->IsNumber () ? (int) u->number : g_world->UplinkRatingByName ( RiCondExpand ( u->string, ctx ) );
        if ( need < 0 || g_world->UplinkRating () < need ) return false;
    }
    if ( a.Has ( "neuromancer_min" ) && g_world->NeuromancerRating () < RiCondNum ( a, "neuromancer_min", 0 ) ) return false;
    if ( a.Has ( "neuromancer_max" ) && g_world->NeuromancerRating () > RiCondNum ( a, "neuromancer_max", 0 ) ) return false;
    return true;
}

bool C_Software ( const RiJson &a, const RiCondContext *ctx )
{
    double v = g_world->SoftwareVersion ( RiCondArg ( a, "name", ctx ) );
    if ( v < 0 ) return false;
    const RiJson *need = a.Get ( "version_min" );
    return !need || !need->IsNumber () || v + 0.0001 >= need->number;
}

bool C_Hardware ( const RiJson &a, const RiCondContext *ctx )
{
    if ( RiCondHasArg ( a, "type" ) ) return g_world->HardwareValue ( RiCondArg ( a, "type", ctx ) ) >= RiCondNum ( a, "value_min", 1 );
    return g_world->HardwareInstalled ( RiCondArg ( a, "name", ctx ) );
}

bool C_Running    ( const RiJson &a, const RiCondContext *ctx ) { return g_world->Running ( RiCondArg ( a, "name", ctx ) ); }
bool C_ScreenOpen ( const RiJson &a, const RiCondContext *ctx ) { return g_world->ScreenOpen ( RiCondArg ( a, "name", ctx ) ); }

bool C_RemoteScreen ( const RiJson &a, const RiCondContext *ctx )
{
    if ( a.IsString () ) return g_world->RemoteScreen ( RiCondExpand ( a.string, ctx ), "", -1 );
    return g_world->RemoteScreen ( RiCondArg ( a, "type", ctx ), RiCondArg ( a, "server", ctx ), (int) RiCondNum ( a, "index", -1 ) );
}

bool C_MailReceived ( const RiJson &a, const RiCondContext *ctx )
{
    return g_world->MailReceived ( RiCondArg ( a, "from", ctx ), RiCondArg ( a, "subject_contains", ctx ) );
}

bool C_Mission ( const RiJson &a, const RiCondContext *ctx )
{
    std::string id = RiCondArg ( a, "id", ctx );
    std::string storyline = ctx ? ctx->storyline : "";
    size_t dot = id.find ( '.' );
    if ( dot != std::string::npos ) { storyline = id.substr ( 0, dot ); id = id.substr ( dot + 1 ); }
    std::string want = a.IsObject () ? a.GetString ( "state", "done" ) : "done";
    int state = g_world->MissionState ( storyline, id );
    if ( want == "offered" )  return state == RI_COND_MISSION_OFFERED;
    if ( want == "accepted" ) return state == RI_COND_MISSION_ACCEPTED;
    if ( want == "done" )     return state == RI_COND_MISSION_DONE;
    if ( want == "failed" )   return state == RI_COND_MISSION_FAILED;
    if ( want == "none" )     return state == RI_COND_MISSION_NONE;
    return false;
}

bool C_DateAfter ( const RiJson &a, const RiCondContext *ctx )
{
    long long now = g_world->NowMinutes ();
    if ( a.IsString () ) {
        long long d = RiCondDurationMinutes ( a.string );
        if ( d >= 0 && a.string [0] == '+' ) return ctx && ctx->beatMinutes >= 0 && now > ctx->beatMinutes + d;
        int y = 0, m = 0, day = 0, h = 0, mi = 0;
        if ( sscanf ( a.string.c_str (), "%d-%d-%d %d:%d", &y, &m, &day, &h, &mi ) >= 3 ) return now > RiCondMinutes ( y, m, day, h, mi );
        return false;
    }
    if ( a.IsObject () )
        return now > RiCondMinutes ( a.GetInt ( "year", 0 ), a.GetInt ( "month", 1 ), a.GetInt ( "day", 1 ), a.GetInt ( "hour", 0 ), a.GetInt ( "minute", 0 ) );
    return false;
}

bool C_Loyalty ( const RiJson &a, const RiCondContext * )
{
    if ( !a.IsString () ) return false;
    int l = g_world->Loyalty ();
    if ( a.string == "arc" )     return l == RI_COND_LOYALTY_ARC;
    if ( a.string == "arunmor" ) return l == RI_COND_LOYALTY_ARUNMOR;
    if ( a.string == "lattice" ) return l == RI_COND_LOYALTY_LATTICE;
    if ( a.string == "none" )    return l == RI_COND_LOYALTY_NONE;
    return false;
}

bool C_Heat ( const RiJson &a, const RiCondContext *ctx ) { return InRange ( g_world->Heat ( RiCondArg ( a, "faction", ctx ) ), a, 1 ); }

int DifficultyIndex ( const RiJson *v, int def )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (int) v->number;
    static const char *names [] = { "story", "agent", "veteran", "elite" };
    for ( int i = 0; i < 4; ++i ) if ( v->string == names [i] ) return i;
    return def;
}

bool C_Difficulty ( const RiJson &a, const RiCondContext * )
{
    int d = g_world->DifficultyLevel ();
    return d >= DifficultyIndex ( a.Get ( "min" ), 0 ) && d <= DifficultyIndex ( a.Get ( "max" ), 99 );
}

struct Builtins
{
    Builtins ()
    {
        RiCondRegister ( "flag", C_Flag );                 RiCondRegister ( "stat", C_Stat );
        RiCondRegister ( "agent_stat", C_AgentStat );      RiCondRegister ( "connected_to", C_ConnectedTo );
        RiCondRegister ( "route_through", C_RouteThrough ); RiCondRegister ( "logged_in", C_LoggedIn );
        RiCondRegister ( "file_on", C_FileOn );            RiCondRegister ( "file_on_gateway", C_FileOnGateway );
        RiCondRegister ( "log_on", C_LogOn );              RiCondRegister ( "record", C_Record );
        RiCondRegister ( "person", C_Person );             RiCondRegister ( "money", C_Money );
        RiCondRegister ( "rating", C_Rating );             RiCondRegister ( "software", C_Software );
        RiCondRegister ( "hardware", C_Hardware );         RiCondRegister ( "running", C_Running );
        RiCondRegister ( "screen_open", C_ScreenOpen );    RiCondRegister ( "remote_screen", C_RemoteScreen );
        RiCondRegister ( "mail_received", C_MailReceived ); RiCondRegister ( "mission", C_Mission );
        RiCondRegister ( "date_after", C_DateAfter );      RiCondRegister ( "loyalty", C_Loyalty );
        RiCondRegister ( "heat", C_Heat );                 RiCondRegister ( "difficulty", C_Difficulty );
    }
};
Builtins g_builtins;

} // namespace


// ---- public ------------------------------------------------------------------------

void RiCondSetWorld ( RiCondWorld *world ) { g_world = world ? world : &g_neutral; }
RiCondWorld *RiCondGetWorld () { return g_world; }
int RiCondWarningCount () { return g_warnings; }

bool RiCondRegister ( const char *key, RiCondFn fn )
{
    if ( !key || !*key || !fn ) return false;
    if ( strcmp ( key, "all" ) == 0 || strcmp ( key, "any" ) == 0 || strcmp ( key, "not" ) == 0 ) return false;
    if ( Registry ().count ( key ) ) { RiRegistryReportProblem ( "condition", "duplicate key \"%s\"", key ); return false; }
    Registry () [key] = fn;
    return true;
}

RiCond *RiCondParse ( const RiJson &v, const char *where )
{
    RiCond *c = Parse ( v, where );
    return c ? c : Const ( false );
}

void RiCondFree ( RiCond *c )
{
    if ( !c ) return;
    for ( size_t i = 0; i < c->kids.size (); ++i ) RiCondFree ( c->kids [i] );
    delete c;
}

bool RiCondIsConstFalse ( const RiCond *c ) { return !c || ( c->op == OP_CONST && !c->constant ); }

bool RiCondEval ( const RiCond *c, const RiCondContext *ctx )
{
    if ( !c ) return false;
    switch ( c->op ) {
        case OP_CONST: return c->constant;
        case OP_LEAF:  return c->fn ? c->fn ( c->args, ctx ) : false;
        case OP_NOT:   return !RiCondEval ( c->kids [0], ctx );
        case OP_ALL:
            for ( size_t i = 0; i < c->kids.size (); ++i ) if ( !RiCondEval ( c->kids [i], ctx ) ) return false;
            return true;
        case OP_ANY:
            for ( size_t i = 0; i < c->kids.size (); ++i ) if ( RiCondEval ( c->kids [i], ctx ) ) return true;
            return false;
    }
    return false;
}

bool RiCondCheck ( const RiJson &v, const RiCondContext *ctx, const char *where )
{
    RiCond *c = RiCondParse ( v, where );
    bool r = RiCondEval ( c, ctx );
    RiCondFree ( c );
    return r;
}

std::string RiCondExpand ( const std::string &text, const RiCondContext *ctx )
{
    if ( !ctx || !ctx->expand || text.find ( '{' ) == std::string::npos ) return text;
    return ctx->expand ( text, ctx->user );
}

bool RiCondHasArg ( const RiJson &args, const char *field )
{
    return args.IsObject () && args.Has ( field );
}

std::string RiCondArg ( const RiJson &args, const char *field, const RiCondContext *ctx, const char *def )
{
    if ( args.IsString () ) return RiCondExpand ( args.string, ctx );          // shorthand: { "flag": "name" }
    if ( !args.IsObject () ) return def;
    const RiJson *v = args.Get ( field );
    if ( !v ) return def;
    if ( v->IsString () ) return RiCondExpand ( v->string, ctx );
    if ( v->IsNumber () ) { char b [32]; snprintf ( b, sizeof ( b ), "%lld", (long long) v->number ); return b; }
    return def;
}

long long RiCondNum ( const RiJson &args, const char *field, long long def )
{
    if ( !args.IsObject () ) return def;
    const RiJson *v = args.Get ( field );
    return v && v->IsNumber () ? (long long) v->number : def;
}

long long RiCondDurationMinutes ( const std::string &text )
{
    const char *s = text.c_str ();
    if ( *s == '+' ) ++s;
    if ( *s < '0' || *s > '9' ) return -1;
    char *end = 0;
    long long n = strtoll ( s, &end, 10 );
    if ( !end ) return -1;
    if ( *end == 'd' && end [1] == 0 ) return n * 24 * 60;
    if ( *end == 'h' && end [1] == 0 ) return n * 60;
    if ( ( *end == 'm' && end [1] == 0 ) || *end == 0 ) return n;
    return -1;
}

long long RiCondMinutes ( int year, int month, int day, int hour, int minute )
{
    return ( ( ( (long long) year * 12 + ( month - 1 ) ) * 30 + ( day - 1 ) ) * 24 + hour ) * 60 + minute;
}
