// ReImagined: the sim/UI command layer. See cmd.h and docs/reimagined/COMMANDS.md.
// Self-contained (no game headers), so tests/reimagined can link it on its own.

#include "reimagined/cmd/cmd.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

std::vector<RiCmdSpec> &Specs ()
{
    static std::vector<RiCmdSpec> specs;
    return specs;
}

bool s_sorted = false;
RiCmdGameCheckFn s_gameCheck = NULL;

bool ByName ( const RiCmdSpec &a, const RiCmdSpec &b ) { return std::string ( a.name ) < std::string ( b.name ); }

void Sort ()
{
    if ( s_sorted ) return;
    std::sort ( Specs ().begin (), Specs ().end (), ByName );
    s_sorted = true;
}

bool ValidName ( const char *name )
{
    if ( !name || !*name ) return false;
    bool dot = false;
    for ( const char *p = name; *p; ++p ) {
        char c = *p;
        if ( c == '.' ) { if ( p == name || !p [1] || p [-1] == '.' ) return false; dot = true; continue; }
        if ( !( ( c >= 'a' && c <= 'z' ) || ( c >= '0' && c <= '9' ) || c == '_' ) ) return false;
    }
    return dot;
}

struct ArgSpec { std::string name, type; bool optional; };

bool ParseSpec ( const char *spec, std::vector<ArgSpec> &out, std::string &error )
{
    out.clear ();
    std::string s = spec ? spec : "";
    size_t start = 0;
    while ( start < s.size () ) {
        size_t end = s.find ( ',', start );
        if ( end == std::string::npos ) end = s.size ();
        std::string item = s.substr ( start, end - start );
        start = end + 1;
        size_t colon = item.find ( ':' );
        if ( colon == std::string::npos || colon == 0 ) { error = "bad argument spec '" + item + "'"; return false; }
        ArgSpec a;
        a.name = item.substr ( 0, colon );
        a.type = item.substr ( colon + 1 );
        a.optional = !a.type.empty () && a.type [a.type.size () - 1] == '?';
        if ( a.optional ) a.type.erase ( a.type.size () - 1 );
        static const char *types [] = { "string", "int", "number", "bool", "object", "array", "any" };
        bool known = false;
        for ( size_t i = 0; i < sizeof ( types ) / sizeof ( types [0] ); ++i ) if ( a.type == types [i] ) known = true;
        if ( !known ) { error = "unknown type '" + a.type + "' in argument spec"; return false; }
        out.push_back ( a );
    }
    return true;
}

bool TypeMatches ( const std::string &type, const RiJson &v )
{
    if ( type == "any" )    return true;
    if ( type == "string" ) return v.IsString ();
    if ( type == "number" ) return v.IsNumber ();
    if ( type == "int" )    return v.IsNumber () && std::floor ( v.number ) == v.number && std::fabs ( v.number ) < 2147483648.0;
    if ( type == "bool" )   return v.IsBool ();
    if ( type == "object" ) return v.IsObject ();
    if ( type == "array" )  return v.IsArray ();
    return false;
}

RiJson ErrorEnvelope ( const std::string &name, const char *code, const std::string &message )
{
    RiJson err = RiJson::Object ();
    err.Set ( "code", RiJson::Str ( code ) ).Set ( "message", RiJson::Str ( message ) );
    RiJson env = RiJson::Object ();
    env.Set ( "ok", RiJson::Bool ( false ) ).Set ( "cmd", RiJson::Str ( name ) ).Set ( "error", err );
    return env;
}

// ---- built-in: cmd.list ----

bool Cmd_List ( const RiJson &args, RiCmdReply &reply )
{
    std::string prefix = args.GetString ( "prefix", "" );
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < RiCommandCount (); ++i ) {
        const RiCmdSpec *s = RiGetCommand ( i );
        if ( !prefix.empty () && std::string ( s->name ).compare ( 0, prefix.size (), prefix ) != 0 ) continue;
        RiJson e = RiJson::Object ();
        e.Set ( "name", RiJson::Str ( s->name ) )
         .Set ( "args", RiJson::Str ( s->args ? s->args : "" ) )
         .Set ( "action", RiJson::Bool ( ( s->flags & RI_CMD_ACTION ) != 0 ) )
         .Set ( "needs_game", RiJson::Bool ( ( s->flags & RI_CMD_NEEDS_GAME ) != 0 ) )
         .Set ( "summary", RiJson::Str ( s->summary ? s->summary : "" ) );
        list.Push ( e );
    }
    reply.result.Set ( "commands", list );
    return true;
}
RI_REGISTER_COMMAND ( "cmd.list", Cmd_List, "prefix:string?", 0, "Every command with its arguments; prefix filters by name" );

}   // namespace

