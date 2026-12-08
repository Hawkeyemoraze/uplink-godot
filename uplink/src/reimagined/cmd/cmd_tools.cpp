// ReImagined: the file and log tools as commands (docs/reimagined/COMMANDS.md).
//   tool.run, tool.deliver, tools.list; event tool.ended
//   - smoke mode "cmdtools" (file and log tools), "cmdcrack" (password crackers on a login screen)
//
// Files and logs on a remote computer only change through the gateway's tools, over game time:
// File_Copier downloads, then waits for a memory slot; File_Deleter and Log_Deleter work on
// their target until done. tool.run starts the tool through the task manager and aims it the
// way clicking the row does (the screen's own click handler: firewall and proxy refusals, the
// "Accessed file" log), scrolling the screen to the row first. tool.deliver is the click on a
// gateway memory slot that a finished download waits for.
//
// tool.run {login:true} aims Password_Breaker or Dictionary_Hacker at the login screen's code box
// the way clicking it does; the tool fills the box and gives the agent the access code when it
// is done, and tool.ended reports what it found.
//
// Nothing is kept between calls except the pids tool.run started (and, for the crackers, the
// code they are after), which the watcher only compares (never dereferences) to report tool.ended.

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/globals_defines.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/scrollbox.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/taskmanager/decypher.h"
#include "interface/taskmanager/dictionaryhacker.h"
#include "interface/taskmanager/filecopier.h"
#include "interface/taskmanager/filedeleter.h"
#include "interface/taskmanager/logdeleter.h"
#include "interface/taskmanager/passwordbreaker.h"
#include "interface/taskmanager/uplinktask.h"
#include "interface/taskmanager/voiceanalyser.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/bot/filerows.h"
#include "reimagined/cmd/agent_ops.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/saveext.h"
#include "reimagined/security/puzzlescreen_interface.h"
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

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// The tools keep their progress protected; read it, never write it.
struct CopierPeek : FileCopier
{
    static int Progress ( FileCopier *t ) { return t->*( &CopierPeek::progress ); }
    static int Needed   ( FileCopier *t ) { return t->*( &CopierPeek::numticksrequired ); }
};
struct DeleterPeek : FileDeleter
{
    static int Status   ( FileDeleter *t ) { return t->*( &DeleterPeek::status ); }
    static int Progress ( FileDeleter *t ) { return t->*( &DeleterPeek::progress ); }
    static int Needed   ( FileDeleter *t ) { return t->*( &DeleterPeek::numticksrequired ); }
};
struct LogDeleterPeek : LogDeleter
{
    static int Status   ( LogDeleter *t ) { return t->*( &LogDeleterPeek::status ); }
    static int Progress ( LogDeleter *t ) { return t->*( &LogDeleterPeek::progress ); }
    static int Needed   ( LogDeleter *t ) { return t->*( &LogDeleterPeek::numticksrequired ); }
};

struct BreakerPeek : PasswordBreaker
{
    static const char *Password ( PasswordBreaker *t ) { return t->*( &BreakerPeek::password ); }
    static const char *User     ( PasswordBreaker *t ) { return t->*( &BreakerPeek::username ); }
    static int Found  ( PasswordBreaker *t ) { return t->*( &BreakerPeek::currentchar ); }
    static int Length ( PasswordBreaker *t ) { return t->*( &BreakerPeek::length ); }
};
struct DictPeek : DictionaryHacker
{
    static const char *Password ( DictionaryHacker *t ) { return t->*( &DictPeek::password ); }
    static const char *User     ( DictionaryHacker *t ) { return t->*( &DictPeek::username ); }
    static int Status ( DictionaryHacker *t ) { return t->*( &DictPeek::status ); }
    static int Tried  ( DictionaryHacker *t ) { return t->*( &DictPeek::currentindex ); }
};

struct DecypherPeek : Decypher
{
    static int Status   ( Decypher *t ) { return t->*( &DecypherPeek::status ); }
    static int Progress ( Decypher *t ) { return t->*( &DecypherPeek::progress ); }
    static int Needed   ( Decypher *t ) { return t->*( &DecypherPeek::numticksrequired ); }
};
struct AnalyserPeek : VoiceAnalyser
{
    static int Status ( VoiceAnalyser *t ) { return t->*( &AnalyserPeek::STATUS ); }
    static const RiString &Person ( VoiceAnalyser *t ) { return t->*( &AnalyserPeek::personname ); }
};

