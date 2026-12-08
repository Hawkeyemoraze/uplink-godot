// ReImagined: smoke mode "cmdconsole" for the console commands (cmd_console.cpp, docs/reimagined/COMMANDS.md).
// Connects to a computer with a console screen (the Uplink Test Machine, else the first one found),
// security and trace off (forced: the test is the commands, not getting in), opens the console with
// admin rights, then types through console.type and reads back through console.read: help, cd usr,
// dir (lists a planted file), delete (the file server is empty afterwards: what the screen's own
// delete did), exit (the console's next page is shown). Plus the refusals.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = std::string ( "cmdconsole: " ) + b_; return -1; } } while (0)

const char *kFile = "ri-smoke-console";

int s_phase = 0, s_wait = 0, s_screen = -1;
std::string s_ip;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
RiJson Type ( const char *command ) { return Run ( "console.type", RiJson::Object ().Set ( "command", RiJson::Str ( command ) ) ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }

int ConsoleScreen ( Computer *c )
{
    for ( int i = 0; c && i < c->screens.Size (); ++i ) {
        GenericScreen *g = dynamic_cast<GenericScreen *> ( c->GetComputerScreen ( i ) );
        if ( g && g->SCREEN_TYPE == SCREEN_CONSOLESCREEN ) return i;
    }
    return -1;
}

Computer *FindConsoleComputer ()
{
    Computer *c = game->GetWorld ()->GetComputer ( "Uplink Test Machine" );
    if ( ConsoleScreen ( c ) >= 0 ) return c;
    DArray<VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
    Computer *found = NULL;
    for ( int i = 0; all && i < all->Size () && !found; ++i ) {
        if ( !all->ValidIndex ( i ) || !all->GetData ( i ) ) continue;
        Computer *k = all->GetData ( i )->GetComputer ();
        if ( k && k->TYPE != COMPUTER_TYPE_LAN && ConsoleScreen ( k ) >= 0 ) found = k;
    }
    delete all;
    return found;
}

Computer *Target ()
{
    VLocation *vl = s_ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( (char *) s_ip.c_str () );
    return vl ? vl->GetComputer () : NULL;
}

void Open ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
}

bool HasLine ( const RiJson &read, const std::string &part )
{
    const RiJson *lines = Res ( read ).Get ( "lines" );
    for ( size_t i = 0; lines && i < lines->items.size (); ++i )
        if ( lines->items [i].string.find ( part ) != std::string::npos ) return true;
    return false;
}

// Waits (returns > 0) while the console is still printing.
int Printing ( RiJson &read, std::string &error, const char *what )
{
    read = Run ( "console.read" );
    FAILIF ( !read.GetBool ( "ok", false ), "console.read after %s: %s", what, W ( read ).c_str () );
    if ( Res ( read ).GetBool ( "busy", true ) ) {
        FAILIF ( ++s_wait > 150, "the console still prints 45 s after %s: %s", what, W ( read ).c_str () );
        return 300;
    }
    s_wait = 0;
    return 0;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    RiJson read;

    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "console.read" ) ) != "not_connected", "console.read while idle: %s", W ( Run ( "console.read" ) ).c_str () );
        Computer *c = FindConsoleComputer ();
        FAILIF ( !c, "no computer with a console screen" );
        s_ip = c->ip.str ();
        s_screen = ConsoleScreen ( c );
        Open ( c );
        c->isrunning = true;
        RiSecurityV2Install ( c, false );                       // a first-connect puzzle would sit in the way
        p->GiveLink ( c->ip );
        // the file server holds one known file, for dir and delete
        c->databank.Format ();
        Data *d = new Data ();
        d->SetTitle ( (char *) kFile );
        d->SetDetails ( DATATYPE_DATA, 1 );
        int at = c->databank.FindValidPlacement ( d );
        if ( at < 0 ) { c->databank.SetSize ( c->databank.GetSize () + 4 ); at = c->databank.FindValidPlacement ( d ); }
        c->databank.PutData ( d, at );
        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( s_ip ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        FAILIF ( Code ( Run ( "console.read" ) ) != "wrong_screen", "console.read off a console not refused" );
        FAILIF ( Code ( Type ( "help" ) ) != "wrong_screen", "console.type off a console not refused" );
        RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
        ri->security_level = 1;                                 // admin
        ri->RunScreen ( s_screen, c );
        FAILIF ( Code ( Run ( "console.type" ) ) != "bad_args", "console.type without a command not refused" );
        FAILIF ( Code ( Type ( "   " ) ) != "bad_args", "console.type with a blank command not refused" );
        FAILIF ( Code ( Type ( "dir\ndir" ) ) != "bad_args", "console.type with two lines not refused" );
        RiJson first = Run ( "console.read" );
        FAILIF ( !first.GetBool ( "ok", false ) || Res ( first ).GetString ( "dir", "" ) != "/", "console.read on the console: %s", W ( first ).c_str () );
        RiJson t = Type ( "help" );
        FAILIF ( !t.GetBool ( "ok", false ) || Res ( t ).GetString ( "typed", "" ) != "help", "console.type help: %s", W ( t ).c_str () );
        s_wait = 0;
        s_phase = 1;
        return 300;
    }
    case 1: {
        int w = Printing ( read, error, "help" );
        if ( w != 0 ) return w;
        FAILIF ( !HasLine ( read, "Available commands" ) || !HasLine ( read, "/:>help" ), "help printed no command list: %s", W ( read ).c_str () );
        Type ( "cd usr" );
        s_phase = 2;
        return 300;
    }
    case 2: {
        int w = Printing ( read, error, "cd usr" );
        if ( w != 0 ) return w;
        FAILIF ( Res ( read ).GetString ( "dir", "" ) != "usr", "cd usr left the console in '%s'", Res ( read ).GetString ( "dir", "" ).c_str () );
        Type ( "dir" );
        s_phase = 3;
        return 300;
    }
    case 3: {
        int w = Printing ( read, error, "dir" );
        if ( w != 0 ) return w;
        FAILIF ( !HasLine ( read, "Directory listing for USR:" ) || !HasLine ( read, kFile ), "dir does not list %s: %s", kFile, W ( read ).c_str () );
        Computer *c = Target ();
        FAILIF ( !c, "the computer is gone" );
        Open ( c );                                             // security re-arms on the computer's update
        Type ( "delete" );
        s_phase = 4;
        return 300;
    }
    case 4: {
        int w = Printing ( read, error, "delete" );
        if ( w != 0 ) return w;
        Computer *c = Target ();
        FAILIF ( !c, "the computer is gone" );
        FAILIF ( !HasLine ( read, "All files deleted." ), "delete did not report: %s", W ( read ).c_str () );
        FAILIF ( c->databank.NumDataFiles () != 0, "the file server still holds %d files after delete", c->databank.NumDataFiles () );
        Type ( "exit" );
        s_phase = 5;
        return 300;
    }
    case 5: {
        RiJson r = Run ( "console.read" );
        if ( r.GetBool ( "ok", false ) ) { FAILIF ( ++s_wait > 100, "exit never left the console: %s", W ( r ).c_str () ); return 300; }
        FAILIF ( Code ( r ) != "wrong_screen", "console.read after exit: %s", W ( r ).c_str () );
        RiJson s = Run ( "remote.screen" );
        FAILIF ( Res ( s ).GetInt ( "screen", -1 ) == s_screen, "still on the console screen: %s", W ( s ).c_str () );
        RiSmokeLog ( "cmdconsole: help, cd, dir and delete on %s through the console, then exit", Target () ? Target ()->name.c_str () : "?" );
        Run ( "connection.disconnect" );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdconsole", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
