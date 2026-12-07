// ReImagined: unit tests for the sim/UI command layer (reimagined/cmd, docs/reimagined/COMMANDS.md).
// No framework on purpose: plain checks with messages, exit code = failures.

#include <stdio.h>
#include <string>

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/core/registrar.h"

static int g_failures = 0;
static int g_checks = 0;
#define CHECK(cond) do { ++g_checks; if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static bool g_game = false;
static bool GameCheck () { return g_game; }

static bool Cmd_Echo ( const RiJson &args, RiCmdReply &reply )
{
    reply.result.Set ( "text", RiJson::Str ( args.GetString ( "text", "" ) ) ).Set ( "times", RiJson::Num ( args.GetInt ( "times", 1 ) ) );
    return true;
}
RI_REGISTER_COMMAND ( "test.echo", Cmd_Echo, "text:string,times:int?", 0, "echo" );

static bool Cmd_Refuse ( const RiJson &, RiCmdReply &reply ) { return reply.Fail ( "no_target", "nothing to do" ); }
RI_REGISTER_COMMAND ( "test.refuse", Cmd_Refuse, "", RI_CMD_ACTION, "always fails" );

static bool Cmd_InGame ( const RiJson &, RiCmdReply & ) { return true; }
RI_REGISTER_COMMAND ( "test.ingame", Cmd_InGame, "", RI_CMD_NEEDS_GAME, "needs a game" );

static bool Cmd_Any ( const RiJson &, RiCmdReply & ) { return true; }

static std::string Code ( const RiJson &env ) { const RiJson *e = env.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }

static void TestRegistry ()
{
    int problemsBefore = RiRegistryProblemCount ();
    CHECK ( RiFindCommand ( "test.echo" ) != NULL );
    CHECK ( RiFindCommand ( "cmd.list" ) != NULL );                 // built in
    CHECK ( !RiRegisterCommand ( RiCmdSpec { "test.echo", Cmd_Any, "", 0, "dup" } ) );
    CHECK ( !RiRegisterCommand ( RiCmdSpec { "NoDot", Cmd_Any, "", 0, "bad name" } ) );
    CHECK ( !RiRegisterCommand ( RiCmdSpec { "test.Upper", Cmd_Any, "", 0, "bad name" } ) );
    CHECK ( !RiRegisterCommand ( RiCmdSpec { "test.badspec", Cmd_Any, "x:float", 0, "bad type" } ) );
    CHECK ( !RiRegisterCommand ( RiCmdSpec { "test.nofn", NULL, "", 0, "no fn" } ) );
    CHECK ( RiRegistryProblemCount () == problemsBefore + 5 );
    // sorted by name
    for ( int i = 1; i < RiCommandCount (); ++i ) CHECK ( std::string ( RiGetCommand ( i - 1 )->name ) < RiGetCommand ( i )->name );
}

static void TestArgs ()
{
    std::string err;
    RiJson a = RiJson::Object ();
    CHECK ( !RiCmdCheckArgs ( "text:string", a, err ) && err.find ( "missing argument 'text'" ) != std::string::npos );
    a.Set ( "text", RiJson::Num ( 3 ) );
    CHECK ( !RiCmdCheckArgs ( "text:string", a, err ) && err.find ( "must be string" ) != std::string::npos );
    a.Set ( "text", RiJson::Str ( "hi" ) );
    CHECK ( RiCmdCheckArgs ( "text:string", a, err ) );
    a.Set ( "extra", RiJson::Bool ( true ) );
    CHECK ( !RiCmdCheckArgs ( "text:string", a, err ) && err.find ( "unknown argument 'extra'" ) != std::string::npos );
    RiJson n = RiJson::Object ();
    n.Set ( "n", RiJson::Num ( 2.5 ) );
    CHECK ( !RiCmdCheckArgs ( "n:int", n, err ) );
    CHECK ( RiCmdCheckArgs ( "n:number", n, err ) );
    n.Set ( "n", RiJson::Num ( 4 ) );
    CHECK ( RiCmdCheckArgs ( "n:int", n, err ) );
    CHECK ( RiCmdCheckArgs ( "n:int?", RiJson::Object (), err ) );
    CHECK ( RiCmdCheckArgs ( "", RiJson (), err ) );                 // null args = no args
    CHECK ( !RiCmdCheckArgs ( "", RiJson::Array (), err ) );
}

