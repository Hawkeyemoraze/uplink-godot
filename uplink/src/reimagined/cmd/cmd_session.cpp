// ReImagined (command layer): session.list, session.new, session.load, session.end, so a native start screen can
// create, continue and leave agents (docs/reimagined/COMMANDS.md). The work is in session_ops.h, shared with the
// bot "newagent" word. session.started / session.ended events come from the session watcher (cmd_game.cpp).
#include "stdafx.h"
#include <stdio.h>
#include <string>
#include <vector>

#include "app/app.h"
#include "game/game.h"
#include "world/world.h"
#include "world/player.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/cmd/session_ops.h"
#include "reimagined/difficulty/difficulty_game.h"
#include "reimagined/opening/opening.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

bool Fail ( RiSessionResult r, const std::string &why, RiCmdReply &reply )
{
    switch ( r ) {
        case RI_SESSION_RUNNING:            return reply.Fail ( "session_running", why );
        case RI_SESSION_BAD_HANDLE:         return reply.Fail ( "bad_handle", why );
        case RI_SESSION_BAD_PASSWORD:       return reply.Fail ( "bad_password", why );
        case RI_SESSION_EXISTS:             return reply.Fail ( "exists", why );
        case RI_SESSION_UNKNOWN_BACKGROUND: return reply.Fail ( "unknown_background", why );
        case RI_SESSION_UNKNOWN_CITY:       return reply.Fail ( "unknown_city", why );
        case RI_SESSION_UNKNOWN_DIFFICULTY: return reply.Fail ( "unknown_difficulty", why );
        case RI_SESSION_NO_AGENT:           return reply.Fail ( "no_agent", why );
        default:                            return reply.Fail ( "failed", why );
    }
}

void Who ( RiCmdReply &reply )
{
    bool running = RiSessionRunning ();
    Player *p = running ? game->GetWorld ()->GetPlayer () : NULL;     // no GetWorld before the first game: it asserts
    reply.result.Set ( "running", RiJson::Bool ( running ) );
    if ( p ) reply.result.Set ( "handle", RiJson::Str ( p->handle.c_str () ) ).Set ( "balance", RiJson::Num ( p->GetBalance () ) );
}

RiJson Strings ( const std::vector<std::string> &v )
{
    RiJson a = RiJson::Array ();
    for ( size_t i = 0; i < v.size (); ++i ) a.Push ( RiJson::Str ( v [i] ) );
    return a;
}

bool Cmd_SessionList ( const RiJson &, RiCmdReply &reply )
{
    std::vector<std::string> agents, cities, backgrounds, difficulties;
    RiSessionAgents ( agents );
    RiSessionCities ( cities );
    for ( int i = 0; i < RiOpeningChoiceCount (); ++i ) if ( !RiOpeningChoiceId ( i ).empty () ) backgrounds.push_back ( RiOpeningChoiceId ( i ) );
    for ( int i = 0; i < RiDiffChoiceCount (); ++i ) difficulties.push_back ( RiDiffChoiceId ( i ) );
    Who ( reply );
    reply.result.Set ( "agents", Strings ( agents ) ).Set ( "cities", Strings ( cities ) )
                .Set ( "backgrounds", Strings ( backgrounds ) ).Set ( "difficulties", Strings ( difficulties ) );
    return true;
}
RI_REGISTER_COMMAND ( "session.list", Cmd_SessionList, "", 0,
                      "Saved agents, whether one is logged in (handle), and the choices for session.new: cities, backgrounds, difficulties" );

