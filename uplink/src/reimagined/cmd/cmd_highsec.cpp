// ReImagined: commands for the high-security gate and the screens behind it (docs/reimagined/COMMANDS.md).
//   highsec.systems, highsec.open, highsec.proceed   - the "Authorisation required" screen (SCREEN_HIGHSECURITYSCREEN)
//   voice.view, voice.access                         - voice print analysis (and the voice phone call it records)
//   cypher.view, cypher.proceed                      - the elliptic-curve cypher
//   puzzle.view, puzzle.press, puzzle.cancel, puzzle.proceed - Security v2 puzzle systems (B2)
//   - smoke mode "cmdhighsec"
//
// The tools that pass these screens run through tool.run {screen:true} (Decypher, Voice_Analyser) and
// tool.play (the Voice_Analyser's Play button); the Security v2 crackers (VDPIN_Breaker, Sequence_Analyser)
// the same way through tool.run {screen:true}, in cmd_tools.cpp. Every command clicks the screen's own
// buttons, so the game's rules (worst level of the systems, admin rights after a voice print or cypher,
// the trace a monitor starts) stay the game's. Nothing is kept between calls (BUG_PATTERNS.md).

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <algorithm>

#include "eclipse.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/cypherscreen_interface.h"
#include "interface/remoteinterface/voiceanalysisscreen_interface.h"
#include "interface/remoteinterface/voicephonescreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/cypherscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/security/puzzlescreen.h"
#include "reimagined/security/puzzlescreen_interface.h"
#include "reimagined/security/securityv2_ids.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};
struct VoicePeek : VoiceAnalysisScreenInterface
{
    static int Status ( VoiceAnalysisScreenInterface *v ) { return v->*( &VoicePeek::STATUS ); }
    static int Sample ( VoiceAnalysisScreenInterface *v, int i ) { return ( v->*( &VoicePeek::sample ) ) [i]; }
};
struct CypherPeek : CypherScreenInterface
{
    static char At ( CypherScreenInterface *c, int x, int y ) { return ( c->*( &CypherPeek::cypher ) ) [x][y]; }
};

// The screen shown on the connected computer when it is of 'type' (a SCREEN_* id), else a reply code.
RemoteInterfaceScreen *Shown ( int type, RiCmdReply &reply, const char *what )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) { reply.Fail ( "not_connected", "not connected to a computer" ); return NULL; }
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    if ( !ui || !ui->IsVisible () || ui->ScreenID () != type ) { reply.Fail ( "wrong_screen", std::string ( "no " ) + what + " screen is shown" ); return NULL; }
    return ui;
}

// Where the agent is now: the fields remote.screen and the other remote actions answer with.
void Where ( RiJson &out )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    RemoteInterface *ri = Remote ();
    VLocation *vl = p && p->IsConnected () ? p->GetRemoteHost () : NULL;
    Computer *comp = vl ? vl->GetComputer () : NULL;
    int index = ri ? ri->currentscreenindex : -1;
    ComputerScreen *cs = comp && index >= 0 ? comp->GetComputerScreen ( index ) : NULL;
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( ri );
    out.Set ( "screen", RiJson::Num ( index ) )
       .Set ( "type", RiJson::Num ( ui ? ui->ScreenID () : -1 ) )
       .Set ( "title", RiJson::Str ( cs ? Str ( cs->maintitle ) : std::string () ) )
       .Set ( "subtitle", RiJson::Str ( cs ? Str ( cs->subtitle ) : std::string () ) )
       .Set ( "security_level", RiJson::Num ( ri ? ri->security_level : 10 ) )
       .Set ( "security_name", RiJson::Str ( ri ? Str ( ri->security_name ) : std::string () ) )
       .Set ( "connected", RiJson::Bool ( p && p->IsConnected () ) );
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

// ---- highsec.* ----

HighSecurityScreen *Gate ( RiCmdReply &reply )
{
    RemoteInterfaceScreen *ui = Shown ( SCREEN_HIGHSECURITYSCREEN, reply, "high-security" );
    if ( !ui ) return NULL;
    HighSecurityScreen *hs = dynamic_cast<HighSecurityScreen *> ( ui->GetComputerScreen () );
    if ( !hs ) reply.Fail ( "not_ready", "the screen has no systems" );
    return hs;
}

