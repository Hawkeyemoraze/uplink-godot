// ReImagined: commands that act on the connected computer's screens (docs/reimagined/COMMANDS.md).
//   remote.login, remote.menu, remote.back
//   - smoke mode "cmdremote"
//
// Each command runs the logic the screen's own buttons run. Where that logic reads the Eclipse
// text boxes (user ID and password screens), the command fills the boxes and calls the screen's
// own handler, so the checks, the access log, the trace on admin logins and A4's remembered
// logins all stay the game's. When the Godot front end replaces those screens, the handlers
// move into functions that take the text, and these commands keep their names and codes.
//
// Nothing is kept between calls: the player, the computer and the screen are looked up again
// every time (BUG_PATTERNS.md).

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"

#include "app/globals_defines.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/useridscreen_interface.h"
#include "interface/remoteinterface/passwordscreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/disconnectedscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/linksscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/shareslistscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/security/puzzlescreen.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;
    return game->GetWorld ()->GetPlayer ();
}

std::string Str ( const char *s ) { return s ? s : ""; }

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

// RemoteInterface keeps its screen protected and GetInterfaceScreen asserts when there is none.
struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// The connected computer and the screen it shows. Fails with not_connected / no_screen.
struct Here
{
    Player *player;
    Computer *comp;
    RemoteInterface *ri;
    int index;
    ComputerScreen *cs;
    RemoteInterfaceScreen *ui;
};

// gatewayOk: also the agent's own gateway screens while not connected ("connection terminated", own links).
bool Locate ( Here &h, RiCmdReply &reply, bool gatewayOk = false )
{
    h.player = ThePlayer ();
    h.comp = NULL; h.ri = NULL; h.index = -1; h.cs = NULL; h.ui = NULL;
    if ( !h.player || ( !h.player->IsConnected () && !gatewayOk ) ) return reply.Fail ( "not_connected", "not connected to a computer" );
    VLocation *vl = h.player->GetRemoteHost ();
    h.comp = vl ? vl->GetComputer () : NULL;
    h.ri = Remote ();
    if ( !h.comp || !h.ri ) return reply.Fail ( "not_connected", "no remote computer" );
    h.index = h.ri->currentscreenindex;
    h.cs = h.index >= 0 ? h.comp->GetComputerScreen ( h.index ) : NULL;
    h.ui = ScreenPeek::Of ( h.ri );
    if ( !h.cs ) return reply.Fail ( "no_screen", "the computer shows no screen" );
    return true;
}

// Fills the reply with where the player is now (same fields as remote.screen).
void Where ( RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    RemoteInterface *ri = Remote ();
    VLocation *vl = p && p->IsConnected () ? p->GetRemoteHost () : NULL;
    Computer *comp = vl ? vl->GetComputer () : NULL;
    int index = ri ? ri->currentscreenindex : -1;
    ComputerScreen *cs = comp && index >= 0 ? comp->GetComputerScreen ( index ) : NULL;
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( ri );
    reply.result.Set ( "screen", RiJson::Num ( index ) )
                .Set ( "type", RiJson::Num ( ui ? ui->ScreenID () : -1 ) )
                .Set ( "title", RiJson::Str ( cs ? Str ( cs->maintitle ) : std::string () ) )
                .Set ( "subtitle", RiJson::Str ( cs ? Str ( cs->subtitle ) : std::string () ) )
                .Set ( "security_level", RiJson::Num ( ri ? ri->security_level : 10 ) )
                .Set ( "security_name", RiJson::Str ( ri ? Str ( ri->security_name ) : std::string () ) )
                .Set ( "connected", RiJson::Bool ( p && p->IsConnected () ) );
}

// Moves to screen 'next' on comp, refusing a screen the computer does not have (RunScreen aborts on one).
bool Go ( Computer *comp, int next, RiCmdReply &reply )
{
    if ( next < 0 || !comp->GetComputerScreen ( next ) ) {
        char b [96];
        snprintf ( b, sizeof ( b ), "screen %d does not exist on this computer", next );
        return reply.Fail ( "no_screen", b );
    }
    Remote ()->RunScreen ( next, comp );
    Where ( reply );
    return true;
}

