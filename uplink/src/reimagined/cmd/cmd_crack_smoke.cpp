// ReImagined: smoke mode "cmdcrack" for tool.run {login:true} (cmd_tools.cpp, docs/reimagined/COMMANDS.md).
// Finds a computer whose first screen asks for a user ID, hides the task manager (as the Godot
// front end has none), makes the crack quick (easy screen, no
// security, no trace), buys Password_Breaker and Dictionary_Hacker, then: the refusals, the
// Dictionary_Hacker on a user whose password is the dictionary's first word, the Password_Breaker
// on admin, tool.ended with the passwords, the codes the agent was given, and a login with them.

#include <stdio.h>
#include <string.h>
#include <string>

#include "eclipse.h"
#include "vanbakel.h"

#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = "phase " + std::to_string ( s_phase ) + ": " + b_; return -1; } } while (0)

const char *USER = "ricrackuser";
int s_phase = 0, s_wait = 0, s_pid = -1;
long long s_cursor = 0;
std::string s_ip, s_dictWord, s_adminPassword;

RiJson Run ( const char *name, const std::string &argsJson = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( argsJson, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }

Computer *Target ()
{
    VLocation *vl = game->GetWorld ()->GetVLocation ( s_ip.c_str () );
    return vl ? vl->GetComputer () : NULL;
}

// No security (no trace from a monitor, no proxy), an easy screen; a disabled system re-arms on the
// computer's update, so this runs again before each step.
void Ease ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    UserIDScreen *uid = dynamic_cast<UserIDScreen *> ( c->GetComputerScreen ( 0 ) );
    if ( uid ) uid->difficulty = 1;
}

bool FindTarget ( Player *p )
{
    DArray<VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
    bool found = false;
    for ( int i = 0; all && i < all->Size () && !found; ++i ) {
        if ( !all->ValidIndex ( i ) || !all->GetData ( i ) ) continue;
        Computer *c = all->GetData ( i )->GetComputer ();
        if ( !c || strcmp ( c->ip, p->localhost ) == 0 ) continue;
        UserIDScreen *uid = dynamic_cast<UserIDScreen *> ( c->GetComputerScreen ( 0 ) );
        if ( !uid || uid->nextpage < 0 || !c->recordbank.GetRecordFromName ( RECORDBANK_ADMIN ) ) continue;
        RiSecurityV2Install ( c, false );               // a first-connect puzzle would sit after the login
        if ( !dynamic_cast<MenuScreen *> ( c->GetComputerScreen ( uid->nextpage ) ) ) continue;
        s_ip = c->ip.str ();
        found = true;
    }
    delete all;
    return found;
}

// The tool.ended event for s_pid since s_cursor, or NULL.
bool Ended ( RiJson &out )
{
    RiJson ev = RiEventsSince ( s_cursor, 512 );
    const RiJson *list = ev.Get ( "events" );
    for ( size_t i = 0; list && i < list->items.size (); ++i ) {
        const RiJson &e = list->items [i];
        const RiJson *d = e.Get ( "data" );
        if ( e.GetString ( "type", "" ) == "tool.ended" && d && d->GetInt ( "pid", -1 ) == s_pid ) { out = *d; return true; }
    }
    return false;
}