// What a system's screen is, so a front end can say what passing it takes.
const char *SystemKind ( Computer *comp, int page )
{
    ComputerScreen *cs = comp && page >= 0 ? comp->GetComputerScreen ( page ) : NULL;
    if ( !cs ) return "unknown";
    if ( dynamic_cast<UserIDScreen *> ( cs ) ) return "userid";
    if ( dynamic_cast<PasswordScreen *> ( cs ) ) return "password";
    if ( dynamic_cast<CypherScreen *> ( cs ) ) return "cypher";
    if ( dynamic_cast<SecurityPuzzleScreen *> ( cs ) ) return "puzzle";
    GenericScreen *gs = dynamic_cast<GenericScreen *> ( cs );
    if ( gs && gs->SCREEN_TYPE == SCREEN_VOICEANALYSIS ) return "voice";
    return "other";
}

// A system counts as passed once its screen gave a security level below 10 (the screen's own rule).
void Systems ( HighSecurityScreen *hs, RiJson &out )
{
    RiJson list = RiJson::Array ();
    int passed = 0;
    for ( int i = 0; i < hs->systems.Size (); ++i ) {
        MenuScreenOption *mso = hs->systems.GetData ( i );
        if ( !mso ) continue;
        bool ok = mso->security < 10;
        if ( ok ) ++passed;
        list.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "name", RiJson::Str ( mso->caption ) )
                                     .Set ( "passed", RiJson::Bool ( ok ) ).Set ( "level", RiJson::Num ( mso->security ) )
                                     .Set ( "kind", RiJson::Str ( SystemKind ( hs->GetComputer (), mso->nextpage ) ) ) );
    }
    Computer *comp = hs->GetComputer ();
    out.Set ( "computer", RiJson::Str ( comp ? comp->name.str () : std::string () ) )
       .Set ( "systems", list ).Set ( "passed", RiJson::Num ( passed ) )
       .Set ( "all_passed", RiJson::Bool ( passed == hs->systems.Size () ) );
}