bool SetBox ( const char *name, const std::string &text )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    std::vector<char> buf ( text.begin (), text.end () );
    buf.push_back ( '\0' );
    b->SetCaption ( &buf [0] );
    return true;
}

// ---- remote.login ----

bool Cmd_Login ( const RiJson &args, RiCmdReply &reply )
{
    Here h;
    if ( !Locate ( h, reply ) ) return false;
    std::string user = args.GetString ( "user", "" );
    std::string password = args.GetString ( "password", "" );
    if ( user.size () >= SIZE_PERSON_NAME || password.size () >= 64 ) return reply.Fail ( "bad_args", "user or password too long" );

    if ( UserIDScreen *uid = dynamic_cast<UserIDScreen *> ( h.cs ) ) {
        if ( !h.ui || h.ui->ScreenID () != SCREEN_USERIDSCREEN || !h.ui->IsVisible () )
            return reply.Fail ( "not_ready", "the user ID screen is not shown yet" );
        bool known = h.comp->recordbank.GetRecordFromNamePassword ( (char *) user.c_str (), (char *) password.c_str () ) != NULL;
        if ( !SetBox ( "useridscreen_name", user ) || !SetBox ( "useridscreen_code", password ) )
            return reply.Fail ( "not_ready", "the user ID screen has no text boxes" );
        ( (UserIDScreenInterface *) h.ui )->ReturnKeyPressed ();   // = its Proceed: the screen's own check, log and next page
        if ( !known ) return reply.Fail ( "refused", "invalid name or code" );
        (void) uid;
        Where ( reply );
        return true;
    }
    if ( PasswordScreen *ps = dynamic_cast<PasswordScreen *> ( h.cs ) ) {
        if ( !h.ui || h.ui->ScreenID () != SCREEN_PASSWORDSCREEN || !h.ui->IsVisible () )
            return reply.Fail ( "not_ready", "the password screen is not shown yet" );
        if ( password != Str ( ps->password ) ) return reply.Fail ( "refused", "wrong password" );
        if ( !SetBox ( "passwordscreen_password", password ) ) return reply.Fail ( "not_ready", "the password screen has no text box" );
        ( (PasswordScreenInterface *) h.ui )->Update ();   // the screen's own check, log and next page
        Where ( reply );
        return true;
    }
    return reply.Fail ( "wrong_screen", "not a login screen" );
}
RI_REGISTER_COMMAND ( "remote.login", Cmd_Login, "user:string?,password:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Log in on the user ID or password screen shown, as its Proceed does; returns the new screen and security level" );

// ---- remote.menu ----

bool Cmd_Menu ( const RiJson &args, RiCmdReply &reply )
{
    Here h;
    if ( !Locate ( h, reply ) ) return false;
    MenuScreen *ms = dynamic_cast<MenuScreen *> ( h.cs );
    if ( !ms ) return reply.Fail ( "wrong_screen", "not a menu screen" );
    int option = args.GetInt ( "option", -1 );
    if ( option < 0 || option >= ms->NumOptions () ) {
        char b [96];
        snprintf ( b, sizeof ( b ), "no option %d (the menu has %d)", option, ms->NumOptions () );
        return reply.Fail ( "no_option", b );
    }
    if ( h.ri->security_level > ms->GetSecurity ( option ) )      // same rule that dims the option on screen
        return reply.Fail ( "denied", "you do not have clearance for this option" );
    return Go ( h.comp, ms->GetNextPage ( option ), reply );
}
RI_REGISTER_COMMAND ( "remote.menu", Cmd_Menu, "option:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Pick option N (from 0) on the menu screen shown, as clicking it does" );