// One task as JSON: pid, name, and for the file and log tools their state and progress.
RiJson TaskJson ( TaskWrapper *w )
{
    RiJson j = RiJson::Object ();
    std::string name = Str ( w->name );
    j.Set ( "pid", RiJson::Num ( w->pid ) ).Set ( "name", RiJson::Str ( name ) );
    const char *state = "";
    int progress = 0, needed = 0;
    if ( name == "File_Copier" ) {
        FileCopier *t = (FileCopier *) w->task;
        static const char *kStates [] = { "idle", "working", "waiting_for_target", "finished" };
        int s = t->GetState ();
        state = s >= 0 && s <= 3 ? kStates [s] : "unknown";
        progress = CopierPeek::Progress ( t ); needed = CopierPeek::Needed ( t );
    }
    else if ( name == "File_Deleter" ) {
        FileDeleter *t = (FileDeleter *) w->task;
        static const char *kStates [] = { "idle", "working", "finished" };
        int s = DeleterPeek::Status ( t );
        state = s >= 0 && s <= 2 ? kStates [s] : "unknown";
        progress = DeleterPeek::Progress ( t ); needed = DeleterPeek::Needed ( t );
    }
    else if ( name == "Log_Deleter" ) {
        LogDeleter *t = (LogDeleter *) w->task;
        static const char *kStates [] = { "idle", "working", "replacing", "finished" };
        int s = LogDeleterPeek::Status ( t );
        state = s >= 0 && s <= 3 ? kStates [s] : "unknown";
        progress = LogDeleterPeek::Progress ( t ); needed = LogDeleterPeek::Needed ( t );
    }
    else if ( name == "Password_Breaker" ) {
        PasswordBreaker *t = (PasswordBreaker *) w->task;
        needed = BreakerPeek::Length ( t ); progress = BreakerPeek::Found ( t );         // letters found of the password's length
        state = needed <= 0 ? "idle" : progress >= needed ? "finished" : "working";
    }
    else if ( name == "Dictionary_Hacker" ) {
        DictionaryHacker *t = (DictionaryHacker *) w->task;
        static const char *kStates [] = { "idle", "working", "failed" };
        int s = DictPeek::Status ( t );
        state = s >= 0 && s <= 2 ? kStates [s] : "unknown";
        progress = DictPeek::Tried ( t ); needed = game->GetWorld ()->passwords.Size ();   // words tried of the dictionary
    }
    else if ( name == "Decypher" ) {
        Decypher *t = (Decypher *) w->task;
        static const char *kStates [] = { "idle", "working", "finished" };
        int s = DecypherPeek::Status ( t );
        state = s >= 0 && s <= 2 ? kStates [s] : "unknown";
        progress = DecypherPeek::Progress ( t ); needed = DecypherPeek::Needed ( t );
    }
    else if ( name == "Voice_Analyser" ) {
        // No progress: the steps run on the screen's own clock (waiting for a voice phone call, recording
        // until the caller hangs up, analysing, ready to play, playing).
        VoiceAnalyser *t = (VoiceAnalyser *) w->task;
        static const char *kStates [] = { "idle", "waiting", "recording", "analysing", "ready", "playing", "loading", "loading", "ready" };
        int s = AnalyserPeek::Status ( t );
        j.Set ( "state", RiJson::Str ( s >= 0 && s <= 8 ? kStates [s] : "unknown" ) ).Set ( "voice", RiJson::Str ( AnalyserPeek::Person ( t ).str () ) );
    }
    if ( *state ) {
        j.Set ( "state", RiJson::Str ( state ) ).Set ( "progress", RiJson::Num ( progress ) ).Set ( "needed", RiJson::Num ( needed ) );
        j.Set ( "percent", RiJson::Num ( needed > 0 ? ( progress >= needed ? 100 : progress * 100 / needed ) : 0 ) );
    }
    return j;
}

// ---- tools.list ----

bool Cmd_ToolsList ( const RiJson &, RiCmdReply &reply )
{
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < SvbNumTasks (); ++i ) {
        TaskWrapper *w = SvbGetTaskWrapperAtIndex ( i );
        if ( w && w->task ) list.Push ( TaskJson ( w ) );
    }
    reply.result.Set ( "tasks", list );
    return true;
}
RI_REGISTER_COMMAND ( "tools.list", Cmd_ToolsList, "", RI_CMD_NEEDS_GAME,
                      "Running programs: pid, name; File_Copier / File_Deleter / Log_Deleter add state, progress, percent" );

// ---- tool.run ----

// The scroll box keeps its change callback protected; read it the way a derived class may.
struct ScrollPeek : ScrollBox {
    typedef void ( *Callback ) ( const char *, int );
    static Callback Of ( ScrollBox *b ) { return b ? b->*( &ScrollPeek::callback ) : NULL; }
};

// Scrolls a remote list so 'first' is its top row through the scroll box's own callback, and
// returns the button for 'target' (the file server counts rows down from the top, the log
// screen counts logs down from its newest).
bool AimButton ( bool files, int target, int last, std::string &button )
{
    const char *scroll = files ? "fileserverscreen_scroll" : "logscreen_scroll";
    const char *prefix = files ? "fileserverscreen_file" : "logscreen_log";
    ScrollBox *box = ScrollBox::GetScrollBox ( (char *) scroll );
    int n;
    if ( box ) {
        int value = files ? target : last - target;      // the row (files) / logs from the newest (logs) at the top
        box->SetCurrentIndex ( value );
        ScrollPeek::Callback cb = ScrollPeek::Of ( box );
        if ( cb ) cb ( box->name.c_str (), value );
        n = 0;
    }
    else n = files ? target : last - target;              // everything fits: files from row 0, logs from the newest
    char name [64];
    snprintf ( name, sizeof ( name ), "%s %d", prefix, n );
    button = name;
    return EclGetButton ( name ) != NULL;
}

int LastLog ( LogBank *bank )
{
    for ( int i = bank->logs.Size () - 1; i >= 0; --i ) if ( bank->logs.ValidIndex ( i ) ) return i;
    return -1;
}

std::vector<int> s_started;     // pids from tool.run, to report tool.ended
void Watch ();

// A cracker aimed by tool.run {login:true}: what it is after, to tell on tool.ended whether it
// got there. It succeeded when the agent now holds the access code it gives on success.
struct Crack
{
    int pid;
    std::string ip, user, password, code;
    bool knownBefore, closed;
};
std::vector<Crack> s_cracks;

