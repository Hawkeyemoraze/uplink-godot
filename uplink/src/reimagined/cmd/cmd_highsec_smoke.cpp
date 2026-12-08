// ReImagined: smoke mode "cmdhighsec" for the high-security commands (cmd_highsec.cpp, tool.run {screen:true},
// tool.play; docs/reimagined/COMMANDS.md).
// 1. Global Criminal Database (password + cypher): welcome -> gate, highsec.systems, the refusals,
//    highsec.open the login and log in as admin, highsec.open the cypher, Decypher on it (cypher made easy),
//    cypher.proceed, highsec.proceed onto the menu.
// 2. A central mainframe (password + voice print): Voice_Analyser listening, a call to the company
//    administrator's phone (voice.view on the call), back to the mainframe, highsec.open the voice print,
//    tool.play, voice.view until passed, voice.access, the login, highsec.proceed.
// Security is forced off and the task manager hidden (as under Godot); the test is the commands.

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"
#include "vanbakel.h"

#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/cypherscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/generator/worldgenerator.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/security/puzzlescreen.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/security/securityv2_ids.h"
#include "reimagined/world/phonerules.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = "phase " + std::to_string ( s_phase ) + ": " + b_; return -1; } } while (0)

int s_phase = 0, s_wait = 0, s_pid = -1, s_login = -1, s_other = -1;
std::string s_ip, s_phone, s_password, s_via;
std::vector<int> s_puzzles;
bool s_cancelled = false;

