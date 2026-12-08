// ReImagined: the console screen (SCREEN_CONSOLESCREEN, remote.screen kind "console") as commands
// (docs/reimagined/COMMANDS.md).
//   console.read   the console as it is shown: its output lines, the current directory, the prompt,
//                  whether it is still printing
//   console.type   type a command into the console's input box and press its Post button
// Smoke mode "cmdconsole" (cmd_console_smoke.cpp).
//
// The console prints over time: Post queues the command and the screen's Update runs the queue,
// one line every 200 ms and with the pauses its commands ask for (deleting files, shutting down).
// console.type returns at once; read again until busy is false. Everything a typed command does
// (cd, dir, delete, run, shutdown, disconnect, exit) is the screen's own code: console.type only
// fills the box and presses Post, as typing and clicking do.

#include <stdio.h>
#include <string.h>
#include <string>

#include "eclipse.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/consolescreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"

#include "reimagined/cmd/cmd.h"

#include "mmgr.h"

namespace {

const int kLines = 21;          // NUMLINES in consolescreen_interface.cpp: console_text 0 .. 20
const size_t kMaxCommand = 200; // the screen echoes a typed line into a 256-byte buffer with its prompt

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// The console keeps its queue, its directory and its printing state protected; read them, never write.
struct ConsolePeek : ConsoleScreenInterface
{
    static std::string Dir ( ConsoleScreenInterface *c )
    {
        const char *d = ( c->*( &ConsolePeek::currentdir ) ).c_str ();
        return d ? d : "";
    }
    static bool Busy ( ConsoleScreenInterface *c )
    {
        return c->*( &ConsolePeek::waiting ) || c->*( &ConsolePeek::timesync ) != -1 || ( c->*( &ConsolePeek::queue ) ).Size () > 0;
    }
    static int Queued ( ConsoleScreenInterface *c ) { return ( c->*( &ConsolePeek::queue ) ).Size (); }
};

std::string Caption ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    return b && b->caption ? b->caption : "";
}

// The console screen shown, or a refusal.
ConsoleScreenInterface *Shown ( RiCmdReply &reply, Computer **comp )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) { reply.Fail ( "not_connected", "not connected to a computer" ); return NULL; }
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    if ( !ui || !ui->IsVisible () ) { reply.Fail ( "not_ready", "no remote screen is shown" ); return NULL; }
    if ( ui->ScreenID () != SCREEN_CONSOLESCREEN ) { reply.Fail ( "wrong_screen", "open a console screen first" ); return NULL; }
    if ( !EclGetButton ( (char *) "console_typehere" ) || !EclGetButton ( (char *) "console_post" ) ) { reply.Fail ( "not_ready", "the console is not drawn" ); return NULL; }
    ComputerScreen *cs = ui->GetComputerScreen ();
    if ( comp ) *comp = cs ? cs->GetComputer () : NULL;
    return (ConsoleScreenInterface *) ui;
}

void ReadInto ( ConsoleScreenInterface *c, Computer *comp, RiJson &out )
{
    // The output scrolls up from the bottom line: keep the order, drop the blank lines above the first text.
    RiJson lines = RiJson::Array ();
    bool started = false;
    for ( int i = 0; i < kLines; ++i ) {
        char name [32];
        snprintf ( name, sizeof ( name ), "console_text %d", i );
        std::string t = Caption ( name );
        if ( !started && t.find_first_not_of ( " " ) == std::string::npos ) continue;
        started = true;
        lines.Push ( RiJson::Str ( t ) );
    }
    out.Set ( "computer", RiJson::Str ( comp ? comp->name.str () : std::string () ) )
       .Set ( "dir", RiJson::Str ( ConsolePeek::Dir ( c ) ) )
       .Set ( "prompt", RiJson::Str ( Caption ( "console_typehere" ) ) )
       .Set ( "busy", RiJson::Bool ( ConsolePeek::Busy ( c ) ) )
       .Set ( "queued", RiJson::Num ( ConsolePeek::Queued ( c ) ) )
       .Set ( "lines", lines );
}

// ---- console.read ----

bool Cmd_Read ( const RiJson &, RiCmdReply &reply )
{
    Computer *comp = NULL;
    ConsoleScreenInterface *c = Shown ( reply, &comp );
    if ( !c ) return false;
    ReadInto ( c, comp, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "console.read", Cmd_Read, "", RI_CMD_NEEDS_GAME,
                      "The console screen shown: computer, dir, prompt, busy (still printing), queued, lines (its output, oldest first)" );

// ---- console.type ----

bool Cmd_Type ( const RiJson &args, RiCmdReply &reply )
{
    std::string command = args.GetString ( "command", "" );
    if ( command.find_first_not_of ( " " ) == std::string::npos ) return reply.Fail ( "bad_args", "command is required" );
    if ( command.find_first_of ( "\r\n" ) != std::string::npos ) return reply.Fail ( "bad_args", "one line at a time" );
    if ( command.size () > kMaxCommand ) return reply.Fail ( "bad_args", "command is too long" );
    Computer *comp = NULL;
    ConsoleScreenInterface *c = Shown ( reply, &comp );
    if ( !c ) return false;
    // What typing does: the box holds "<dir>:>" and the typed text; Post reads what follows the '>'.
    std::string line = ConsolePeek::Dir ( c ) + ":>" + command;
    EclGetButton ( (char *) "console_typehere" )->SetCaption ( line.c_str () );
    EclGetButton ( (char *) "console_post" )->MouseUp ();
    // Post only queues the command (even exit and disconnect run later, from the screen's Update),
    // so the console is still the screen shown here.
    Computer *after = NULL;
    RiCmdReply tmp;
    ConsoleScreenInterface *again = Shown ( tmp, &after );
    if ( again ) ReadInto ( again, after, reply.result );
    reply.result.Set ( "typed", RiJson::Str ( command ) );
    return true;
}
RI_REGISTER_COMMAND ( "console.type", Cmd_Type, "command:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Type a command into the console and press Post (help, dir, cd <dir>, delete, run <program>, shutdown, disconnect, exit); it prints over time: console.read until busy is false" );

}   // namespace