bool Cmd_Systems ( const RiJson &, RiCmdReply &reply )
{
    HighSecurityScreen *hs = Gate ( reply );
    if ( !hs ) return false;
    Systems ( hs, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "highsec.systems", Cmd_Systems, "", RI_CMD_NEEDS_GAME,
                      "The high-security screen shown: computer, systems [{index, name, passed, level, kind}], passed, all_passed" );

bool Cmd_Open ( const RiJson &args, RiCmdReply &reply )
{
    HighSecurityScreen *hs = Gate ( reply );
    if ( !hs ) return false;
    int index = args.GetInt ( "index", -1 );
    MenuScreenOption *mso = index >= 0 && index < hs->systems.Size () ? hs->systems.GetData ( index ) : NULL;
    if ( !mso ) return reply.Fail ( "no_system", "no system with that index (see highsec.systems)" );
    Computer *comp = hs->GetComputer ();
    if ( mso->nextpage < 0 || !comp || !comp->GetComputerScreen ( mso->nextpage ) ) return reply.Fail ( "no_screen", "the system has no screen" );
    char name [64];
    snprintf ( name, sizeof ( name ), "highsecurity_systemtitle %d", index );
    if ( !Click ( name ) ) return reply.Fail ( "not_ready", "the system is not on screen" );
    Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "highsec.open", Cmd_Open, "index:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Open one system of the high-security screen, as clicking it does; passing it comes back here" );

bool Cmd_Proceed ( const RiJson &, RiCmdReply &reply )
{
    HighSecurityScreen *hs = Gate ( reply );
    if ( !hs ) return false;
    RiJson state = RiJson::Object ();
    Systems ( hs, state );
    if ( !state.GetBool ( "all_passed", false ) ) {
        std::string locked;
        const RiJson *list = state.Get ( "systems" );
        for ( size_t i = 0; list && i < list->items.size (); ++i )
            if ( !list->items [i].GetBool ( "passed", false ) ) locked += ( locked.empty () ? "" : ", " ) + list->items [i].GetString ( "name", "" );
        return reply.Fail ( "locked", "not passed yet: " + locked );
    }
    if ( hs->nextpage < 0 ) return reply.Fail ( "no_screen", "the screen leads nowhere" );
    if ( !Click ( "highsecurity_proceed" ) ) return reply.Fail ( "not_ready", "the screen has no Proceed button" );
    Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "highsec.proceed", Cmd_Proceed, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The high-security screen's Proceed once every system is passed: on to the computer, at the worst level the systems gave" );

// ---- voice.* ----

const char *VoiceStatus ( int s )
{
    switch ( s ) {
        case VOICEANALYSISSCREEN_LISTENING: return "listening";
        case VOICEANALYSISSCREEN_ANALYSING: return "analysing";
        case VOICEANALYSISSCREEN_PASSED:    return "passed";
        case VOICEANALYSISSCREEN_FAILED:    return "failed";
        default:                            return "none";
    }
}
const char *PhoneStatus ( int s )
{
    switch ( s ) {
        case VOICESTATUS_RINGING:   return "ringing";
        case VOICESTATUS_CONNECTED: return "connected";
        case VOICESTATUS_TALKING:   return "talking";
        case VOICESTATUS_HUNGUP:    return "hungup";
        default:                    return "none";
    }
}

bool Cmd_VoiceView ( const RiJson &, RiCmdReply &reply )
{
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    if ( ui && ui->IsVisible () && ui->ScreenID () == SCREEN_VOICEANALYSIS ) {
        VoiceAnalysisScreenInterface *va = (VoiceAnalysisScreenInterface *) ui;
        RiJson samples = RiJson::Array ();                      // the analysis graph the screen draws
        for ( int i = 0; i < VOICE_NUMSAMPLES; ++i ) samples.Push ( RiJson::Num ( VoicePeek::Sample ( va, i ) ) );
        reply.result.Set ( "screen", RiJson::Str ( "analysis" ) )
                    .Set ( "status", RiJson::Str ( VoiceStatus ( VoicePeek::Status ( va ) ) ) )
                    .Set ( "samples", samples );
        return true;
    }
    if ( ui && ui->IsVisible () && ui->ScreenID () == SCREEN_VOICEPHONE ) {
        Computer *comp = ui->GetComputerScreen () ? ui->GetComputerScreen ()->GetComputer () : NULL;
        reply.result.Set ( "screen", RiJson::Str ( "phone" ) )
                    .Set ( "status", RiJson::Str ( PhoneStatus ( ( (VoicePhoneScreenInterface *) ui )->STATUS ) ) )
                    .Set ( "person", RiJson::Str ( comp ? comp->companyname.str () : std::string () ) );
        return true;
    }
    return reply.Fail ( "wrong_screen", "no voice analysis or voice phone screen is shown" );
}
RI_REGISTER_COMMAND ( "voice.view", Cmd_VoiceView, "", RI_CMD_NEEDS_GAME,
                      "Voice print analysis screen: screen analysis, status none/listening/analysing/passed/failed, samples; voice phone call: screen phone, status ringing/connected/talking/hungup, person" );

bool Cmd_VoiceAccess ( const RiJson &, RiCmdReply &reply )
{
    RemoteInterfaceScreen *ui = Shown ( SCREEN_VOICEANALYSIS, reply, "voice analysis" );
    if ( !ui ) return false;
    int s = VoicePeek::Status ( (VoiceAnalysisScreenInterface *) ui );
    if ( s != VOICEANALYSISSCREEN_PASSED ) return reply.Fail ( "not_passed", std::string ( "the voice print is " ) + VoiceStatus ( s ) );
    if ( !Click ( "voicescreen_access" ) ) return reply.Fail ( "not_ready", "the screen has no access button" );
    Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "voice.access", Cmd_VoiceAccess, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The voice analysis screen's Access button once the voice print passed: back to the high-security screen" );

// ---- cypher.* ----

void CypherJson ( CypherScreenInterface *c, RiJson &out )
{
    int locked = c->NumLocked (), total = locked + c->NumUnLocked ();
    out.Set ( "locked", RiJson::Num ( locked ) ).Set ( "total", RiJson::Num ( total ) )
       .Set ( "percent", RiJson::Num ( total > 0 ? locked * 100 / total : 0 ) );
    RiJson rows = RiJson::Array (), locks = RiJson::Array ();   // the grid as the screen draws it, row by row
    for ( int y = 0; y < CYPHER_HEIGHT; ++y ) {
        std::string row, lock;
        for ( int x = 0; x < CYPHER_WIDTH; ++x ) {
            char ch = CypherPeek::At ( c, x, y );
            row += ( ch >= 32 && ch < 127 ) ? ch : '0';
            lock += c->IsLocked ( x, y ) ? '#' : '.';
        }
        rows.Push ( RiJson::Str ( row ) );
        locks.Push ( RiJson::Str ( lock ) );
    }
    out.Set ( "width", RiJson::Num ( CYPHER_WIDTH ) ).Set ( "height", RiJson::Num ( CYPHER_HEIGHT ) )
       .Set ( "rows", rows ).Set ( "locks", locks );
}

bool Cmd_CypherView ( const RiJson &, RiCmdReply &reply )
{
    RemoteInterfaceScreen *ui = Shown ( SCREEN_CYPHERSCREEN, reply, "cypher" );
    if ( !ui ) return false;
    CypherJson ( (CypherScreenInterface *) ui, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "cypher.view", Cmd_CypherView, "", RI_CMD_NEEDS_GAME,
                      "The cypher screen shown: locked, total, percent, width, height, rows, locks (Decypher locks it over time: tool.run {title:Decypher, screen:true})" );

bool Cmd_CypherProceed ( const RiJson &, RiCmdReply &reply )
{
    RemoteInterfaceScreen *ui = Shown ( SCREEN_CYPHERSCREEN, reply, "cypher" );
    if ( !ui ) return false;
    CypherScreenInterface *c = (CypherScreenInterface *) ui;
    if ( c->NumUnLocked () > 0 ) {
        RiJson state = RiJson::Object ();
        CypherJson ( c, state );
        char b [96];
        snprintf ( b, sizeof ( b ), "%d of %d locked", (int) state.GetInt ( "locked", 0 ), (int) state.GetInt ( "total", 0 ) );
        return reply.Fail ( "locked", b );
    }
    if ( !Click ( "cypherscreen_proceed" ) ) return reply.Fail ( "not_ready", "the screen has no Proceed button" );
    Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "cypher.proceed", Cmd_CypherProceed, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The cypher screen's Proceed once the whole cypher is locked: back to the high-security screen" );

// ---- puzzle.* (Security v2) ----

struct PuzzlePeek : SecurityPuzzleScreenInterface
{
    static int State ( SecurityPuzzleScreenInterface *s ) { return s->*( &PuzzlePeek::state ); }
    static int Playing () { return STATE_PLAYING; }
    static int Granted () { return STATE_GRANTED; }
    static int Offline () { return STATE_OFFLINE; }
};

SecurityPuzzleScreenInterface *Puzzle ( RiCmdReply &reply )
{
    RemoteInterfaceScreen *ui = Shown ( SCREEN_RI_SECURITYPUZZLE, reply, "security puzzle" );
    return ui ? (SecurityPuzzleScreenInterface *) ui : NULL;
}

// The puzzle's own buttons (cells, rows, choices): "ri_b2_<kind> <n>...", the names the kinds register.
void Controls ( std::vector<std::string> &out )
{
    for ( int i = 0; i < EclGetNumButtons (); ++i ) {
        Button *b = EclGetButtonAtIndex ( i );
        if ( !b || strncmp ( b->name, "ri_b2_", 6 ) != 0 || !strchr ( b->name, ' ' ) ) continue;
        out.push_back ( b->name );
    }
    std::sort ( out.begin (), out.end () );
}

void PuzzleJson ( SecurityPuzzleScreenInterface *si, RiJson &out )
{
    const RiSecSystemDef *def = si->GetDef ();
    RiPuzzle *pz = si->GetPuzzle ();
    int st = PuzzlePeek::State ( si );
    const char *state = st == PuzzlePeek::Playing () ? "playing" : st == PuzzlePeek::Granted () ? "granted" : st == PuzzlePeek::Offline () ? "offline" : "done";
    char line [256] = "";
    if ( pz ) pz->StatusLine ( line, sizeof ( line ) );
    RiJson controls = RiJson::Array (), software = RiJson::Array (), help = RiJson::Array ();
    std::vector<std::string> names;
    if ( st == PuzzlePeek::Playing () ) Controls ( names );
    for ( size_t i = 0; i < names.size (); ++i ) controls.Push ( RiJson::Str ( names [i] ) );
    for ( size_t i = 0; def && i < def->software.size (); ++i ) software.Push ( RiJson::Str ( def->software [i] ) );
    for ( size_t i = 0; def && i < def->help.size (); ++i ) help.Push ( RiJson::Str ( def->help [i] ) );
    SecurityPuzzleScreen *ps = si->GetComputerScreen ();
    out.Set ( "system", RiJson::Str ( def ? def->id : std::string () ) ).Set ( "name", RiJson::Str ( def ? def->name : std::string () ) )
       .Set ( "kind", RiJson::Str ( def ? def->kind : std::string () ) ).Set ( "difficulty", RiJson::Num ( ps ? ps->difficulty : 0 ) )
       .Set ( "state", RiJson::Str ( state ) ).Set ( "solved", RiJson::Bool ( pz && pz->Solved () ) )
       .Set ( "status", RiJson::Str ( line ) ).Set ( "controls", controls ).Set ( "software", software ).Set ( "help", help )
       .Set ( "can_cancel", RiJson::Bool ( EclGetButton ( (char *) "ri_b2_cancel" ) != NULL ) );
    RiJson board = RiJson::Object ();                           // the kind's cells / registers / choices, each with its control
    if ( pz && st == PuzzlePeek::Playing () ) pz->Board ( board );
    out.Set ( "board", board );
}

bool Cmd_PuzzleView ( const RiJson &, RiCmdReply &reply )
{
    SecurityPuzzleScreenInterface *si = Puzzle ( reply );
    if ( !si ) return false;
    PuzzleJson ( si, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "puzzle.view", Cmd_PuzzleView, "", RI_CMD_NEEDS_GAME,
                      "The Security v2 puzzle shown: system, name, kind, difficulty, state playing/granted/offline/done, solved, status (its status line), controls (its buttons), software (crackers that beat it), help, can_cancel, board (lightsout: size, cells [{control, x, y, lit}], moves, move_limit; progression: registers [{control, index, shown, solved, active, answer once solved}], choices [{control, index, value}], active, errors, max_errors)" );

bool Cmd_PuzzlePress ( const RiJson &args, RiCmdReply &reply )
{
    SecurityPuzzleScreenInterface *si = Puzzle ( reply );
    if ( !si ) return false;
    if ( !si->IsPlaying () ) return reply.Fail ( "not_playing", "the puzzle is not being played (see puzzle.view state)" );
    std::string name = args.GetString ( "control", "" );
    std::vector<std::string> names;
    Controls ( names );
    if ( std::find ( names.begin (), names.end (), name ) == names.end () ) return reply.Fail ( "no_control", "no such control (see puzzle.view controls)" );
    Click ( name.c_str () );                                    // the puzzle's own click: a move, or the cracker's target
    si = SecurityPuzzleScreenInterface::Current ();
    if ( si ) PuzzleJson ( si, reply.result );
    else Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "puzzle.press", Cmd_PuzzlePress, "control:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Click one of the puzzle's controls (a cell, row or choice), as the player does -> as puzzle.view" );

bool Cmd_PuzzleCancel ( const RiJson &, RiCmdReply &reply )
{
    if ( !Puzzle ( reply ) ) return false;
    if ( !Click ( "ri_b2_cancel" ) ) return reply.Fail ( "no_cancel", "this puzzle has no Cancel (it sits after a login)" );
    Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "puzzle.cancel", Cmd_PuzzleCancel, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Leave the puzzle without passing it, as its Cancel does: back to the high-security screen" );

bool Cmd_PuzzleProceed ( const RiJson &, RiCmdReply &reply )
{
    SecurityPuzzleScreenInterface *si = Puzzle ( reply );
    if ( !si ) return false;
    if ( PuzzlePeek::State ( si ) != PuzzlePeek::Offline () ) return reply.Fail ( "not_offline", "only a system that is not responding can be passed with Proceed" );
    if ( !Click ( "ri_b2_proceed" ) ) return reply.Fail ( "not_ready", "the screen has no Proceed button" );
    Where ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "puzzle.proceed", Cmd_PuzzleProceed, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Proceed on a security system that is not responding (state offline)" );

}   // namespace