// The agent can hold several codes for one computer (one per user), so look through all of them.
bool HasCode ( Player *p, const std::string &code )
{
    if ( !p ) return false;
    DArray <char *> *ips = p->codes.ConvertIndexToDArray ();
    DArray <char *> *codes = p->codes.ConvertToDArray ();
    bool found = false;
    for ( int i = 0; ips && codes && i < ips->Size () && !found; ++i )
        if ( ips->ValidIndex ( i ) && codes->ValidIndex ( i ) && ips->GetData ( i ) && codes->GetData ( i ) )
            found = s_ip == ips->GetData ( i ) && code == codes->GetData ( i );
    delete ips;
    delete codes;
    return found;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = game->GetWorld ()->GetPlayer ();
    FAILIF ( !p || !RiCmdInSession (), "no agent" );

    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Password_Breaker\",\"login\":true}" ) ) != "not_connected", "login crack when idle not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Password_Breaker\",\"login\":true,\"file\":0}" ) ) != "bad_args", "login and file together not refused" );
        FAILIF ( !FindTarget ( p ), "no computer with a user ID screen in front of a menu" );
        Computer *c = Target ();
        c->isrunning = true;
        c->SetTraceSpeed ( -1 );
        Ease ( c );
        p->GiveLink ( c->ip );
        // A user whose password is a dictionary word, for the Dictionary_Hacker.
        s_dictWord = game->GetWorld ()->GetPassword ( 0 );
        Record *r = c->recordbank.GetRecordFromName ( USER );
        if ( !r ) {
            r = new Record ();
            r->AddField ( (char *) RECORDBANK_NAME, USER );
            r->AddField ( (char *) RECORDBANK_PASSWORD, s_dictWord.c_str () );
            r->AddField ( (char *) RECORDBANK_SECURITY, "1" );
            c->recordbank.AddRecord ( r );
        }
        Record *admin = c->recordbank.GetRecordFromName ( RECORDBANK_ADMIN );
        admin->ChangeField ( (char *) RECORDBANK_SECURITY, "1" );
        s_adminPassword = admin->GetField ( RECORDBANK_PASSWORD ) ? admin->GetField ( RECORDBANK_PASSWORD ) : "";
        FAILIF ( s_adminPassword.empty (), "%s: admin has no password", c->name.c_str () );
        char why [] = "Smoke test: crackers";
        p->ChangeBalance ( 100000, why );
        const char *tools [3] = { "Password_Breaker", "Dictionary_Hacker", "File_Copier" };
        for ( int k = 0; k < 3; ++k ) {
            if ( p->gateway.databank.GetData ( (char *) tools [k] ) ) continue;
            RiJson r2 = Run ( "shop.buy", std::string ( "{\"title\":\"" ) + tools [k] + "\"}" );
            FAILIF ( !r2.GetBool ( "ok", false ), "shop.buy %s: %s", tools [k], W ( r2 ).c_str () );
        }
        RiJson r3 = Run ( "connection.connect", "{\"ip\":\"" + s_ip + "\",\"hops\":0}" );
        FAILIF ( !r3.GetBool ( "ok", false ), "connect: %s", W ( r3 ).c_str () );
        s_phase = 1;
        return 500;
    }
    case 1: {
        Ease ( Target () );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"File_Copier\",\"login\":true}" ) ) != "wrong_tool", "File_Copier on a login not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Password_Breaker\",\"login\":true,\"user\":\"nosuchuserhere\"}" ) ) != "unknown_user", "an unknown user not refused" );
        // As under the Godot front end: no task manager on screen, so a new task gets no window.
        SvbRemoveInterface ();
        FAILIF ( SvbIsInterfaceVisible (), "the task manager is still on screen" );
        s_cursor = RiEventLastSeq ();
        RiJson r = Run ( "tool.run", std::string ( "{\"title\":\"Dictionary_Hacker\",\"login\":true,\"user\":\"" ) + USER + "\"}" );
        FAILIF ( !r.GetBool ( "ok", false ) || r.Get ( "result" )->GetString ( "user", "" ) != USER, "tool.run Dictionary_Hacker: %s", W ( r ).c_str () );
        s_pid = r.Get ( "result" )->GetInt ( "pid", -1 );
        s_wait = 0;
        s_phase = 2;
        return 500;
    }
    case 2: case 4: {
        Ease ( Target () );
        RiJson ended;
        if ( !Ended ( ended ) ) {
            FAILIF ( ++s_wait > 240, "no tool.ended after 2 minutes" );
            return 500;
        }
        bool dict = s_phase == 2;
        const std::string &want = dict ? s_dictWord : s_adminPassword;
        const char *user = dict ? USER : RECORDBANK_ADMIN;
        FAILIF ( !ended.GetBool ( "cracked", false ) || ended.GetString ( "password", "" ) != want || ended.GetString ( "user", "" ) != user
                 || ended.GetString ( "ip", "" ) != s_ip, "%s tool.ended: %s", dict ? "Dictionary_Hacker" : "Password_Breaker", W ( ended ).c_str () );
        char code [256];
        Computer::GenerateAccessCode ( user, want.c_str (), code, sizeof ( code ) );
        FAILIF ( !HasCode ( p, code ), "the agent was not given the code %s", code );
        if ( dict ) {
            // Password_Breaker on admin: the name box left empty becomes admin.
            Button *name = EclGetButton ( (char *) "useridscreen_name" );
            FAILIF ( !name, "the user ID screen is gone" );
            name->SetCaption ( "" );
            s_cursor = RiEventLastSeq ();
            RiJson r = Run ( "tool.run", "{\"title\":\"Password_Breaker\",\"login\":true}" );
            FAILIF ( !r.GetBool ( "ok", false ) || r.Get ( "result" )->GetString ( "user", "" ) != RECORDBANK_ADMIN, "tool.run Password_Breaker: %s", W ( r ).c_str () );
            s_pid = r.Get ( "result" )->GetInt ( "pid", -1 );
            s_wait = 0;
            s_phase = 4;
            return 500;
        }
        SvbCreateInterface ( 335, 15 );                     // the HUD's task manager back, as the harness had it
        RiJson login = Run ( "remote.login", "{\"user\":\"admin\",\"password\":\"" + ended.GetString ( "password", "" ) + "\"}" );
        FAILIF ( !login.GetBool ( "ok", false ), "login with the cracked password: %s", W ( login ).c_str () );
        s_phase = 5;
        return 500;
    }
    case 5: {
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Password_Breaker\",\"login\":true}" ) ) != "wrong_screen", "login crack past the login not refused" );
        Run ( "remote.back" );
        RiSmokeLog ( "cmdcrack: %s cracked by Dictionary_Hacker (%s) and Password_Breaker (admin), logged in on %s",
                     USER, s_dictWord.c_str (), s_ip.c_str () );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdcrack", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