static void TestRun ()
{
    RiCmdSetGameCheck ( GameCheck );
    RiJson a = RiJson::Object ();
    a.Set ( "text", RiJson::Str ( "hello" ) );
    RiJson env = RiCmdRun ( "test.echo", a );
    CHECK ( env.GetBool ( "ok", false ) );
    CHECK ( env.GetString ( "cmd", "" ) == "test.echo" );
    CHECK ( env.Get ( "result" ) && env.Get ( "result" )->GetString ( "text", "" ) == "hello" );
    CHECK ( env.Get ( "result" )->GetInt ( "times", 0 ) == 1 );

    CHECK ( Code ( RiCmdRun ( "test.nothing", a ) ) == "unknown_command" );
    CHECK ( Code ( RiCmdRun ( "test.echo", RiJson::Object () ) ) == "bad_args" );
    RiJson refused = RiCmdRun ( "test.refuse", RiJson::Object () );
    CHECK ( Code ( refused ) == "no_target" && refused.Get ( "error" )->GetString ( "message", "" ) == "nothing to do" );

    g_game = false;
    CHECK ( Code ( RiCmdRun ( "test.ingame", RiJson::Object () ) ) == "no_game" );
    g_game = true;
    CHECK ( RiCmdRun ( "test.ingame", RiJson::Object () ).GetBool ( "ok", false ) );

    // text form, as the C API and the bot use it
    std::string r = RiCmdRunText ( "{\"cmd\":\"test.echo\",\"args\":{\"text\":\"x\",\"times\":3},\"id\":\"abc\"}" );
    CHECK ( r == "{\"ok\":true,\"cmd\":\"test.echo\",\"result\":{\"text\":\"x\",\"times\":3},\"id\":\"abc\"}" );
    CHECK ( RiCmdRunText ( "nope" ).find ( "\"bad_request\"" ) != std::string::npos );
    CHECK ( RiCmdRunText ( "[1]" ).find ( "\"bad_request\"" ) != std::string::npos );
    CHECK ( RiCmdRunText ( "{\"args\":{}}" ).find ( "\"bad_request\"" ) != std::string::npos );
    CHECK ( RiCmdRunText ( "{\"cmd\":\"test.echo\",\"args\":[1]}" ).find ( "\"bad_request\"" ) != std::string::npos );
    CHECK ( RiCmdRunText ( "{\"cmd\":\"test.refuse\"}" ).find ( "\"no_target\"" ) != std::string::npos );

    RiJson listArgs = RiJson::Object ();
    listArgs.Set ( "prefix", RiJson::Str ( "test." ) );
    RiJson list = RiCmdRun ( "cmd.list", listArgs );
    const RiJson *cmds = list.Get ( "result" ) ? list.Get ( "result" )->Get ( "commands" ) : NULL;
    CHECK ( cmds && cmds->items.size () == 3 );
    CHECK ( cmds && cmds->items [1].GetString ( "name", "" ) == "test.ingame" && cmds->items [1].GetBool ( "needs_game", false ) );
    CHECK ( cmds && cmds->items [2].GetBool ( "action", false ) );
}

static int g_pollHookRuns = 0;
static void PollHook () { ++g_pollHookRuns; RiEventEmit ( "test.fromhook", RiJson::Object () ); }
static void StampDate ( RiJson &e ) { e.Set ( "date", RiJson::Str ( "today" ) ); }

static void TestEvents ()
{
    RiJson none = RiEventsSince ( 0 );
    CHECK ( none.Get ( "events" )->items.empty () && none.GetInt ( "next", -1 ) == 0 && none.GetInt ( "dropped", -1 ) == 0 );

    RiEventSetStamp ( StampDate );
    RiEventEmit ( "test.a", RiJson::Object ().Set ( "n", RiJson::Num ( 1 ) ) );
    RiEventEmit ( "test.b", RiJson () );
    RiJson r = RiEventsSince ( 0 );
    const RiJson *ev = r.Get ( "events" );
    CHECK ( ev->items.size () == 2 );
    CHECK ( ev->items [0].GetInt ( "seq", 0 ) == 1 && ev->items [0].GetString ( "type", "" ) == "test.a" );
    CHECK ( ev->items [0].GetString ( "date", "" ) == "today" );
    CHECK ( ev->items [0].Get ( "data" )->GetInt ( "n", 0 ) == 1 );
    CHECK ( ev->items [1].Get ( "data" )->IsObject () );            // null data becomes {}
    CHECK ( r.GetInt ( "next", 0 ) == 2 );
    CHECK ( RiEventsSince ( 2 ).Get ( "events" )->items.empty () );
    CHECK ( RiEventsSince ( 1 ).Get ( "events" )->items.size () == 1 );

    // max: the cursor stops at the last event handed out
    for ( int i = 0; i < 10; ++i ) RiEventEmit ( "test.many", RiJson::Object () );
    RiJson part = RiEventsSince ( 2, 4 );
    CHECK ( part.Get ( "events" )->items.size () == 4 && part.GetInt ( "next", 0 ) == 6 );
    RiJson rest = RiEventsSince ( 6, 100 );
    CHECK ( rest.Get ( "events" )->items.size () == 6 && rest.GetInt ( "next", 0 ) == 12 );

    // a cursor from the future restarts at now
    CHECK ( RiEventsSince ( 999 ).GetInt ( "next", 0 ) == 12 );

    // overflow: the oldest are dropped and the reader is told how many
    long long before = RiEventLastSeq ();
    for ( int i = 0; i < RiEventCapacity () + 5; ++i ) RiEventEmit ( "test.flood", RiJson::Object () );
    RiJson flooded = RiEventsSince ( before, RiEventCapacity () + 100 );
    CHECK ( flooded.GetInt ( "dropped", 0 ) == 5 );
    CHECK ( (int) flooded.Get ( "events" )->items.size () == RiEventCapacity () );
    CHECK ( flooded.GetInt ( "next", 0 ) == (int) RiEventLastSeq () );

    // cleared ring: no endless "dropped" loop, the cursor moves to now
    RiEventClear ();
    RiJson cleared = RiEventsSince ( 0 );
    CHECK ( cleared.Get ( "events" )->items.empty () && cleared.GetInt ( "next", 0 ) == (int) RiEventLastSeq () );

    // the poll hook runs before a read, so watchers can report first
    RiEventSetPollHook ( PollHook );
    long long at = RiEventLastSeq ();
    RiJson hooked = RiEventsSince ( at );
    CHECK ( g_pollHookRuns == 1 && hooked.Get ( "events" )->items.size () == 1 );
    CHECK ( hooked.Get ( "events" )->items [0].GetString ( "type", "" ) == "test.fromhook" );
    RiEventSetPollHook ( NULL );
    RiEventSetStamp ( NULL );
}

int main ()
{
    TestRegistry ();
    TestArgs ();
    TestRun ();
    TestEvents ();
    printf ( "%d checks, %d failures\n", g_checks, g_failures );
    return g_failures;
}