bool Cmd_MenuList ( const RiJson &, RiCmdReply &reply )
{
    Here h;
    if ( !Locate ( h, reply ) ) return false;
    MenuScreen *ms = dynamic_cast<MenuScreen *> ( h.cs );
    if ( !ms ) return reply.Fail ( "wrong_screen", "not a menu screen" );
    RiJson items = RiJson::Array ();
    for ( int i = 0; i < ms->NumOptions (); ++i )
        items.Push ( RiJson::Object ().Set ( "option", RiJson::Num ( i ) ).Set ( "caption", RiJson::Str ( Str ( ms->GetCaption ( i ) ) ) )
                                      .Set ( "security", RiJson::Num ( ms->GetSecurity ( i ) ) )
                                      .Set ( "allowed", RiJson::Bool ( h.ri->security_level <= ms->GetSecurity ( i ) ) ) );
    reply.result.Set ( "options", items ).Set ( "security_level", RiJson::Num ( h.ri->security_level ) );
    return true;
}
RI_REGISTER_COMMAND ( "remote.options", Cmd_MenuList, "", RI_CMD_NEEDS_GAME,
                      "The options of the menu screen shown: caption, security, whether you may pick it" );

// ---- remote.back ----

// The page a screen's Close / Continue / OK button goes to, or -2 when it has none.
int NextPageOf ( ComputerScreen *cs )
{
    if ( MessageScreen *m = dynamic_cast<MessageScreen *> ( cs ) )           return m->buttonmessage && *m->buttonmessage ? m->nextpage : -2;
    if ( GenericScreen *g = dynamic_cast<GenericScreen *> ( cs ) )           return g->nextpage;
    if ( LogScreen *l = dynamic_cast<LogScreen *> ( cs ) )                   return l->nextpage;
    if ( LinksScreen *k = dynamic_cast<LinksScreen *> ( cs ) )               return k->nextpage;
    if ( BBSScreen *b = dynamic_cast<BBSScreen *> ( cs ) )                   return b->nextpage;
    if ( DisconnectedScreen *d = dynamic_cast<DisconnectedScreen *> ( cs ) ) return d->nextpage;
    if ( SharesListScreen *sl = dynamic_cast<SharesListScreen *> ( cs ) )    return sl->nextpage;     // the share list's Close
    return -2;
}