bool Cmd_SessionNew ( const RiJson &args, RiCmdReply &reply )
{
    RiNewAgent a;
    a.handle = args.GetString ( "handle", "" );
    a.password = args.GetString ( "password", "" );
    a.background = args.GetString ( "background", "" );
    a.city = args.GetString ( "city", "" );
    a.difficulty = args.GetString ( "difficulty", "" );
    a.opening = args.GetBool ( "opening", false );
    std::string why;
    RiSessionResult r = RiSessionNew ( a, why );
    if ( r != RI_SESSION_OK ) return Fail ( r, why, reply );
    Who ( reply );
    reply.result.Set ( "background", RiJson::Str ( a.background ) ).Set ( "city", RiJson::Str ( a.city ) ).Set ( "opening", RiJson::Bool ( a.opening ) );
    return true;
}
RI_REGISTER_COMMAND ( "session.new", Cmd_SessionNew,
                      "handle:string,password:string,background:string?,city:string?,difficulty:string?,opening:bool?", RI_CMD_ACTION,
                      "New world and agent, as New Game plus the registration page; opening = opt in to the opening day (as Yes to the tutorial)" );

bool Cmd_SessionLoad ( const RiJson &args, RiCmdReply &reply )
{
    std::string why;
    RiSessionResult r = RiSessionLoad ( args.GetString ( "handle", "" ), why );
    if ( r != RI_SESSION_OK ) return Fail ( r, why, reply );
    Who ( reply );
    return true;
}
RI_REGISTER_COMMAND ( "session.load", Cmd_SessionLoad, "handle:string", RI_CMD_ACTION, "Load a saved agent, as the login screen's Proceed" );

bool Cmd_SessionEnd ( const RiJson &, RiCmdReply &reply )
{
    std::string why, handle;
    if ( RiSessionRunning () ) handle = game->GetWorld ()->GetPlayer ()->handle.c_str ();
    RiSessionResult r = RiSessionEnd ( why );
    if ( r != RI_SESSION_OK ) return Fail ( r, why, reply );
    reply.result.Set ( "saved", RiJson::Str ( handle ) ).Set ( "running", RiJson::Bool ( RiSessionRunning () ) );
    return true;
}
RI_REGISTER_COMMAND ( "session.end", Cmd_SessionEnd, "", RI_CMD_ACTION, "Save and log out to the login screen, as the HUD's main-menu button" );