// The agent can hold several codes for one computer (one per user), so look through all of them.
bool HasCode ( Player *p, const std::string &ip, const std::string &code )
{
    if ( !p ) return false;
    DArray <char *> *ips = p->codes.ConvertIndexToDArray ();
    DArray <char *> *codes = p->codes.ConvertToDArray ();
    bool found = false;
    for ( int i = 0; ips && codes && i < ips->Size () && !found; ++i )
        if ( ips->ValidIndex ( i ) && codes->ValidIndex ( i ) && ips->GetData ( i ) && codes->GetData ( i ) )
            found = ip == ips->GetData ( i ) && code == codes->GetData ( i );
    delete ips;
    delete codes;
    return found;
}

bool RunCracker ( const RiJson &args, RiCmdReply &reply, Player *p, Computer *comp, RemoteInterfaceScreen *ui, const std::string &title )
{
    if ( title != "Password_Breaker" && title != "Dictionary_Hacker" ) return reply.Fail ( "wrong_tool", "login takes Password_Breaker or Dictionary_Hacker" );
    int screen = ui->ScreenID ();
    if ( screen != SCREEN_USERIDSCREEN && screen != SCREEN_PASSWORDSCREEN ) return reply.Fail ( "wrong_screen", "open a login (user ID or password) screen first" );
    const char *box = screen == SCREEN_USERIDSCREEN ? "useridscreen_code" : "passwordscreen_password";
    if ( !EclGetButton ( (char *) box ) ) return reply.Fail ( "not_ready", "the login screen is not drawn" );
    std::string user = args.GetString ( "user", "" );
    if ( !user.empty () ) {
        if ( screen != SCREEN_USERIDSCREEN ) return reply.Fail ( "bad_args", "this screen asks for a password only; leave user out" );
        Button *name = EclGetButton ( (char *) "useridscreen_name" );
        if ( !name ) return reply.Fail ( "not_ready", "the login screen is not drawn" );
        name->SetCaption ( user.c_str () );                     // what typing the name does
    }

    float ran = 0;
    int pid = -1;
    RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
    if ( rr == RI_RUN_NOT_OWNED )   return reply.Fail ( "not_owned", "you do not own " + title );
    if ( rr == RI_RUN_NOT_PROGRAM ) return reply.Fail ( "not_program", title + " is not a program" );
    if ( rr != RI_RUN_OK || pid < 0 ) return reply.Fail ( "refused", "the task manager did not start " + title );

    // The crackers size their window while aiming and only work while it is shown, but a task only
    // gets one when the task manager is on screen (the HUD's; not under the Godot front end).
    TaskWrapper *started = SvbGetTaskWrapper ( pid );
    if ( started && started->task && !started->task->IsInterfaceVisible () ) SvbShowTask ( pid );
    if ( !started || !started->task || !started->task->IsInterfaceVisible () ) {
        SvbRemoveTask ( pid );
        return reply.Fail ( "not_ready", title + " could not open its window" );
    }
    // The new task is the task manager's target program; clicking the code box aims it (an empty
    // user name becomes admin, an unknown one makes the tool close itself).
    Button *b = EclGetButton ( (char *) box );
    if ( b ) b->MouseUp ();
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w || !w->task ) return reply.Fail ( "unknown_user", "no such user on this computer" );
    const char *pw = title == "Password_Breaker" ? BreakerPeek::Password ( (PasswordBreaker *) w->task ) : DictPeek::Password ( (DictionaryHacker *) w->task );
    const char *un = title == "Password_Breaker" ? BreakerPeek::User ( (PasswordBreaker *) w->task ) : DictPeek::User ( (DictionaryHacker *) w->task );
    if ( !pw ) {
        SvbRemoveTask ( pid );
        return reply.Fail ( "not_ready", title + " could not aim at the code box" );
    }
    Crack c;
    c.pid = pid; c.ip = comp->ip.str (); c.user = Str ( un ); c.password = pw; c.closed = false;
    char code [256];
    if ( un ) Computer::GenerateAccessCode ( un, pw, code, sizeof ( code ) );
    else      Computer::GenerateAccessCode ( pw, code, sizeof ( code ) );
    c.code = code;
    c.knownBefore = HasCode ( p, c.ip, c.code );
    s_cracks.push_back ( c );
    s_started.push_back ( pid );
    reply.result = TaskJson ( w );
    reply.result.Set ( "version", RiJson::Num ( ran ) ).Set ( "target", RiJson::Str ( box ) );
    if ( un ) reply.result.Set ( "user", RiJson::Str ( un ) );
    return true;
}