RiJson Run ( const char *name, const std::string &argsJson = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( argsJson, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
bool Ok ( const RiJson &r ) { return r.GetBool ( "ok", false ); }

Computer *Comp ( const std::string &ip )
{
    VLocation *vl = game->GetWorld ()->GetVLocation ( ip.c_str () );
    return vl ? vl->GetComputer () : NULL;
}

// No security, no trace; a disabled system re-arms on the computer's update, so this runs before each step.
void Ease ( Computer *c )
{
    if ( !c ) return;
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
    c->isrunning = true;
}

HighSecurityScreen *GateOf ( Computer *c, int *index )
{
    for ( int i = 0; i < c->screens.Size (); ++i ) {
        HighSecurityScreen *hs = c->screens.ValidIndex ( i ) ? dynamic_cast<HighSecurityScreen *> ( c->screens.GetData ( i ) ) : NULL;
        if ( hs ) { if ( index ) *index = i; return hs; }
    }
    return NULL;
}

// The gate's system whose screen is of 'type' (a SCREEN_* id; SCREEN_USERIDSCREEN for the login), or -1.
int SystemOf ( Computer *c, HighSecurityScreen *hs, int type )
{
    for ( int i = 0; i < hs->systems.Size (); ++i ) {
        MenuScreenOption *mso = hs->systems.GetData ( i );
        ComputerScreen *cs = mso ? c->GetComputerScreen ( mso->nextpage ) : NULL;
        if ( !cs ) continue;
        if ( type == SCREEN_USERIDSCREEN ? dynamic_cast<UserIDScreen *> ( cs ) != NULL
           : type == SCREEN_CYPHERSCREEN ? dynamic_cast<CypherScreen *> ( cs ) != NULL
           : dynamic_cast<GenericScreen *> ( cs ) && ( (GenericScreen *) cs )->SCREEN_TYPE == type ) return i;
    }
    return -1;
}

std::string AdminPassword ( Computer *c )
{
    Record *admin = c->recordbank.GetRecordFromName ( RECORDBANK_ADMIN );
    if ( !admin ) return "";
    admin->ChangeField ( (char *) RECORDBANK_SECURITY, "1" );
    return admin->GetField ( RECORDBANK_PASSWORD ) ? admin->GetField ( RECORDBANK_PASSWORD ) : "";
}

int ScreenType () { const RiJson r = Run ( "remote.screen" ); return Res ( r ).GetInt ( "type", -1 ); }

// A central mainframe guarded by a password and a voice print, and its administrator's phone.
bool FindMainframe ( std::string &why )
{
    DArray<Company *> *companies = game->GetWorld ()->companies.ConvertToDArray ();
    bool found = false;
    for ( int i = 0; companies && i < companies->Size () && !found; ++i ) {
        Company *co = companies->ValidIndex ( i ) ? companies->GetData ( i ) : NULL;
        if ( !co || co->administrator.empty () ) continue;
        char name [256];
        snprintf ( name, sizeof ( name ), "%s Central Mainframe", co->name.c_str () );
        Computer *c = game->GetWorld ()->GetComputer ( name );
        HighSecurityScreen *hs = c ? GateOf ( c, NULL ) : NULL;
        if ( !hs || SystemOf ( c, hs, SCREEN_VOICEANALYSIS ) < 0 || SystemOf ( c, hs, SCREEN_USERIDSCREEN ) < 0 ) continue;
        Person *admin = game->GetWorld ()->GetPerson ( co->administrator.c_str () );
        if ( !admin ) continue;
        if ( !RiPhoneOutcomeForStatus ( admin->GetStatus () ).answers ) admin->SetStatus ( PERSON_STATUS_NONE );   // the admin picks up
        Computer *phone = admin->phonenumber.empty () ? NULL : Comp ( admin->phonenumber.str () );
        if ( !phone ) continue;
        // A mainframe takes no outside connections: the last hop is one of the company's own computers.
        std::string via;
        DArray<VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
        for ( int k = 0; all && k < all->Size () && via.empty (); ++k ) {
            Computer *o = all->ValidIndex ( k ) && all->GetData ( k ) ? all->GetData ( k )->GetComputer () : NULL;
            if ( o && o != c && o->isexternallyopen && o->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && strcmp ( o->companyname, co->name ) == 0 ) via = o->ip.str ();
        }
        delete all;
        if ( via.empty () ) continue;
        RiSecurityV2Install ( c, false );                      // a Security v2 puzzle may join the gate: passed below
        s_ip = c->ip.str ();
        s_via = via;
        s_phone = phone->ip.str ();
        found = true;
    }
    delete companies;
    if ( !found ) why = "no central mainframe with a voice print whose administrator has a phone";
    return found;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = game->GetWorld ()->GetPlayer ();
    FAILIF ( !p || !RiCmdInSession (), "no agent" );

    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "highsec.systems" ) ) != "not_connected", "highsec.systems when idle not refused" );
        FAILIF ( Code ( Run ( "cypher.view" ) ) != "not_connected", "cypher.view when idle not refused" );
        FAILIF ( Code ( Run ( "tool.play", "{\"pid\":999999}" ) ) != "no_task", "tool.play of no task not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"File_Copier\",\"screen\":true}" ) ) != "wrong_tool", "File_Copier with screen:true not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Decypher\",\"screen\":true,\"file\":0}" ) ) != "bad_args", "screen and file together not refused" );
        char why [] = "Smoke test: high security";
        p->ChangeBalance ( 200000, why );
        const char *tools [2] = { "Decypher", "Voice_Analyser" };
        for ( int k = 0; k < 2; ++k ) {
            if ( p->gateway.databank.GetData ( (char *) tools [k] ) ) continue;
            RiJson r = Run ( "shop.buy", std::string ( "{\"title\":\"" ) + tools [k] + "\"}" );
            FAILIF ( !Ok ( r ), "shop.buy %s: %s", tools [k], W ( r ).c_str () );
        }
        Computer *c = game->GetWorld ()->GetComputer ( "Global Criminal Database" );
        FAILIF ( !c, "no Global Criminal Database" );
        RiSecurityV2Install ( c, false );
        s_ip = c->ip.str ();
        Ease ( c );
        HighSecurityScreen *hs = GateOf ( c, NULL );
        FAILIF ( !hs, "the criminal database has no high-security screen" );
        s_login = SystemOf ( c, hs, SCREEN_USERIDSCREEN );
        s_other = SystemOf ( c, hs, SCREEN_CYPHERSCREEN );
        FAILIF ( s_login < 0 || s_other < 0, "the criminal database gate has no login or no cypher system" );
        CypherScreen *cy = (CypherScreen *) c->GetComputerScreen ( hs->systems.GetData ( s_other )->nextpage );
        cy->difficulty = 1;                                    // a quick Decypher
        hs->ResetSecurity ();
        s_password = AdminPassword ( c );
        FAILIF ( s_password.empty (), "the criminal database admin has no password" );
        p->GiveLink ( c->ip );
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_ip + "\",\"hops\":0}" );
        FAILIF ( !Ok ( r ), "connect: %s", W ( r ).c_str () );
        s_phase = 1;
        return 500;
    }
    case 1: {                                                   // welcome -> gate, then the login
        Ease ( Comp ( s_ip ) );
        if ( ScreenType () != SCREEN_HIGHSECURITYSCREEN ) {
            FAILIF ( ++s_wait > 3, "no high-security screen after the welcome (type %d)", ScreenType () );
            RiJson b = Run ( "remote.back" );
            FAILIF ( !Ok ( b ), "remote.back from the welcome: %s", W ( b ).c_str () );
            return 500;
        }
        RiJson sys = Run ( "highsec.systems" );
        FAILIF ( !Ok ( sys ) || Res ( sys ).GetInt ( "passed", -1 ) != 0 || Res ( sys ).GetBool ( "all_passed", true ), "highsec.systems at first: %s", W ( sys ).c_str () );
        FAILIF ( Code ( Run ( "highsec.proceed" ) ) != "locked", "proceed with nothing passed not refused" );
        FAILIF ( Code ( Run ( "highsec.open", "{\"index\":99}" ) ) != "no_system", "an unknown system not refused" );
        FAILIF ( Code ( Run ( "cypher.view" ) ) != "wrong_screen", "cypher.view on the gate not refused" );
        RiJson o = Run ( "highsec.open", "{\"index\":" + std::to_string ( s_login ) + "}" );
        FAILIF ( !Ok ( o ) || Res ( o ).GetInt ( "type", -1 ) != SCREEN_USERIDSCREEN, "highsec.open login: %s", W ( o ).c_str () );
        s_phase = 2;
        return 500;
    }
    case 2: {
        Ease ( Comp ( s_ip ) );
        s_password = AdminPassword ( Comp ( s_ip ) );
        RiJson l = Run ( "remote.login", "{\"user\":\"admin\",\"password\":\"" + s_password + "\"}" );
        FAILIF ( !Ok ( l ) || Res ( l ).GetInt ( "type", -1 ) != SCREEN_HIGHSECURITYSCREEN, "login on the gate's login: %s", W ( l ).c_str () );
        s_phase = 3;
        return 500;
    }
    case 3: {
        Ease ( Comp ( s_ip ) );
        RiJson sys = Run ( "highsec.systems" );
        const RiJson *list = Res ( sys ).Get ( "systems" );
        FAILIF ( !list || (int) list->items.size () <= s_login || !list->items [s_login].GetBool ( "passed", false ) || Res ( sys ).GetBool ( "all_passed", true ),
                 "the login is not passed after logging in: %s", W ( sys ).c_str () );
        RiJson o = Run ( "highsec.open", "{\"index\":" + std::to_string ( s_other ) + "}" );
        FAILIF ( !Ok ( o ) || Res ( o ).GetInt ( "type", -1 ) != SCREEN_CYPHERSCREEN, "highsec.open cypher: %s", W ( o ).c_str () );
        s_phase = 4;
        return 500;
    }
    case 4: {
        Ease ( Comp ( s_ip ) );
        FAILIF ( Code ( Run ( "cypher.proceed" ) ) != "locked", "proceed on an open cypher not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Voice_Analyser\",\"screen\":true,\"version\":99}" ) ) != "not_owned", "an unowned version not refused" );
        SvbRemoveInterface ();                                  // as under the Godot front end
        RiJson r = Run ( "tool.run", "{\"title\":\"Decypher\",\"screen\":true}" );
        FAILIF ( !Ok ( r ) || Res ( r ).GetString ( "state", "" ) != "working", "tool.run Decypher: %s", W ( r ).c_str () );
        s_pid = Res ( r ).GetInt ( "pid", -1 );
        s_wait = 0;
        s_phase = 5;
        return 500;
    }
    case 5: {
        Ease ( Comp ( s_ip ) );
        RiJson v = Run ( "cypher.view" );
        FAILIF ( !Ok ( v ), "cypher.view: %s", W ( v ).c_str () );
        if ( Res ( v ).GetInt ( "locked", 0 ) < Res ( v ).GetInt ( "total", 1 ) ) { FAILIF ( ++s_wait > 240, "the cypher is not locked after 2 minutes: %s", W ( v ).c_str () ); return 500; }
        RiJson pr = Run ( "cypher.proceed" );
        FAILIF ( !Ok ( pr ) || Res ( pr ).GetInt ( "type", -1 ) != SCREEN_HIGHSECURITYSCREEN, "cypher.proceed: %s", W ( pr ).c_str () );
        s_phase = 6;
        return 500;
    }
    case 6: {
        Ease ( Comp ( s_ip ) );
        RiJson sys = Run ( "highsec.systems" );
        FAILIF ( !Res ( sys ).GetBool ( "all_passed", false ), "not all passed after the cypher: %s", W ( sys ).c_str () );
        RiJson pr = Run ( "highsec.proceed" );
        FAILIF ( !Ok ( pr ) || Res ( pr ).GetInt ( "type", -1 ) != SCREEN_MENUSCREEN || Res ( pr ).GetInt ( "security_level", 10 ) >= 10, "highsec.proceed: %s", W ( pr ).c_str () );
        RiSmokeLog ( "cmdhighsec: %s passed (login + Decypher), menu at level %d", Comp ( s_ip )->name.c_str (), (int) Res ( pr ).GetInt ( "security_level", 10 ) );
        if ( SvbGetTaskWrapper ( s_pid ) ) Run ( "tool.close", "{\"pid\":" + std::to_string ( s_pid ) + "}" );
        Run ( "connection.disconnect" );
        // Part 2: the voice print.
        std::string why;
        FAILIF ( !FindMainframe ( why ), "%s", why.c_str () );
        Computer *c = Comp ( s_ip );
        Ease ( c );
        HighSecurityScreen *hs = GateOf ( c, NULL );
        hs->ResetSecurity ();
        s_login = SystemOf ( c, hs, SCREEN_USERIDSCREEN );
        s_other = SystemOf ( c, hs, SCREEN_VOICEANALYSIS );
        s_puzzles.clear ();
        for ( int i = 0; i < hs->systems.Size (); ++i ) {
            SecurityPuzzleScreen *ps = dynamic_cast<SecurityPuzzleScreen *> ( c->GetComputerScreen ( hs->systems.GetData ( i )->nextpage ) );
            if ( ps ) { ps->difficulty = 1; s_puzzles.push_back ( i ); }
        }
        for ( const char *cracker : { "VDPIN_Breaker", "Sequence_Analyser" } ) {
            if ( p->gateway.databank.GetData ( (char *) cracker ) ) continue;
            RiJson b = Run ( "shop.buy", std::string ( "{\"title\":\"" ) + cracker + "\"}" );
            FAILIF ( !Ok ( b ), "shop.buy %s: %s", cracker, W ( b ).c_str () );
        }
        s_password = AdminPassword ( c );
        FAILIF ( s_password.empty (), "%s: admin has no password", c->name.c_str () );
        RiJson r = Run ( "tool.run", "{\"title\":\"Voice_Analyser\",\"screen\":true}" );
        FAILIF ( !Ok ( r ) || Res ( r ).GetString ( "state", "" ) != "waiting", "tool.run Voice_Analyser: %s", W ( r ).c_str () );
        s_pid = Res ( r ).GetInt ( "pid", -1 );
        FAILIF ( Code ( Run ( "tool.play", "{\"pid\":" + std::to_string ( s_pid ) + "}" ) ) != "not_ready", "play with nothing recorded not refused" );
        p->GiveLink ( s_phone.c_str () );
        RiJson cn = Run ( "connection.connect", "{\"ip\":\"" + s_phone + "\",\"hops\":0}" );
        FAILIF ( !Ok ( cn ), "call %s: %s", s_phone.c_str (), W ( cn ).c_str () );
        s_wait = 0;
        s_phase = 7;
        return 500;
    }
    case 7: {                                                   // the call: recorded once the analyser is ready
        RiJson t = Run ( "tools.list" );
        std::string state;
        const RiJson *tasks = Res ( t ).Get ( "tasks" );
        for ( size_t i = 0; tasks && i < tasks->items.size (); ++i ) if ( tasks->items [i].GetInt ( "pid", -1 ) == s_pid ) state = tasks->items [i].GetString ( "state", "" );
        RiJson v = Run ( "voice.view" );
        if ( s_wait == 2 ) FAILIF ( !Ok ( v ) || Res ( v ).GetString ( "screen", "" ) != "phone", "voice.view on the call: %s", W ( v ).c_str () );
        if ( state != "ready" ) { FAILIF ( ++s_wait > 120, "no voice recorded after 60 s (analyser %s, call %s)", state.c_str (), W ( v ).c_str () ); return 500; }
        Run ( "connection.disconnect" );
        Ease ( Comp ( s_ip ) );
        Ease ( Comp ( s_via ) );
        p->GiveLink ( s_ip.c_str () );
        p->GiveLink ( s_via.c_str () );
        std::string viaPw = AdminPassword ( Comp ( s_via ) );       // admin on the hop: the bounce rules let it relay
        if ( !viaPw.empty () ) {
            char code [256];
            Computer::GenerateAccessCode ( RECORDBANK_ADMIN, viaPw.c_str (), code, sizeof ( code ) );
            p->GiveCode ( s_via.c_str (), code );
        }
        RiJson cn = Run ( "connection.connect", "{\"ip\":\"" + s_ip + "\",\"route\":[\"" + s_via + "\"]}" );
        FAILIF ( !Ok ( cn ), "connect %s: %s", s_ip.c_str (), W ( cn ).c_str () );
        s_wait = 0;
        s_phase = 8;
        return 500;
    }
    case 8: {
        Ease ( Comp ( s_ip ) );
        Ease ( Comp ( s_via ) );
        if ( ScreenType () != SCREEN_HIGHSECURITYSCREEN ) {
            FAILIF ( ++s_wait > 3, "no high-security screen on the mainframe (type %d)", ScreenType () );
            Run ( "remote.back" );
            return 500;
        }
        RiJson o = Run ( "highsec.open", "{\"index\":" + std::to_string ( s_other ) + "}" );
        FAILIF ( !Ok ( o ) || Res ( o ).GetInt ( "type", -1 ) != SCREEN_VOICEANALYSIS, "highsec.open voice: %s", W ( o ).c_str () );
        FAILIF ( Code ( Run ( "voice.access" ) ) != "not_passed", "access before a voice print not refused" );
        RiJson pl = Run ( "tool.play", "{\"pid\":" + std::to_string ( s_pid ) + "}" );
        FAILIF ( !Ok ( pl ) || Res ( pl ).GetString ( "state", "" ) != "playing", "tool.play: %s", W ( pl ).c_str () );
        s_wait = 0;
        s_phase = 9;
        return 500;
    }
    case 9: {
        Ease ( Comp ( s_ip ) );
        RiJson v = Run ( "voice.view" );
        std::string st = Res ( v ).GetString ( "status", "" );
        if ( st != "passed" ) { FAILIF ( st == "failed" || ++s_wait > 60, "the voice print did not pass: %s", W ( v ).c_str () ); return 500; }
        RiJson a = Run ( "voice.access" );
        FAILIF ( !Ok ( a ) || Res ( a ).GetInt ( "type", -1 ) != SCREEN_HIGHSECURITYSCREEN, "voice.access: %s", W ( a ).c_str () );
        s_wait = 0;
        s_phase = 11;
        return 500;
    }
    case 11: {                                                  // Security v2 puzzles on the gate, one by one
        Ease ( Comp ( s_ip ) );
        int type = ScreenType ();
        if ( type == SCREEN_RI_SECURITYPUZZLE ) {               // a cracker at work: wait for it to hand back to the gate
            FAILIF ( ++s_wait > 240, "the puzzle is not passed after 2 minutes: %s", W ( Run ( "puzzle.view" ) ).c_str () );
            return 500;
        }
        FAILIF ( type != SCREEN_HIGHSECURITYSCREEN, "not on the gate between puzzles (type %d)", type );
        RiJson sys = Run ( "highsec.systems" );
        const RiJson *list = Res ( sys ).Get ( "systems" );
        int next = -1;
        for ( size_t k = 0; k < s_puzzles.size () && next < 0; ++k )
            if ( list && (int) list->items.size () > s_puzzles [k] && !list->items [s_puzzles [k]].GetBool ( "passed", false ) ) next = s_puzzles [k];
        if ( next < 0 ) {
            RiJson o = Run ( "highsec.open", "{\"index\":" + std::to_string ( s_login ) + "}" );
            FAILIF ( !Ok ( o ) || Res ( o ).GetInt ( "type", -1 ) != SCREEN_USERIDSCREEN, "highsec.open login: %s", W ( o ).c_str () );
            s_phase = 10;
            return 500;
        }
        RiJson o = Run ( "highsec.open", "{\"index\":" + std::to_string ( next ) + "}" );
        FAILIF ( !Ok ( o ) || Res ( o ).GetInt ( "type", -1 ) != SCREEN_RI_SECURITYPUZZLE, "highsec.open puzzle %d: %s", next, W ( o ).c_str () );
        RiJson v = Run ( "puzzle.view" );
        const RiJson *ctl = Res ( v ).Get ( "controls" );
        const RiJson *sw = Res ( v ).Get ( "software" );
        FAILIF ( !Ok ( v ) || Res ( v ).GetString ( "state", "" ) != "playing" || !ctl || ctl->items.empty () || !sw || sw->items.empty (), "puzzle.view: %s", W ( v ).c_str () );
        if ( !s_cancelled ) {                                   // the way back without passing, then in again
            s_cancelled = true;
            FAILIF ( Code ( Run ( "puzzle.press", "{\"control\":\"nope\"}" ) ) != "no_control", "an unknown control not refused" );
            FAILIF ( Code ( Run ( "puzzle.proceed" ) ) != "not_offline", "proceed on a working puzzle not refused" );
            FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Decypher\",\"screen\":true}" ) ) != "wrong_screen", "Decypher on a puzzle not refused" );
            RiJson pr = Run ( "puzzle.press", "{\"control\":\"" + ctl->items [0].string + "\"}" );
            FAILIF ( !Ok ( pr ), "puzzle.press %s: %s", ctl->items [0].string.c_str (), W ( pr ).c_str () );
            RiJson cn = Run ( "puzzle.cancel" );
            FAILIF ( !Ok ( cn ) || Res ( cn ).GetInt ( "type", -1 ) != SCREEN_HIGHSECURITYSCREEN, "puzzle.cancel: %s", W ( cn ).c_str () );
            return 500;
        }
        std::string cracker = sw->items [0].string;
        RiJson r = Run ( "tool.run", "{\"title\":\"" + cracker + "\",\"screen\":true}" );
        FAILIF ( !Ok ( r ), "tool.run %s on %s: %s", cracker.c_str (), Res ( v ).GetString ( "system", "" ).c_str (), W ( r ).c_str () );
        RiSmokeLog ( "cmdhighsec: %s cracking %s (%s)", cracker.c_str (), Res ( v ).GetString ( "system", "" ).c_str (), Res ( v ).GetString ( "kind", "" ).c_str () );
        s_wait = 0;
        return 500;
    }
    case 10: {
        Ease ( Comp ( s_ip ) );
        s_password = AdminPassword ( Comp ( s_ip ) );               // a computer changes its admin password now and then
        RiJson l = Run ( "remote.login", "{\"user\":\"admin\",\"password\":\"" + s_password + "\"}" );
        FAILIF ( !Ok ( l ) || Res ( l ).GetInt ( "type", -1 ) != SCREEN_HIGHSECURITYSCREEN, "login: %s", W ( l ).c_str () );
        RiJson pr = Run ( "highsec.proceed" );
        FAILIF ( !Ok ( pr ) || Res ( pr ).GetInt ( "type", -1 ) != SCREEN_MENUSCREEN, "highsec.proceed on the mainframe: %s", W ( pr ).c_str () );
        if ( SvbGetTaskWrapper ( s_pid ) ) Run ( "tool.close", "{\"pid\":" + std::to_string ( s_pid ) + "}" );
        Run ( "connection.disconnect" );
        SvbCreateInterface ( 335, 15 );                         // the HUD's task manager back
        RiSmokeLog ( "cmdhighsec: %s passed (voice print via %s + login)", Comp ( s_ip )->name.c_str (), s_phone.c_str () );
        return 0;
    }
    }
    return 0;
}


const RiSmokeMode kMode = { "cmdhighsec", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