// ---- smoke mode "cmdsession" ----
// Runs inside the harness's game (SmokeTestAgent): refusals while logged in, save and log out, a second agent
// through session.new, log out again, load the first agent back and check it is the same one.

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const std::string &json = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( json, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
bool Ok ( const RiJson &r ) { return r.GetBool ( "ok", false ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
bool Has ( const RiJson &list, const std::string &s )
{
    for ( size_t i = 0; i < list.items.size (); ++i ) if ( list.items [i].type == RiJson::STRING && list.items [i].string == s ) return true;
    return false;
}

const char *SECOND = "RiSessionB";
std::string s_first;
int s_firstBalance = 0, s_phase = 0;
long long s_cursor = 0;

int Smoke_Stage ( int, std::string &, std::string &error )
{
    switch ( s_phase ) {
    case 0: {
        RiJson list = Run ( "session.list" );
        FAILIF ( !Ok ( list ) || !Res ( list ).GetBool ( "running", false ), "session.list while playing: %s", W ( list ).c_str () );
        s_first = Res ( list ).GetString ( "handle", "" );
        s_firstBalance = Res ( list ).GetInt ( "balance", 0 );
        FAILIF ( !Res ( list ).Get ( "cities" ) || Res ( list ).Get ( "cities" )->items.empty (), "session.list has no cities" );
        FAILIF ( Code ( Run ( "session.new", std::string ( "{\"handle\":\"" ) + SECOND + "\",\"password\":\"pw\"}" ) ) != "session_running", "session.new while playing not refused" );
        FAILIF ( Code ( Run ( "session.load", "{\"handle\":\"" + s_first + "\"}" ) ) != "session_running", "session.load while playing not refused" );
        FAILIF ( Code ( Run ( "session.new", "{\"handle\":\"x\"}" ) ) != "bad_args", "session.new without a password not refused" );
        s_cursor = RiEventLastSeq ();
        RiJson end = Run ( "session.end" );
        FAILIF ( !Ok ( end ) || Res ( end ).GetString ( "saved", "" ) != s_first || Res ( end ).GetBool ( "running", true ), "session.end: %s", W ( end ).c_str () );
        s_phase = 1;
        return 1000;
    }
    case 1: {
        RiJson list = Run ( "session.list" );
        FAILIF ( Res ( list ).GetBool ( "running", true ), "still running after session.end" );
        FAILIF ( !Res ( list ).Get ( "agents" ) || !Has ( *Res ( list ).Get ( "agents" ), s_first ), "session.list misses the saved agent: %s", W ( list ).c_str () );
        FAILIF ( Code ( Run ( "session.end" ) ) != "no_agent", "session.end at the menu not refused" );
        FAILIF ( Code ( Run ( "links.list" ) ) != "no_game", "links.list at the menu not no_game" );
        FAILIF ( Code ( Run ( "session.load", "{\"handle\":\"NoSuchAgent\"}" ) ) != "no_agent", "unknown agent not refused" );
        FAILIF ( Code ( Run ( "session.new", "{\"handle\":\"bad.name\",\"password\":\"pw\"}" ) ) != "bad_handle", "a handle with a dot not refused" );
        FAILIF ( Code ( Run ( "session.new", "{\"handle\":\"" + s_first + "\",\"password\":\"pw\"}" ) ) != "exists", "an existing handle not refused" );
        FAILIF ( Code ( Run ( "session.new", std::string ( "{\"handle\":\"" ) + SECOND + "\",\"password\":\"pw\",\"difficulty\":\"no_such\"}" ) ) != "unknown_difficulty", "unknown difficulty not refused" );
        RiJson made = Run ( "session.new", std::string ( "{\"handle\":\"" ) + SECOND + "\",\"password\":\"pw\",\"opening\":true}" );
        FAILIF ( !Ok ( made ) || Res ( made ).GetString ( "handle", "" ) != SECOND, "session.new: %s", W ( made ).c_str () );
        s_phase = 2;
        return 1000;
    }
    case 2: {
        RiJson st = Run ( "game.state" );
        FAILIF ( Res ( st ).GetString ( "handle", "" ) != SECOND, "game.state after session.new: %s", W ( st ).c_str () );
        // registration is over: off the Uplink registration server, on the agent's own gateway
        RiJson scr = Run ( "remote.screen" );
        FAILIF ( Res ( scr ).GetBool ( "connected", true ) || Res ( scr ).GetString ( "kind", "" ) == "nearestgateway"
                 || Res ( scr ).GetString ( "ip", "" ) != game->GetWorld ()->GetPlayer ()->localhost.str (), "remote.screen after session.new: %s", W ( scr ).c_str () );
        RiJson end = Run ( "session.end" );
        FAILIF ( !Ok ( end ), "session.end of the second agent: %s", W ( end ).c_str () );
        s_phase = 3;
        return 1000;
    }
    case 3: {
        RiJson list = Run ( "session.list" );
        FAILIF ( !Res ( list ).Get ( "agents" ) || !Has ( *Res ( list ).Get ( "agents" ), SECOND ), "the second agent was not saved" );
        RiJson load = Run ( "session.load", "{\"handle\":\"" + s_first + "\"}" );
        FAILIF ( !Ok ( load ) || Res ( load ).GetString ( "handle", "" ) != s_first || Res ( load ).GetInt ( "balance", -1 ) != s_firstBalance,
                 "session.load %s: %s", s_first.c_str (), W ( load ).c_str () );
        s_phase = 4;
        return 1000;
    }
    case 4: {
        RiJson ev = RiEventsSince ( s_cursor, 512 );
        int started = 0, ended = 0;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i ) {
            std::string t = ev.Get ( "events" )->items [i].GetString ( "type", "" );
            if ( t == "session.started" ) ++started;
            if ( t == "session.ended" ) ++ended;
        }
        FAILIF ( started < 2 || ended < 2, "session events: %d started, %d ended", started, ended );
        RiSmokeLog ( "cmdsession: ended %s, made and ended %s, loaded %s back (%d started, %d ended events)", s_first.c_str (), SECOND, s_first.c_str (), started, ended );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdsession", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