// A tool aimed at a gateway memory slot (File_Deleter to free it, Decrypter and the like): the HUD's
// memory banks panel opens, scrolls to the slot and the slot is clicked, as the player does.
bool RunOnMemory ( const RiJson &args, RiCmdReply &reply, Player *p, const std::string &title )
{
    int slot = args.GetInt ( "memory", -1 );
    if ( slot < 0 || slot >= p->gateway.databank.GetSize () || !p->gateway.databank.GetData ( slot ) )
        return reply.Fail ( "no_file", "no file in that memory slot (see software.list slot)" );
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    if ( !li || !li->GetHUD () || !li->GetHUD ()->IsVisible () ) return reply.Fail ( "not_ready", "the HUD is not shown" );
    int before = li->InScreen ();
    // The panel this opens is closed again below: a save made with it open reopens it on load and the HUD
    // highlights its toolbar button a second time, which frees an image the button still uses.
    auto restore = [&] () { if ( before != SCREEN_MEMORY && li->InScreen () == SCREEN_MEMORY ) li->RunScreen ( before ); };
    if ( before != SCREEN_MEMORY ) li->RunScreen ( SCREEN_MEMORY );     // the HUD's memory button
    ScrollBox *box = ScrollBox::GetScrollBox ( (char *) "memory_scroll" );
    int offset = 0;
    if ( box ) {
        box->SetCurrentIndex ( slot );
        ScrollPeek::Callback cb = ScrollPeek::Of ( box );
        if ( cb ) cb ( box->name.c_str (), box->currentIndex );
        offset = box->currentIndex;
    }
    char name [64];
    snprintf ( name, sizeof ( name ), "memory_block %d", slot - offset );
    if ( !EclGetButton ( name ) ) { restore (); return reply.Fail ( "not_ready", "the memory slot is not on screen" ); }

    float ran = 0;
    int pid = -1;
    RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
    if ( rr != RI_RUN_OK || pid < 0 ) restore ();
    if ( rr == RI_RUN_NOT_OWNED )   return reply.Fail ( "not_owned", "you do not own " + title );
    if ( rr == RI_RUN_NOT_PROGRAM ) return reply.Fail ( "not_program", title + " is not a program" );
    if ( rr != RI_RUN_OK || pid < 0 ) return reply.Fail ( "refused", "the task manager did not start " + title );
    TaskWrapper *started = SvbGetTaskWrapper ( pid );
    if ( started && started->task && !started->task->IsInterfaceVisible () ) SvbShowTask ( pid );
    EclGetButton ( name )->MouseUp ();                          // MemoryBlockClick aims the new task
    restore ();
    s_started.push_back ( pid );
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w ) return reply.Fail ( "refused", title + " stopped at once" );
    reply.result = TaskJson ( w );
    reply.result.Set ( "version", RiJson::Num ( ran ) ).Set ( "target", RiJson::Num ( slot ) );
    return true;
}

// Started for the screen shown (screen:true): Decypher is aimed at the cypher screen by clicking the
// cypher, as the player does; Voice_Analyser needs no target: it records the next voice phone call it
// hears and plays it back with tool.play.
bool RunOnScreen ( const RiJson &args, RiCmdReply &reply, Player *p, const std::string &title )
{
    bool decypher = title == "Decypher", analyser = title == "Voice_Analyser";
    std::string control;                                        // the Security v2 puzzle button the cracker is aimed with
    SecurityPuzzleScreenInterface *si = SecurityPuzzleScreenInterface::Current ();
    if ( !decypher && !analyser ) {
        const RiSecSystemDef *def = si ? si->GetDef () : NULL;
        if ( !si || !def ) return reply.Fail ( "wrong_tool", "screen:true is for Decypher (cypher screen), Voice_Analyser and the Security v2 crackers (puzzle screen)" );
        if ( !def->AcceptsSoftware ( title.c_str () ) ) return reply.Fail ( "wrong_tool", title + " does not beat this system (see puzzle.view software)" );
        if ( !si->IsPlaying () ) return reply.Fail ( "not_ready", "the puzzle is not being played" );
        for ( int i = 0; i < EclGetNumButtons () && control.empty (); ++i ) {
            Button *b = EclGetButtonAtIndex ( i );
            if ( b && strncmp ( b->name, "ri_b2_", 6 ) == 0 && strchr ( b->name, ' ' ) ) control = b->name;
        }
        if ( control.empty () ) return reply.Fail ( "not_ready", "the puzzle has no controls on screen" );
    }
    if ( decypher ) {
        if ( !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
        RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
        if ( !ui || !ui->IsVisible () || ui->ScreenID () != SCREEN_CYPHERSCREEN ) return reply.Fail ( "wrong_screen", "open the cypher screen first (highsec.open)" );
        if ( !EclGetButton ( (char *) "cypherscreen_cypher" ) ) return reply.Fail ( "not_ready", "the cypher is not on screen" );
    }
    float ran = 0;
    int pid = -1;
    RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
    if ( rr == RI_RUN_NOT_OWNED )   return reply.Fail ( "not_owned", "you do not own " + title );
    if ( rr == RI_RUN_NOT_PROGRAM ) return reply.Fail ( "not_program", title + " is not a program" );
    if ( rr != RI_RUN_OK || pid < 0 ) return reply.Fail ( "refused", "the task manager did not start " + title );
    TaskWrapper *started = SvbGetTaskWrapper ( pid );
    if ( started && started->task && !started->task->IsInterfaceVisible () ) SvbShowTask ( pid );
    if ( decypher ) EclGetButton ( (char *) "cypherscreen_cypher" )->MouseUp ();     // ClickCypher aims the new task
    else if ( !control.empty () && EclGetButton ( (char *) control.c_str () ) )
        EclGetButton ( (char *) control.c_str () )->MouseUp ();   // OfferToTool hands the puzzle to the cracker
    s_started.push_back ( pid );
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w ) return reply.Fail ( "refused", title + " stopped at once" );
    reply.result = TaskJson ( w );
    reply.result.Set ( "version", RiJson::Num ( ran ) );
    return true;
}