bool RiRegisterCommand ( const RiCmdSpec &spec )
{
    if ( !ValidName ( spec.name ) ) {
        RiRegistryReportProblem ( "command", "bad command name '%s' (want area.verb, lower case)", spec.name ? spec.name : "(null)" );
        return false;
    }
    if ( !spec.fn ) { RiRegistryReportProblem ( "command", "command '%s' has no function", spec.name ); return false; }
    std::vector<ArgSpec> parsed;
    std::string error;
    if ( !ParseSpec ( spec.args, parsed, error ) ) { RiRegistryReportProblem ( "command", "command '%s': %s", spec.name, error.c_str () ); return false; }
    for ( size_t i = 0; i < Specs ().size (); ++i )
        if ( std::string ( Specs () [i].name ) == spec.name ) {
            RiRegistryReportProblem ( "command", "duplicate command '%s'", spec.name );
            return false;
        }
    Specs ().push_back ( spec );
    s_sorted = false;
    return true;
}

int RiCommandCount () { return (int) Specs ().size (); }

const RiCmdSpec *RiGetCommand ( int index )
{
    Sort ();
    return index >= 0 && index < (int) Specs ().size () ? &Specs () [index] : NULL;
}

const RiCmdSpec *RiFindCommand ( const std::string &name )
{
    for ( size_t i = 0; i < Specs ().size (); ++i ) if ( name == Specs () [i].name ) return &Specs () [i];
    return NULL;
}

void RiCmdSetGameCheck ( RiCmdGameCheckFn fn ) { s_gameCheck = fn; }

bool RiCmdCheckArgs ( const char *spec, const RiJson &args, std::string &error )
{
    error.clear ();
    if ( !args.IsObject () && !args.IsNull () ) { error = "args must be an object"; return false; }
    std::vector<ArgSpec> parsed;
    if ( !ParseSpec ( spec, parsed, error ) ) return false;
    for ( size_t i = 0; i < args.members.size (); ++i ) {
        const std::string &key = args.members [i].first;
        bool known = false;
        for ( size_t j = 0; j < parsed.size (); ++j ) if ( parsed [j].name == key ) known = true;
        if ( !known ) { error = "unknown argument '" + key + "'"; return false; }
    }
    for ( size_t j = 0; j < parsed.size (); ++j ) {
        const RiJson *v = args.IsObject () ? args.Get ( parsed [j].name.c_str () ) : NULL;
        if ( !v || v->IsNull () ) {
            if ( !parsed [j].optional ) { error = "missing argument '" + parsed [j].name + "' (" + parsed [j].type + ")"; return false; }
            continue;
        }
        if ( !TypeMatches ( parsed [j].type, *v ) ) {
            error = "argument '" + parsed [j].name + "' must be " + parsed [j].type + ", got " + RiJson::TypeName ( v->type );
            return false;
        }
    }
    return true;
}

RiJson RiCmdRun ( const std::string &name, const RiJson &args )
{
    const RiCmdSpec *spec = RiFindCommand ( name );
    if ( !spec ) return ErrorEnvelope ( name, "unknown_command", "unknown command '" + name + "' (see cmd.list)" );
    std::string error;
    if ( !RiCmdCheckArgs ( spec->args, args, error ) ) return ErrorEnvelope ( name, "bad_args", error + " (args: " + spec->args + ")" );
    if ( ( spec->flags & RI_CMD_NEEDS_GAME ) && !( s_gameCheck && s_gameCheck () ) )
        return ErrorEnvelope ( name, "no_game", "no agent is logged in" );
    RiCmdReply reply;
    RiJson empty = RiJson::Object ();
    bool ok = spec->fn ( args.IsObject () ? args : empty, reply );
    if ( !ok ) return ErrorEnvelope ( name, reply.code.empty () ? "failed" : reply.code.c_str (), reply.message );
    RiJson env = RiJson::Object ();
    env.Set ( "ok", RiJson::Bool ( true ) ).Set ( "cmd", RiJson::Str ( name ) ).Set ( "result", reply.result );
    return env;
}

std::string RiCmdRunText ( const std::string &request )
{
    RiJson req;
    std::string error;
    RiJson env;
    if ( !RiJsonParse ( request, req, error ) ) env = ErrorEnvelope ( "", "bad_request", "request is not JSON: " + error );
    else if ( !req.IsObject () ) env = ErrorEnvelope ( "", "bad_request", "request must be an object {\"cmd\":...,\"args\":{...}}" );
    else {
        const RiJson *cmd = req.Get ( "cmd" );
        const RiJson *args = req.Get ( "args" );
        if ( !cmd || !cmd->IsString () ) env = ErrorEnvelope ( "", "bad_request", "request needs \"cmd\": \"<name>\"" );
        else if ( args && !args->IsObject () && !args->IsNull () ) env = ErrorEnvelope ( cmd->string, "bad_request", "\"args\" must be an object" );
        else env = RiCmdRun ( cmd->string, args ? *args : RiJson::Object () );
        const RiJson *id = req.Get ( "id" );
        if ( id ) env.Set ( "id", *id );
    }
    return RiJsonWrite ( env );
}