bool Cmd_Back ( const RiJson &, RiCmdReply &reply )
{
    Here h;
    if ( !Locate ( h, reply, true ) ) return false;
    int next = NextPageOf ( h.cs );
    if ( next == -2 ) return reply.Fail ( "wrong_screen", "this screen has no Close or Continue button" );
    if ( next == -1 ) return reply.Fail ( "no_screen", "this screen's button goes nowhere" );
    return Go ( h.comp, next, reply );
}
RI_REGISTER_COMMAND ( "remote.back", Cmd_Back, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press the shown screen's Close / Continue / OK (message, file server, records, logs, links, BBS, share list, disconnected)" );

// ---- smoke mode "cmdremote" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const std::string &argsJson = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( argsJson, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}

std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
int ResultInt ( const RiJson &r, const char *key ) { const RiJson *res = r.Get ( "result" ); return res ? res->GetInt ( key, -99 ) : -99; }

// A computer whose screen 0 is a user ID screen leading to a menu with an admin-only option and an
// option open to a level-5 user that goes to a screen with a Close button. Found, not assumed, so
// data-defined worlds keep working.
struct Target { std::string ip; int menu, openOption, adminOption; };

bool FindTarget ( Player *p, Target &t )
{
    DArray<VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
    bool found = false;
    for ( int i = 0; all && i < all->Size () && !found; ++i ) {
        if ( !all->ValidIndex ( i ) || !all->GetData ( i ) ) continue;
        Computer *c = all->GetData ( i )->GetComputer ();
        if ( !c || strcmp ( c->ip, p->localhost ) == 0 ) continue;
        UserIDScreen *uid = dynamic_cast<UserIDScreen *> ( c->GetComputerScreen ( 0 ) );
        if ( !uid || uid->nextpage < 0 ) continue;
        MenuScreen *ms = dynamic_cast<MenuScreen *> ( c->GetComputerScreen ( uid->nextpage ) );
        if ( !ms ) continue;
        int open = -1, admin = -1;
        for ( int o = 0; o < ms->NumOptions (); ++o ) {
            ComputerScreen *next = c->GetComputerScreen ( ms->GetNextPage ( o ) );
            if ( !next ) continue;
            if ( ms->GetSecurity ( o ) < 5 && admin < 0 ) admin = o;
            int back = NextPageOf ( next );
            if ( ms->GetSecurity ( o ) >= 5 && open < 0 && back >= 0 && c->GetComputerScreen ( back ) ) open = o;
        }
        if ( open < 0 || admin < 0 ) continue;
        t.ip = c->ip; t.menu = uid->nextpage; t.openOption = open; t.adminOption = admin;
        found = true;
    }
    delete all;
    return found;
}

Target s_target;
long long s_cursor = 0;
const char *GUEST = "ri-smoke-guest";
const char *PASS = "ri-smoke-pw";

Computer *TargetComputer ()
{
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) s_target.ip.c_str () );
    return vl ? vl->GetComputer () : NULL;
}

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );

    if ( stage == 0 ) {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "remote.menu", "{\"option\":0}" ) ) != "not_connected", "remote.menu when idle not refused" );
        FAILIF ( Code ( Run ( "remote.login", "{\"password\":\"x\"}" ) ) != "not_connected", "remote.login when idle not refused" );
        FAILIF ( Code ( Run ( "remote.menu" ) ) != "bad_args", "remote.menu without option not refused" );

        FAILIF ( !FindTarget ( p, s_target ), "no computer with a user ID screen, a menu, an open and an admin option" );
        Computer *c = TargetComputer ();
        // force what the test needs: known, running, no trace, a known admin password and a level-5 user
        c->isrunning = true;
        c->SetTraceSpeed ( -1 );
        p->GiveLink ( c->ip );
        Record *admin = c->recordbank.GetRecordFromName ( (char *) RECORDBANK_ADMIN );
        if ( admin ) admin->ChangeField ( (char *) RECORDBANK_PASSWORD, (char *) PASS );
        else {
            Record *r = new Record ();
            r->AddField ( (char *) RECORDBANK_NAME, (char *) RECORDBANK_ADMIN );
            r->AddField ( (char *) RECORDBANK_PASSWORD, (char *) PASS );
            r->AddField ( (char *) RECORDBANK_SECURITY, 1 );
            c->recordbank.AddRecord ( r );
        }
        if ( !c->recordbank.GetRecordFromName ( (char *) GUEST ) ) {
            Record *r = new Record ();
            r->AddField ( (char *) RECORDBANK_NAME, (char *) GUEST );
            r->AddField ( (char *) RECORDBANK_PASSWORD, (char *) PASS );
            r->AddField ( (char *) RECORDBANK_SECURITY, 5 );
            c->recordbank.AddRecord ( r );
        }
        // Security v2 places its systems on the first visit, and in some worlds that puts an
        // after-login puzzle between the user ID screen and the menu. Place them now and route the
        // login straight to the menu again; the puzzle screen stays, so a reconnect adds no other.
        RiSecurityV2Install ( c, false );
        UserIDScreen *uid = dynamic_cast<UserIDScreen *> ( c->GetComputerScreen ( 0 ) );
        FAILIF ( !uid, "the target lost its user ID screen" );
        if ( uid->nextpage != s_target.menu ) {
            SecurityPuzzleScreen *gate = dynamic_cast<SecurityPuzzleScreen *> ( c->GetComputerScreen ( uid->nextpage ) );
            FAILIF ( !gate || gate->nextpage != s_target.menu, "the login no longer leads to the menu (screen %d)", uid->nextpage );
            uid->nextpage = s_target.menu;
        }
        s_cursor = RiEventLastSeq ();
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_target.ip + "\",\"hops\":0}" );
        FAILIF ( !r.GetBool ( "ok", false ), "connect to %s: %s", s_target.ip.c_str (), W ( r ).c_str () );
        return 500;     // let the user ID screen build its boxes
    }
    if ( stage == 1 ) {
        FAILIF ( Code ( Run ( "remote.menu", "{\"option\":0}" ) ) != "wrong_screen", "remote.menu on the login screen not refused" );
        FAILIF ( Code ( Run ( "remote.back" ) ) != "wrong_screen", "remote.back on the login screen not refused" );
        RiJson bad = Run ( "remote.login", std::string ( "{\"user\":\"" ) + GUEST + "\",\"password\":\"wrong\"}" );
        FAILIF ( Code ( bad ) != "refused", "a wrong password was not refused: %s", W ( bad ).c_str () );
        FAILIF ( Remote ()->currentscreenindex != 0, "a refused login moved off the login screen" );
        RiJson ok = Run ( "remote.login", std::string ( "{\"user\":\"" ) + GUEST + "\",\"password\":\"" + PASS + "\"}" );
        FAILIF ( !ok.GetBool ( "ok", false ), "guest login: %s", W ( ok ).c_str () );
        FAILIF ( ResultInt ( ok, "screen" ) != s_target.menu || ResultInt ( ok, "security_level" ) != 5, "guest login result: %s", W ( ok ).c_str () );
        // the screen's own log line was written
        Computer *c = TargetComputer ();
        bool logged = false;
        for ( int i = 0; i < c->logbank.logs.Size (); ++i )
            if ( c->logbank.logs.ValidIndex ( i ) && c->logbank.logs.GetData ( i )->data1 && strstr ( c->logbank.logs.GetData ( i )->data1, GUEST ) ) logged = true;
        FAILIF ( !logged, "the login left no access log" );
        return 500;
    }
    if ( stage == 2 ) {
        RiJson opts = Run ( "remote.options" );
        FAILIF ( !opts.GetBool ( "ok", false ), "remote.options: %s", W ( opts ).c_str () );
        char buf [64];
        snprintf ( buf, sizeof ( buf ), "{\"option\":%d}", s_target.adminOption );
        RiJson denied = Run ( "remote.menu", buf );
        FAILIF ( Code ( denied ) != "denied", "the admin option was not denied to a level-5 user: %s", W ( denied ).c_str () );
        FAILIF ( Code ( Run ( "remote.menu", "{\"option\":99}" ) ) != "no_option", "option 99 not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"option\":%d}", s_target.openOption );
        RiJson open = Run ( "remote.menu", buf );
        FAILIF ( !open.GetBool ( "ok", false ), "open option: %s", W ( open ).c_str () );
        return 500;
    }
    if ( stage == 3 ) {
        RiJson back = Run ( "remote.back" );
        FAILIF ( !back.GetBool ( "ok", false ), "remote.back: %s", W ( back ).c_str () );
        // the screen changes were reported as events
        RiJson ev = RiEventsSince ( s_cursor, 512 );
        int changes = 0;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i )
            if ( ev.Get ( "events" )->items [i].GetString ( "type", "" ) == "screen.changed" ) ++changes;
        FAILIF ( changes < 3, "expected screen.changed for login, option and back, got %d: %s", changes, W ( ev ).c_str () );
        // admin: log in again from the start and take the admin option
        Run ( "connection.disconnect" );
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_target.ip + "\",\"hops\":0}" );
        FAILIF ( !r.GetBool ( "ok", false ), "reconnect: %s", W ( r ).c_str () );
        return 500;
    }
    if ( stage == 4 ) {
        RiJson ok = Run ( "remote.login", std::string ( "{\"user\":\"admin\",\"password\":\"" ) + PASS + "\"}" );
        FAILIF ( !ok.GetBool ( "ok", false ) || ResultInt ( ok, "security_level" ) > 1, "admin login: %s", W ( ok ).c_str () );
        char buf [64];
        snprintf ( buf, sizeof ( buf ), "{\"option\":%d}", s_target.adminOption );
        RiJson adm = Run ( "remote.menu", buf );
        FAILIF ( !adm.GetBool ( "ok", false ), "admin option as admin: %s", W ( adm ).c_str () );
        RiSmokeLog ( "cmdremote: %s menu %d, open option %d, admin option %d -> screen %d", s_target.ip.c_str (), s_target.menu,
                     s_target.openOption, s_target.adminOption, ResultInt ( adm, "screen" ) );
        Run ( "connection.disconnect" );
        return 0;
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdremote", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