bool Cmd_ToolRun ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    std::string title = args.GetString ( "title", "" );
    bool hasFile = args.Has ( "file" ), hasLog = args.Has ( "log" ), login = args.GetBool ( "login", false ), memory = args.Has ( "memory" );
    bool screen = args.GetBool ( "screen", false );
    if ( (int) hasFile + (int) hasLog + (int) login + (int) memory + (int) screen != 1 )
        return reply.Fail ( "bad_args", "give one of file (a remote.files row), log (a remote.logs index), login:true, memory (a gateway memory slot) or screen:true" );
    if ( memory ) return RunOnMemory ( args, reply, p, title );
    if ( screen ) return RunOnScreen ( args, reply, p, title );
    if ( !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    VLocation *vl = p->GetRemoteHost ();
    Computer *comp = vl ? vl->GetComputer () : NULL;
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    if ( !comp || !ui || !ui->IsVisible () ) return reply.Fail ( "not_ready", "no remote screen is shown" );
    if ( login ) return RunCracker ( args, reply, p, comp, ui, title );
    int target = hasFile ? args.GetInt ( "file", -1 ) : args.GetInt ( "log", -1 );
    int last = -1;

    if ( hasFile ) {
        if ( ui->ScreenID () != SCREEN_FILESERVERSCREEN ) return reply.Fail ( "wrong_screen", "open the file server screen first" );
        std::vector<RiFileRow> rows;
        RiFileRows ( &comp->databank, rows );
        if ( target < 0 || target >= (int) rows.size () || rows [target].free ) return reply.Fail ( "no_file", "no file in that row (see remote.files)" );
        if ( comp->security.IsRunning_Firewall () ) return reply.Fail ( "blocked", "denied access by the firewall" );
    }
    else {
        if ( ui->ScreenID () != SCREEN_LOGSCREEN ) return reply.Fail ( "wrong_screen", "open the log screen first" );
        LogScreen *ls = dynamic_cast<LogScreen *> ( ui->GetComputerScreen () );
        LogBank *bank = ls ? ls->GetTargetLogBank () : NULL;
        if ( !bank || target < 0 || target >= bank->logs.Size () ) return reply.Fail ( "no_log", "no log with that index (see remote.logs)" );
        if ( comp->security.IsRunning_Proxy () ) return reply.Fail ( "blocked", "denied access by the proxy server" );
        last = LastLog ( bank );
    }

    float ran = 0;
    int pid = -1;
    RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
    if ( rr == RI_RUN_NOT_OWNED )   return reply.Fail ( "not_owned", "you do not own " + title );
    if ( rr == RI_RUN_NOT_PROGRAM ) return reply.Fail ( "not_program", title + " is not a program" );
    if ( rr != RI_RUN_OK || pid < 0 ) return reply.Fail ( "refused", "the task manager did not start " + title );
    // The tools only work while their window is shown; without the HUD's task manager (the Godot
    // front end) a new task has none.
    TaskWrapper *started = SvbGetTaskWrapper ( pid );
    if ( started && started->task && !started->task->IsInterfaceVisible () ) SvbShowTask ( pid );

    std::string button;
    if ( !AimButton ( hasFile, target, last, button ) ) {
        SvbRemoveTask ( pid );
        return reply.Fail ( "not_ready", "the row is not on screen" );
    }
    // The new task is the task manager's target program; clicking the row aims it.
    Button *b = EclGetButton ( (char *) button.c_str () );
    if ( b ) b->MouseUp ();
    s_started.push_back ( pid );
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w ) return reply.Fail ( "refused", title + " stopped at once" );
    reply.result = TaskJson ( w );
    reply.result.Set ( "version", RiJson::Num ( ran ) ).Set ( "target", RiJson::Num ( target ) );
    return true;
}
RI_REGISTER_COMMAND ( "tool.run", Cmd_ToolRun, "title:string,version:number?,file:int?,log:int?,login:bool?,user:string?,memory:int?,screen:bool?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Start an owned tool and aim it: File_Copier/File_Deleter at a remote.files row, Log_Deleter at a remote.logs index, Password_Breaker/Dictionary_Hacker at the login screen (login:true, user = the name to crack, admin if empty), File_Deleter and the like at a gateway memory slot (memory), Decypher at the cypher screen, VDPIN_Breaker/Sequence_Analyser at a Security v2 puzzle, Voice_Analyser listening (screen:true)" );

// ---- tool.play ----

bool Cmd_ToolPlay ( const RiJson &args, RiCmdReply &reply )
{
    int pid = args.GetInt ( "pid", -1 );
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w || !w->task ) return reply.Fail ( "no_task", "no running program with that pid" );
    if ( Str ( w->name ) != "Voice_Analyser" ) return reply.Fail ( "wrong_tool", "only Voice_Analyser plays back" );
    if ( AnalyserPeek::Status ( (VoiceAnalyser *) w->task ) != VOICEANALYSER_STATUS_READY ) return reply.Fail ( "not_ready", "no voice recorded yet, or it is playing" );
    char name [64];
    snprintf ( name, sizeof ( name ), "analyser_play %d", pid );
    Button *b = EclGetButton ( name );
    if ( !b ) return reply.Fail ( "not_ready", "the analyser has no Play button" );
    b->MouseUp ();                                              // PlayClick: plays into a voice analysis screen shown
    reply.result = TaskJson ( w );
    return true;
}
RI_REGISTER_COMMAND ( "tool.play", Cmd_ToolPlay, "pid:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Voice_Analyser's Play: plays the recorded voice (into the voice analysis screen if one is shown)" );

// ---- tool.deliver ----

bool Cmd_ToolDeliver ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    int pid = args.GetInt ( "pid", -1 );
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w || !w->task ) return reply.Fail ( "no_task", "no running program with that pid" );
    if ( Str ( w->name ) != "File_Copier" ) return reply.Fail ( "wrong_tool", "only File_Copier delivers files" );
    FileCopier *t = (FileCopier *) w->task;
    if ( t->GetState () != FILECOPIER_WAITINGFORTARGET ) return reply.Fail ( "not_ready", "the download has not finished" );
    int slot = args.GetInt ( "slot", -1 );
    if ( slot < -1 || slot >= p->gateway.databank.GetSize () ) return reply.Fail ( "bad_slot", "no such memory slot" );
    char none [] = "";
    t->SetTarget ( &p->gateway.databank, none, slot );       // what clicking a gateway memory slot does
    if ( t->GetState () != FILECOPIER_FINISHED ) return reply.Fail ( "no_memory", "the file does not fit there" );
    reply.result = TaskJson ( w );
    return true;
}
RI_REGISTER_COMMAND ( "tool.deliver", Cmd_ToolDeliver, "pid:int,slot:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Put a finished File_Copier download into gateway memory (slot, or -1/omitted for the first place it fits)" );

// ---- tool.close ----

bool Cmd_ToolClose ( const RiJson &args, RiCmdReply &reply )
{
    int pid = args.GetInt ( "pid", -1 );
    if ( !SvbGetTaskWrapper ( pid ) ) return reply.Fail ( "no_task", "no running program with that pid" );
    for ( size_t i = 0; i < s_cracks.size (); ++i ) if ( s_cracks [i].pid == pid ) s_cracks [i].closed = true;
    SvbRemoveTask ( pid );                                       // what the program's own close button does
    Watch ();
    reply.result.Set ( "pid", RiJson::Num ( pid ) ).Set ( "closed", RiJson::Bool ( SvbGetTaskWrapper ( pid ) == NULL ) );
    return true;
}
RI_REGISTER_COMMAND ( "tool.close", Cmd_ToolClose, "pid:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Close a running program (tool.ended follows for one started by tool.run)" );

// ---- the watcher: tool.ended ----

void Watch ()
{
    for ( size_t i = 0; i < s_started.size (); ) {
        if ( SvbGetTaskWrapper ( s_started [i] ) ) { ++i; continue; }
        RiJson data = RiJson::Object ().Set ( "pid", RiJson::Num ( s_started [i] ) );
        for ( size_t k = 0; k < s_cracks.size (); ++k ) {
            if ( s_cracks [k].pid != s_started [i] ) continue;
            const Crack &c = s_cracks [k];
            // Done when the agent holds the code the tool gives on success, and it was not already
            // known before or the tool was not closed early.
            bool cracked = !c.closed && HasCode ( ThePlayer (), c.ip, c.code ) && ( !c.knownBefore || EclGetButton ( (char *) "useridscreen_code" ) || EclGetButton ( (char *) "passwordscreen_password" ) );
            data.Set ( "login", RiJson::Bool ( true ) ).Set ( "ip", RiJson::Str ( c.ip ) ).Set ( "cracked", RiJson::Bool ( cracked ) );
            if ( !c.user.empty () ) data.Set ( "user", RiJson::Str ( c.user ) );
            if ( cracked ) data.Set ( "password", RiJson::Str ( c.password ) );
            s_cracks.erase ( s_cracks.begin () + k );
            break;
        }
        RiEventEmit ( "tool.ended", data );
        s_started.erase ( s_started.begin () + i );
    }
}
void Watch_Tick () { Watch (); }
RI_REGISTER_TICK ( Watch_Tick );
void Watch_Reset () { s_started.clear (); s_cracks.clear (); }
struct Install { Install () { RiEventAddPollHook ( Watch ); RiAddGameResetListener ( Watch_Reset ); } } s_install;

// ---- smoke mode "cmdtools" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = "phase " + std::to_string ( s_phase ) + ": " + b_; return -1; } } while (0)

RiJson Run ( const char *name, const std::string &argsJson = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( argsJson, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }

// Menu options leading from the menu after the login to a file server and to a log screen.
struct Paths { std::string ip; std::vector<int> toFiles, toLogs; };

bool FindPath ( Computer *c, int from, int want, std::vector<int> &path, int depth )
{
    if ( depth > 4 ) return false;
    MenuScreen *ms = dynamic_cast<MenuScreen *> ( c->GetComputerScreen ( from ) );
    if ( !ms ) return false;
    for ( int o = 0; o < ms->NumOptions (); ++o ) {
        int next = ms->GetNextPage ( o );
        ComputerScreen *cs = c->GetComputerScreen ( next );
        if ( !cs || next == from ) continue;
        bool hit = want == SCREEN_LOGSCREEN ? dynamic_cast<LogScreen *> ( cs ) != NULL
                                            : ( dynamic_cast<GenericScreen *> ( cs ) && ( (GenericScreen *) cs )->SCREEN_TYPE == SCREEN_FILESERVERSCREEN );
        path.push_back ( o );
        if ( hit || FindPath ( c, next, want, path, depth + 1 ) ) return true;
        path.pop_back ();
    }
    return false;
}

Paths s_paths;
int s_phase = 0;
std::string s_pass = "ri-smoke-pw";

// The known admin password the smoke logs in with. A computer with a disabled security system changes
// its codes and re-arms on its next update (Computer::Update), so both are forced again right before each login.
bool ForceAccess ( Computer *c )
{
    Record *admin = c ? c->recordbank.GetRecordFromName ( (char *) RECORDBANK_ADMIN ) : NULL;
    if ( !admin ) return false;
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    admin->ChangeField ( (char *) RECORDBANK_PASSWORD, (char *) s_pass.c_str () );
    return true;
}
int s_copier = -1, s_deleter = -1, s_logDeleter = -1, s_logIndex = -1, s_wait = 0;
long long s_cursor = 0;

Computer *TargetComputer ()
{
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) s_paths.ip.c_str () );
    return vl ? vl->GetComputer () : NULL;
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
        if ( !uid || uid->nextpage < 0 ) continue;
        Paths t;
        if ( !FindPath ( c, uid->nextpage, SCREEN_FILESERVERSCREEN, t.toFiles, 0 ) ) continue;
        if ( !FindPath ( c, uid->nextpage, SCREEN_LOGSCREEN, t.toLogs, 0 ) ) continue;
        // Security v2 may put a puzzle between the login and the menu when the agent first connects:
        // place it now and keep only a computer whose login still leads straight to the menu.
        RiSecurityV2Install ( c, false );
        if ( !dynamic_cast<MenuScreen *> ( c->GetComputerScreen ( uid->nextpage ) ) ) continue;
        t.ip = c->ip;
        s_paths = t;
        found = true;
    }
    delete all;
    return found;
}

int RowOf ( Computer *c, const char *title )
{
    std::vector<RiFileRow> rows;
    RiFileRows ( &c->databank, rows );
    for ( size_t i = 0; i < rows.size (); ++i ) if ( !rows [i].free && rows [i].title == title ) return (int) i;
    return -1;
}

std::string TaskState ( int pid )
{
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    return w ? TaskJson ( w ).GetString ( "state", "" ) : std::string ( "gone" );
}

bool Walk ( const std::vector<int> &path, std::string &error )
{
    for ( size_t i = 0; i < path.size (); ++i ) {
        char buf [48];
        snprintf ( buf, sizeof ( buf ), "{\"option\":%d}", path [i] );
        RiJson r = Run ( "remote.menu", buf );
        if ( !r.GetBool ( "ok", false ) ) { error = "remote.menu: " + W ( r ); return false; }
    }
    return true;
}



int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    char buf [256];

    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"File_Copier\",\"file\":0}" ) ) != "not_connected", "tool.run when idle not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"File_Copier\"}" ) ) != "bad_args", "tool.run without a target not refused" );
        FAILIF ( Code ( Run ( "tool.deliver", "{\"pid\":-5}" ) ) != "no_task", "tool.deliver with no task not refused" );
        FAILIF ( !FindTarget ( p ), "no computer with a user ID screen, a file server and a log screen" );
        Computer *c = TargetComputer ();
        // force what the test needs: known, running, no trace, two files (ForceAccess: security off, known admin password)
        c->isrunning = true;
        c->SetTraceSpeed ( -1 );
        p->GiveLink ( c->ip );
        FAILIF ( !ForceAccess ( c ), "%s has no admin record", c->name.c_str () );
        const char *titles [2] = { "ri-smoke-copy", "ri-smoke-delete" };
        for ( int k = 0; k < 2; ++k ) {
            if ( c->databank.GetData ( (char *) titles [k] ) ) continue;
            Data *d = new Data ();
            d->SetTitle ( (char *) titles [k] );
            d->SetDetails ( DATATYPE_DATA, 1 );
            int at = c->databank.FindValidPlacement ( d );
            if ( at < 0 ) { c->databank.SetSize ( c->databank.GetSize () + 4 ); at = c->databank.FindValidPlacement ( d ); }
            c->databank.PutData ( d, at );
        }
        char why [] = "Smoke test: tools";
        p->ChangeBalance ( 100000, why );
        const char *tools [3] = { "File_Copier", "File_Deleter", "Log_Deleter" };
        for ( int k = 0; k < 3; ++k ) {
            if ( p->gateway.databank.GetData ( (char *) tools [k] ) ) continue;
            snprintf ( buf, sizeof ( buf ), "{\"title\":\"%s\"}", tools [k] );
            RiJson r = Run ( "shop.buy", buf );
            FAILIF ( !r.GetBool ( "ok", false ), "shop.buy %s: %s", tools [k], W ( r ).c_str () );
        }
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_paths.ip + "\",\"hops\":0}" );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        SvbRemoveInterface ();                  // as under the Godot front end: no task manager on screen
        s_cursor = RiEventLastSeq ();
        s_phase = 1;
        return 500;
    }
    case 1: case 5: {
        FAILIF ( !ForceAccess ( TargetComputer () ), "admin record gone" );
        RiJson r = Run ( "remote.login", "{\"user\":\"admin\",\"password\":\"" + s_pass + "\"}" );
        FAILIF ( !r.GetBool ( "ok", false ), "admin login: %s", W ( r ).c_str () );
        if ( s_phase == 1 ) {
            FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"File_Copier\",\"file\":0}" ) ) != "wrong_screen", "tool.run file off the file server not refused" );
            if ( !Walk ( s_paths.toFiles, error ) ) return -1;
            s_phase = 2;
        }
        else {
            if ( !Walk ( s_paths.toLogs, error ) ) return -1;
            s_phase = 6;
        }
        return 500;
    }
    case 2: {
        Computer *c = TargetComputer ();
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"File_Copier\",\"file\":999}" ) ) != "no_file", "row 999 not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Log_Deleter\",\"log\":0}" ) ) != "wrong_screen", "log on the file server not refused" );
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"No_Such_Tool\",\"file\":0}" ) ) != "not_owned", "an unowned tool not refused" );
        int row = RowOf ( c, "ri-smoke-copy" );
        FAILIF ( row < 0, "ri-smoke-copy not on the file server" );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"File_Copier\",\"file\":%d}", row );
        RiJson r = Run ( "tool.run", buf );
        FAILIF ( !r.GetBool ( "ok", false ), "tool.run File_Copier: %s", W ( r ).c_str () );
        s_copier = r.Get ( "result" )->GetInt ( "pid", -1 );
        // the screen's own click handler logged the access
        s_logIndex = -1;
        for ( int i = 0; i < c->logbank.logs.Size (); ++i )
            if ( c->logbank.logs.ValidIndex ( i ) && c->logbank.logs.GetData ( i )->data1 && strstr ( c->logbank.logs.GetData ( i )->data1, "ri-smoke-copy" ) ) s_logIndex = i;
        FAILIF ( s_logIndex < 0, "aiming at the file left no access log" );
        snprintf ( buf, sizeof ( buf ), "{\"pid\":%d}", s_copier );
        FAILIF ( Code ( Run ( "tool.deliver", buf ) ) != "not_ready", "tool.deliver before the download finished not refused" );
        s_wait = 0;
        s_phase = 3;
        return 250;
    }
    case 3: {
        std::string st = TaskState ( s_copier );
        if ( st != "waiting_for_target" ) {
            FAILIF ( ++s_wait > 240 || st == "gone", "File_Copier never finished downloading (state %s)", st.c_str () );
            return 250;
        }
        snprintf ( buf, sizeof ( buf ), "{\"pid\":%d}", s_copier );
        RiJson r = Run ( "tool.deliver", buf );
        FAILIF ( !r.GetBool ( "ok", false ), "tool.deliver: %s", W ( r ).c_str () );
        FAILIF ( !p->gateway.databank.GetData ( (char *) "ri-smoke-copy" ), "the copy is not in gateway memory" );
        int row = RowOf ( TargetComputer (), "ri-smoke-delete" );
        FAILIF ( row < 0, "ri-smoke-delete not on the file server" );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"File_Deleter\",\"file\":%d}", row );
        RiJson d = Run ( "tool.run", buf );
        FAILIF ( !d.GetBool ( "ok", false ), "tool.run File_Deleter: %s", W ( d ).c_str () );
        s_deleter = d.Get ( "result" )->GetInt ( "pid", -1 );
        RiJson list = Run ( "tools.list" );
        FAILIF ( W ( list ).find ( "\"name\":\"File_Deleter\"" ) == std::string::npos, "tools.list misses File_Deleter: %s", W ( list ).c_str () );
        s_wait = 0;
        s_phase = 4;
        return 250;
    }
    case 4: {
        if ( TargetComputer ()->databank.GetData ( (char *) "ri-smoke-delete" ) ) {
            FAILIF ( ++s_wait > 240, "File_Deleter never deleted the file (state %s)", TaskState ( s_deleter ).c_str () );
            return 250;
        }
        Run ( "connection.disconnect" );
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_paths.ip + "\",\"hops\":0}" );
        FAILIF ( !r.GetBool ( "ok", false ), "reconnect: %s", W ( r ).c_str () );
        s_phase = 5;
        return 500;
    }
    case 6: {
        FAILIF ( Code ( Run ( "tool.run", "{\"title\":\"Log_Deleter\",\"log\":99999}" ) ) != "no_log", "log 99999 not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"Log_Deleter\",\"log\":%d}", s_logIndex );
        RiJson r = Run ( "tool.run", buf );
        FAILIF ( !r.GetBool ( "ok", false ), "tool.run Log_Deleter: %s", W ( r ).c_str () );
        s_logDeleter = r.Get ( "result" )->GetInt ( "pid", -1 );
        s_wait = 0;
        s_phase = 7;
        return 250;
    }
    case 7: {
        LogBank &bank = TargetComputer ()->logbank;
        bool still = bank.logs.ValidIndex ( s_logIndex ) && bank.logs.GetData ( s_logIndex )->data1 &&
                     strstr ( bank.logs.GetData ( s_logIndex )->data1, "ri-smoke-copy" );
        if ( still ) {
            FAILIF ( ++s_wait > 240, "Log_Deleter never removed log %d (state %s)", s_logIndex, TaskState ( s_logDeleter ).c_str () );
            return 250;
        }
        Run ( "connection.disconnect" );
        s_phase = 8;
        return 500;
    }
    case 8: {
        // close the three tools; each one started by tool.run is reported once
        FAILIF ( Code ( Run ( "tool.close", "{\"pid\":-5}" ) ) != "no_task", "tool.close with no task not refused" );
        int pids [3] = { s_copier, s_deleter, s_logDeleter };
        for ( int k = 0; k < 3; ++k ) {
            if ( !SvbGetTaskWrapper ( pids [k] ) ) continue;            // a tool may close itself when done
            snprintf ( buf, sizeof ( buf ), "{\"pid\":%d}", pids [k] );
            RiJson r = Run ( "tool.close", buf );
            FAILIF ( !r.GetBool ( "ok", false ) || !r.Get ( "result" )->GetBool ( "closed", false ), "tool.close %d: %s", pids [k], W ( r ).c_str () );
        }
        RiJson ev = RiEventsSince ( s_cursor, 1024 );
        int ended = 0;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i )
            if ( ev.Get ( "events" )->items [i].GetString ( "type", "" ) == "tool.ended" ) ++ended;
        SvbCreateInterface ( 335, 15 );        // the HUD's task manager back, as the harness had it
        RiSmokeLog ( "cmdtools: %s, copied, deleted a file and log %d; %d tool.ended", TargetComputer ()->name.c_str (), s_logIndex, ended );
        FAILIF ( ended != 3, "%d tool.ended events, want 3", ended );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdtools", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
