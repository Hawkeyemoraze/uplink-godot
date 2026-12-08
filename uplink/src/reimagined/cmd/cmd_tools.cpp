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

#include <algorithm>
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
#include "interface/taskmanager/decrypter.h"
#include "interface/taskmanager/decypher.h"
#include "interface/taskmanager/defrag.h"
#include "interface/taskmanager/dictionaryhacker.h"
#include "interface/taskmanager/filecopier.h"
#include "interface/taskmanager/filedeleter.h"
#include "interface/taskmanager/firewalldisable.h"
#include "interface/taskmanager/iplookup.h"
#include "interface/taskmanager/ipprobe.h"
#include "interface/taskmanager/logdeleter.h"
#include "interface/taskmanager/logmodifier.h"
#include "interface/taskmanager/logundeleter.h"
#include "interface/taskmanager/passwordbreaker.h"
#include "interface/taskmanager/proxydisable.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"
#include "interface/taskmanager/voiceanalyser.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/message.h"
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
#include "reimagined/taskmanager/dnslookup.h"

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

// The tools with a Go button keep their state protected too.
template <class T> struct DisablePeek : T          // Proxy_Disable, Firewall_Disable, Defrag: progress is the stage
{
    static int Stage  ( T *t ) { return t->*( &DisablePeek::progress ); }
    static int Done   ( T *t ) { return t->*( &DisablePeek::ticksdone ); }
    static int Needed ( T *t ) { return t->*( &DisablePeek::ticksrequired ); }
};
template <class T> struct WorkPeek : T             // Decrypter, Log_UnDeleter, Log_Modifier: status, progress of numticksrequired
{
    static int Status   ( T *t ) { return t->*( &WorkPeek::status ); }
    static int Progress ( T *t ) { return t->*( &WorkPeek::progress ); }
    static int Needed   ( T *t ) { return t->*( &WorkPeek::numticksrequired ); }
};
struct LookupPeek : IPLookup { static int Status ( IPLookup *t ) { return t->*( &LookupPeek::status ); } };
struct ProbePeek : IPProbe { static int Status ( IPProbe *t ) { return t->*( &ProbePeek::status ); } };

// What tool.go typed into a lookup tool, by pid, so its answer can be reported.
struct Lookup { int pid; std::string title, query; float version; };
std::vector<Lookup> s_lookups;
const Lookup *LookupOf ( int pid ) { for ( size_t i = 0; i < s_lookups.size (); ++i ) if ( s_lookups [i].pid == pid ) return &s_lookups [i]; return NULL; }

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
    else if ( name == "Proxy_Disable" || name == "Firewall_Disable" ) {
        static const char *kStates [] = { "idle", "analysing", "disabling", "failed", "finished" };
        int st = name == "Proxy_Disable" ? DisablePeek<ProxyDisable>::Stage ( (ProxyDisable *) w->task ) : DisablePeek<FirewallDisable>::Stage ( (FirewallDisable *) w->task );
        state = st >= 0 && st <= 4 ? kStates [st] : "unknown";
        if ( name == "Proxy_Disable" ) { progress = DisablePeek<ProxyDisable>::Done ( (ProxyDisable *) w->task ); needed = DisablePeek<ProxyDisable>::Needed ( (ProxyDisable *) w->task ); }
        else { progress = DisablePeek<FirewallDisable>::Done ( (FirewallDisable *) w->task ); needed = DisablePeek<FirewallDisable>::Needed ( (FirewallDisable *) w->task ); }
        if ( st == 0 ) progress = needed = 0;
    }
    else if ( name == "Defrag" ) {
        // Defrag::Tick sets 4 when it is done (or interrupted by a memory change), not the 2 its header names.
        Defrag *t = (Defrag *) w->task;
        int st = DisablePeek<Defrag>::Stage ( t );
        state = st == 0 ? "idle" : st == 1 ? "working" : "finished";
        progress = st ? DisablePeek<Defrag>::Done ( t ) : 0; needed = st ? DisablePeek<Defrag>::Needed ( t ) : 0;
    }
    else if ( name == "Decrypter" || name == "Log_UnDeleter" ) {
        static const char *kStates [] = { "idle", "working", "finished" };
        int st;
        if ( name == "Decrypter" ) { Decrypter *t = (Decrypter *) w->task; st = WorkPeek<Decrypter>::Status ( t ); progress = WorkPeek<Decrypter>::Progress ( t ); needed = WorkPeek<Decrypter>::Needed ( t ); }
        else { LogUnDeleter *t = (LogUnDeleter *) w->task; st = WorkPeek<LogUnDeleter>::Status ( t ); progress = WorkPeek<LogUnDeleter>::Progress ( t ); needed = WorkPeek<LogUnDeleter>::Needed ( t ); }
        state = st >= 0 && st <= 2 ? kStates [st] : "unknown";
        if ( st == 0 ) progress = needed = 0;
    }
    else if ( name == "Log_Modifier" ) {
        // waiting = no log chosen yet; editing = the editor is open (tool.edit); modifying/creating = committing
        static const char *kStates [] = { "idle", "waiting", "editing", "modifying", "finished", "creating" };
        LogModifier *t = (LogModifier *) w->task;
        int st = WorkPeek<LogModifier>::Status ( t );
        state = st >= 0 && st <= 5 ? kStates [st] : "unknown";
        if ( st == LOGMODIFIER_STATUS_MODIFYING || st == LOGMODIFIER_STATUS_CREATING ) { progress = WorkPeek<LogModifier>::Progress ( t ); needed = WorkPeek<LogModifier>::Needed ( t ); }
    }
    else if ( name == "IP_Lookup" || name == "DNS_Lookup" || name == "IP_Probe" ) {
        // The answer: IP_Lookup / DNS_Lookup add the system to the links (found, ip, computer);
        // IP_Probe mails its report ("Results of probe") to the agent.
        static const char *kStates [] = { "idle", "working", "finished" };
        int st = name == "IP_Probe" ? ProbePeek::Status ( (IPProbe *) w->task ) : LookupPeek::Status ( (IPLookup *) w->task );
        j.Set ( "state", RiJson::Str ( st >= 0 && st <= 2 ? kStates [st] : "unknown" ) );
        const Lookup *l = LookupOf ( w->pid );
        if ( l ) {
            j.Set ( "query", RiJson::Str ( l->query ) );
            if ( st == 2 && name != "IP_Probe" ) {
                std::string ip = name == "DNS_Lookup" ? RiDnsResolve ( l->query.c_str (), l->version ) : l->query;
                VLocation *vl = ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( (char *) ip.c_str () );
                j.Set ( "found", RiJson::Bool ( vl != NULL ) );
                if ( vl ) j.Set ( "ip", RiJson::Str ( ip ) ).Set ( "computer", RiJson::Str ( Str ( vl->computer.c_str () ) ) );
            }
        }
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
    if ( args.Has ( "file" ) ) {
        // Upload: click a free row of the remote file server, as the player does (the screen's own
        // handler checks the firewall and logs the access).
        if ( args.Has ( "slot" ) ) return reply.Fail ( "bad_args", "give slot (gateway memory) or file (a free remote.files row), not both" );
        if ( !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
        VLocation *vl = p->GetRemoteHost ();
        Computer *comp = vl ? vl->GetComputer () : NULL;
        RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
        if ( !comp || !ui || !ui->IsVisible () || ui->ScreenID () != SCREEN_FILESERVERSCREEN ) return reply.Fail ( "wrong_screen", "open the file server screen first" );
        std::vector<RiFileRow> rows;
        RiFileRows ( &comp->databank, rows );
        int row = args.GetInt ( "file", -1 );
        if ( row < 0 || row >= (int) rows.size () || !rows [row].free ) return reply.Fail ( "not_free", "that row is not free space (see remote.files)" );
        if ( comp->security.IsRunning_Firewall () ) return reply.Fail ( "blocked", "denied access by the firewall" );
        std::string button;
        if ( !AimButton ( true, row, -1, button ) ) return reply.Fail ( "not_ready", "the row is not on screen" );
        game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( pid );     // as clicking the copier's window
        Button *b = EclGetButton ( (char *) button.c_str () );
        if ( b ) b->MouseUp ();
        w = SvbGetTaskWrapper ( pid );
        if ( !w ) return reply.Fail ( "refused", "File_Copier stopped" );
        if ( t->GetState () != FILECOPIER_FINISHED ) return reply.Fail ( "no_memory", "the file does not fit in that free space" );
        reply.result = TaskJson ( w );
        reply.result.Set ( "uploaded", RiJson::Bool ( true ) ).Set ( "ip", RiJson::Str ( Str ( comp->ip.c_str () ) ) );
        return true;
    }
    int slot = args.GetInt ( "slot", -1 );
    if ( slot < -1 || slot >= p->gateway.databank.GetSize () ) return reply.Fail ( "bad_slot", "no such memory slot" );
    char none [] = "";
    t->SetTarget ( &p->gateway.databank, none, slot );       // what clicking a gateway memory slot does
    if ( t->GetState () != FILECOPIER_FINISHED ) return reply.Fail ( "no_memory", "the file does not fit there" );
    reply.result = TaskJson ( w );
    return true;
}
RI_REGISTER_COMMAND ( "tool.deliver", Cmd_ToolDeliver, "pid:int,slot:int?,file:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Put a finished File_Copier copy into gateway memory (slot, or the first place it fits) or upload it to the remote file server (file = a free remote.files row)" );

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

// ---- tool.go / tool.edit: tools with their own Go button, input box or editor ----

// A tool's last state, to report tool.finished when one goes back to rest.
struct Seen { int pid; std::string state; };
std::vector<Seen> s_seen;

// The state a command just put a tool in, so a quick tool (a lookup finishes on its next tick) is still
// seen leaving it.
void MarkSeen ( int pid, const std::string &state )
{
    for ( size_t k = 0; k < s_seen.size (); ++k ) if ( s_seen [k].pid == pid ) { s_seen [k].state = state; return; }
    Seen n = { pid, state };
    s_seen.push_back ( n );
}

// A caption the screen may still be typing in (EclRegisterCaptionChange) would overwrite ours: stop it first.
void SetText ( const std::string &name, const std::string &text )
{
    Button *b = EclGetButton ( (char *) name.c_str () );
    if ( !b ) return;
    for ( int id, guard = 0; ( id = EclIsCaptionChangeActive ( (char *) name.c_str () ) ) != -1 && guard < 16; ++guard ) EclRemoveAnimation ( id );
    b->SetCaption ( (char *) text.c_str () );
}

bool Click ( const std::string &name )
{
    Button *b = EclGetButton ( (char *) name.c_str () );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

struct GoTool { const char *title, *go, *input; bool remote; };
const GoTool kGoTools [] = {
    { "Proxy_Disable",    "proxydisable_title",    NULL,               true  },
    { "Firewall_Disable", "firewalldisable_title", NULL,               true  },
    { "Defrag",           "defrag_title",          NULL,               false },
    { "IP_Lookup",        "iplookup_go",           "iplookup_display", false },
    { "DNS_Lookup",       "iplookup_go",           "iplookup_display", false },
    { "IP_Probe",         "probe_go",              "probe_display",    false },
};

bool Cmd_ToolGo ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    bool started = false;
    int pid = args.GetInt ( "pid", -1 );
    TaskWrapper *w = NULL;
    std::string title = args.GetString ( "title", "" );
    if ( args.Has ( "pid" ) ) {
        w = SvbGetTaskWrapper ( pid );
        if ( !w || !w->task ) return reply.Fail ( "no_task", "no running program with that pid (see tools.list)" );
        title = Str ( w->name );
    }
    const GoTool *g = NULL;
    for ( size_t i = 0; i < sizeof ( kGoTools ) / sizeof ( kGoTools [0] ) && !g; ++i ) if ( title == kGoTools [i].title ) g = &kGoTools [i];
    if ( title.empty () ) return reply.Fail ( "bad_args", "give pid (a running tool) or title (to start one)" );
    if ( !g ) return reply.Fail ( "wrong_tool", title + " has no Go button (Proxy_Disable, Firewall_Disable, Defrag, IP_Lookup, DNS_Lookup, IP_Probe)" );
    std::string input = args.GetString ( "input", "" );
    if ( g->input && input.empty () ) return reply.Fail ( "bad_args", title + " needs input (an IP, or a host name for DNS_Lookup)" );
    if ( g->remote && !p->IsConnected () ) return reply.Fail ( "not_connected", title + " works on the computer you are connected to" );

    if ( !w ) {
        float ran = 0;
        RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
        if ( rr == RI_RUN_NOT_OWNED )   return reply.Fail ( "not_owned", "you do not own " + title );
        if ( rr != RI_RUN_OK || pid < 0 ) return reply.Fail ( "refused", "the task manager did not start " + title );
        w = SvbGetTaskWrapper ( pid );
        if ( !w || !w->task ) return reply.Fail ( "refused", title + " stopped at once" );
        started = true;
    }
    // The tools only work while their window is shown (no HUD task manager under Godot).
    if ( !w->task->IsInterfaceVisible () ) SvbShowTask ( pid );
    std::string state = TaskJson ( w ).GetString ( "state", "" );
    if ( state != "idle" ) return reply.Fail ( "busy", title + " is " + state );

    char name [64];
    if ( g->input ) {
        snprintf ( name, sizeof ( name ), "%s %d", g->input, pid );
        SetText ( name, input );
        Lookup l = { pid, title, input, ( (UplinkTask *) w->task )->version };
        for ( size_t i = 0; i < s_lookups.size (); ++i ) if ( s_lookups [i].pid == pid ) { s_lookups.erase ( s_lookups.begin () + i ); break; }
        s_lookups.push_back ( l );
    }
    snprintf ( name, sizeof ( name ), "%s %d", g->go, pid );
    if ( !Click ( name ) ) return reply.Fail ( "not_ready", title + " shows no Go button" );
    if ( std::find ( s_started.begin (), s_started.end (), pid ) == s_started.end () ) s_started.push_back ( pid );
    w = SvbGetTaskWrapper ( pid );
    if ( !w ) return reply.Fail ( "refused", title + " stopped at once" );
    reply.result = TaskJson ( w );
    MarkSeen ( pid, reply.result.GetString ( "state", "" ) );
    reply.result.Set ( "started", RiJson::Bool ( started ) );
    return true;
}
RI_REGISTER_COMMAND ( "tool.go", Cmd_ToolGo, "pid:int?,title:string?,version:number?,input:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press a tool's Go button (starting it when given title): Proxy_Disable / Firewall_Disable on the connected computer, "
                      "Defrag, IP_Lookup / IP_Probe (input = IP), DNS_Lookup (input = host name). tools.list shows the state and answer; tool.finished follows" );

// Log_Modifier's types in the order its ">" button steps through them (LOG_TYPE_* -1 .. 7).
const char *kLogTypeNames [] = { "deleted", "none", "text", "connection_opened", "connection_closed", "bounce_begin", "bounce", "transfer_to", "transfer_from" };

bool Cmd_ToolEdit ( const RiJson &args, RiCmdReply &reply )
{
    int pid = args.GetInt ( "pid", -1 );
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( !w || !w->task ) return reply.Fail ( "no_task", "no running program with that pid (see tools.list)" );
    if ( Str ( w->name ) != "Log_Modifier" ) return reply.Fail ( "wrong_tool", "only Log_Modifier has an editor" );
    char name [64];
    snprintf ( name, sizeof ( name ), "logmodifier_commit %d", pid );
    if ( WorkPeek<LogModifier>::Status ( (LogModifier *) w->task ) != LOGMODIFIER_STATUS_ACTIVE || !EclGetButton ( name ) )
        return reply.Fail ( "not_ready", "aim Log_Modifier at a log first (tool.run {title:\"Log_Modifier\", log})" );
    if ( args.Has ( "type" ) ) {
        // The ">" button steps through the types; step until the one asked for is shown.
        std::string want = args.GetString ( "type", "" );
        int index = -1;
        for ( int i = 0; i < (int) ( sizeof ( kLogTypeNames ) / sizeof ( kLogTypeNames [0] ) ); ++i ) if ( want == kLogTypeNames [i] ) index = i;
        if ( index < 0 ) return reply.Fail ( "bad_args", "type is one of deleted, none, text, connection_opened, connection_closed, bounce_begin, bounce, transfer_to, transfer_from" );
        snprintf ( name, sizeof ( name ), "logmodifier_nexttype %d", pid );
        struct TypePeek : LogModifier { static int Of ( LogModifier *t ) { return t->*( &TypePeek::logtype ); } };
        for ( int guard = 0; TypePeek::Of ( (LogModifier *) w->task ) + 1 != index && guard < 16; ++guard ) Click ( name );
        if ( TypePeek::Of ( (LogModifier *) w->task ) + 1 != index ) return reply.Fail ( "refused", "the editor did not take type " + want );
    }
    if ( args.Has ( "from_ip" ) ) { snprintf ( name, sizeof ( name ), "logmodifier_fromip %d", pid ); SetText ( name, args.GetString ( "from_ip", "" ) ); }
    if ( args.Has ( "data1" ) )   { snprintf ( name, sizeof ( name ), "logmodifier_data1 %d", pid );  SetText ( name, args.GetString ( "data1", "" ) ); }
    snprintf ( name, sizeof ( name ), "logmodifier_commit %d", pid );
    Click ( name );
    w = SvbGetTaskWrapper ( pid );
    if ( !w ) return reply.Fail ( "refused", "Log_Modifier stopped" );
    reply.result = TaskJson ( w );
    if ( std::find ( s_started.begin (), s_started.end (), pid ) == s_started.end () ) s_started.push_back ( pid );
    MarkSeen ( pid, reply.result.GetString ( "state", "" ) );
    return true;
}
RI_REGISTER_COMMAND ( "tool.edit", Cmd_ToolEdit, "pid:int,type:string?,from_ip:string?,data1:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Log_Modifier's editor (after tool.run {log}): set type / from_ip / data1 and Commit; it rewrites the log over game time" );

// ---- the watcher: tool.ended ----


bool Resting ( const std::string &s )
{
    return s == "idle" || s == "finished" || s == "failed" || s == "waiting_for_target" || s == "ready";
}

void WatchStates ()
{
    for ( size_t i = 0; i < s_started.size (); ++i ) {
        TaskWrapper *w = SvbGetTaskWrapper ( s_started [i] );
        if ( !w || !w->task ) continue;
        RiJson j = TaskJson ( w );
        std::string now = j.GetString ( "state", "" );
        Seen *seen = NULL;
        for ( size_t k = 0; k < s_seen.size () && !seen; ++k ) if ( s_seen [k].pid == s_started [i] ) seen = &s_seen [k];
        if ( !seen ) { Seen n = { s_started [i], now }; s_seen.push_back ( n ); continue; }
        if ( !now.empty () && !Resting ( seen->state ) && Resting ( now ) ) RiEventEmit ( "tool.finished", j );
        seen->state = now;
    }
    for ( size_t k = 0; k < s_seen.size (); )
        if ( std::find ( s_started.begin (), s_started.end (), s_seen [k].pid ) == s_started.end () ) s_seen.erase ( s_seen.begin () + k ); else ++k;
}

void Watch ()
{
    WatchStates ();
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
void Watch_Reset () { s_started.clear (); s_cracks.clear (); s_seen.clear (); s_lookups.clear (); }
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
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }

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
// The computer re-arms its security at its updates (Computer::ChangeSecurityCodes): off again right
// before each click that the proxy or firewall would refuse.
void SecurityOff ( Computer *c )
{
    for ( int i = 0; c && i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
}
int s_copier = -1, s_deleter = -1, s_logDeleter = -1, s_logIndex = -1, s_wait = 0, s_modifier = -1, s_modIndex = -1, s_undeleter = -1, s_uploader = -1, s_decrypter = -1;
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
        c->SetTraceAction ( COMPUTER_TRACEACTION_NONE );     // no passive trace from the logs the tools leave over game time
        p->GiveLink ( c->ip );
        FAILIF ( !ForceAccess ( c ), "%s has no admin record", c->name.c_str () );
        const char *titles [3] = { "ri-smoke-copy", "ri-smoke-delete", "ri-smoke-crypt" };
        for ( int k = 0; k < 3; ++k ) {
            if ( c->databank.GetData ( (char *) titles [k] ) ) continue;
            Data *d = new Data ();
            d->SetTitle ( (char *) titles [k] );
            d->SetDetails ( DATATYPE_DATA, 1, k == 2 ? 1 : 0 );         // the third is encrypted, for Decrypter
            int at = c->databank.FindValidPlacement ( d );
            if ( at < 0 ) { c->databank.SetSize ( c->databank.GetSize () + 4 ); at = c->databank.FindValidPlacement ( d ); }
            c->databank.PutData ( d, at );
        }
        char why [] = "Smoke test: tools";
        p->ChangeBalance ( 100000, why );
        const char *tools [6] = { "File_Copier", "File_Deleter", "Log_Deleter", "Log_Modifier", "Log_UnDeleter", "Decrypter" };
        for ( int k = 0; k < 6; ++k ) {
            if ( p->gateway.databank.GetData ( (char *) tools [k] ) ) continue;
            snprintf ( buf, sizeof ( buf ), "{\"title\":\"%s\"}", tools [k] );
            RiJson r = Run ( "shop.buy", buf );
            FAILIF ( !r.GetBool ( "ok", false ), "shop.buy %s: %s", tools [k], W ( r ).c_str () );
        }
        if ( !p->gateway.databank.GetData ( (char *) "ri-smoke-upload" ) ) {
            Data *d = new Data ();
            d->SetTitle ( (char *) "ri-smoke-upload" );
            d->SetDetails ( DATATYPE_DATA, 1 );
            int at = p->gateway.databank.FindValidPlacement ( d );
            if ( at < 0 ) { p->gateway.databank.SetSize ( p->gateway.databank.GetSize () + 2 ); at = p->gateway.databank.FindValidPlacement ( d ); }
            p->gateway.databank.PutData ( d, at );
        }
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_paths.ip + "\",\"hops\":0}" );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        SvbRemoveInterface ();                  // as under the Godot front end: no task manager on screen
        s_cursor = RiEventLastSeq ();
        s_phase = 1;
        return 500;
    }
    case 1: case 5: case 10: {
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
            s_phase = s_phase == 5 ? 6 : 11;
        }
        return 500;
    }
    case 2: {
        Computer *c = TargetComputer ();
        SecurityOff ( c );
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
        SecurityOff ( TargetComputer () );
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
        // Upload: File_Copier from a gateway memory slot, then onto a free row of the file server
        int slot = -1;
        for ( int i = 0; i < p->gateway.databank.GetSize () && slot < 0; ++i )
            if ( p->gateway.databank.GetData ( i ) && p->gateway.databank.GetData ( i )->title.str () == "ri-smoke-upload" ) slot = i;
        FAILIF ( slot < 0, "ri-smoke-upload is not in gateway memory" );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"File_Copier\",\"memory\":%d}", slot );
        RiJson u = Run ( "tool.run", buf );
        FAILIF ( !u.GetBool ( "ok", false ), "tool.run File_Copier from memory: %s", W ( u ).c_str () );
        s_uploader = Res ( u ).GetInt ( "pid", -1 );
        s_wait = 0;
        s_phase = 13;
        return 250;
    }
    case 13: {
        std::string st = TaskState ( s_uploader );
        if ( st != "waiting_for_target" ) {
            FAILIF ( ++s_wait > 240 || st == "gone", "File_Copier never finished copying from memory (state %s)", st.c_str () );
            return 250;
        }
        std::vector<RiFileRow> rows;
        RiFileRows ( &TargetComputer ()->databank, rows );
        int file = -1, free = -1;
        for ( size_t i = 0; i < rows.size (); ++i ) {
            if ( !rows [i].free && file < 0 ) file = (int) i;
            if ( rows [i].free && rows [i].size >= 1 && free < 0 ) free = (int) i;
        }
        FAILIF ( free < 0, "the file server has no free row" );
        if ( file >= 0 ) {
            snprintf ( buf, sizeof ( buf ), "{\"pid\":%d,\"file\":%d}", s_uploader, file );
            FAILIF ( Code ( Run ( "tool.deliver", buf ) ) != "not_free", "delivering onto a file's row not refused" );
        }
        // the firewall refuses it, as the screen does; off, it goes through
        Computer *tc = TargetComputer ();
        if ( !tc->security.IsRunning_Firewall () ) tc->security.AddSystem ( SECURITY_TYPE_FIREWALL, 1 );
        for ( int i = 0; i < tc->security.NumSystems (); ++i ) if ( tc->security.GetSystem ( i ) ) tc->security.GetSystem ( i )->Enable ();
        snprintf ( buf, sizeof ( buf ), "{\"pid\":%d,\"file\":%d}", s_uploader, free );
        FAILIF ( Code ( Run ( "tool.deliver", buf ) ) != "blocked", "an upload past a running firewall not refused" );
        SecurityOff ( tc );
        RiJson d = Run ( "tool.deliver", buf );
        FAILIF ( !d.GetBool ( "ok", false ) || !Res ( d ).GetBool ( "uploaded", false ), "tool.deliver upload: %s", W ( d ).c_str () );
        FAILIF ( !TargetComputer ()->databank.GetData ( (char *) "ri-smoke-upload" ), "ri-smoke-upload is not on the file server" );
        // Decrypter on the encrypted file
        int crypt = RowOf ( TargetComputer (), "ri-smoke-crypt" );
        FAILIF ( crypt < 0, "ri-smoke-crypt not on the file server" );
        SecurityOff ( TargetComputer () );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"Decrypter\",\"file\":%d}", crypt );
        RiJson dc = Run ( "tool.run", buf );
        FAILIF ( !dc.GetBool ( "ok", false ) || Res ( dc ).GetString ( "state", "" ).empty (), "tool.run Decrypter: %s", W ( dc ).c_str () );
        s_decrypter = Res ( dc ).GetInt ( "pid", -1 );
        s_wait = 0;
        s_phase = 14;
        return 250;
    }
    case 14: {
        Data *d = TargetComputer ()->databank.GetData ( (char *) "ri-smoke-crypt" );
        FAILIF ( !d, "ri-smoke-crypt is gone" );
        if ( d->encrypted ) {
            FAILIF ( ++s_wait > 240 || TaskState ( s_decrypter ) == "gone", "Decrypter never decrypted the file (state %s)", TaskState ( s_decrypter ).c_str () );
            return 250;
        }
        Run ( "connection.disconnect" );
        RiJson r = Run ( "connection.connect", "{\"ip\":\"" + s_paths.ip + "\",\"hops\":0}" );
        FAILIF ( !r.GetBool ( "ok", false ), "reconnect: %s", W ( r ).c_str () );
        s_phase = 5;
        return 500;
    }
    case 6: {
        // Log_Modifier on another log: aim it, then its editor (tool.edit) rewrites the log's source address
        LogBank &bank = TargetComputer ()->logbank;
        SecurityOff ( TargetComputer () );
        s_modIndex = s_logIndex == 0 ? 1 : 0;
        FAILIF ( !bank.logs.ValidIndex ( s_modIndex ), "no second log to modify" );
        FAILIF ( Code ( Run ( "tool.edit", "{\"pid\":-5}" ) ) != "no_task", "tool.edit on no task not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"Log_Modifier\",\"log\":%d}", s_modIndex );
        RiJson m = Run ( "tool.run", buf );
        FAILIF ( !m.GetBool ( "ok", false ) || Res ( m ).GetString ( "state", "" ) != "editing", "tool.run Log_Modifier: %s", W ( m ).c_str () );
        s_modifier = Res ( m ).GetInt ( "pid", -1 );
        snprintf ( buf, sizeof ( buf ), "{\"pid\":%d,\"type\":\"sideways\"}", s_modifier );
        FAILIF ( Code ( Run ( "tool.edit", buf ) ) != "bad_args", "an unknown log type not refused" );
        snprintf ( buf, sizeof ( buf ), "{\"pid\":%d,\"from_ip\":\"1.2.3.4\",\"type\":\"connection_opened\"}", s_modifier );
        RiJson e = Run ( "tool.edit", buf );
        FAILIF ( !e.GetBool ( "ok", false ) || Res ( e ).GetString ( "state", "" ) != "modifying", "tool.edit: %s", W ( e ).c_str () );
        s_wait = 0;
        s_phase = 9;
        return 250;
    }
    case 9: {
        AccessLog *log = TargetComputer ()->logbank.logs.ValidIndex ( s_modIndex ) ? TargetComputer ()->logbank.logs.GetData ( s_modIndex ) : NULL;
        FAILIF ( !log, "log %d is gone", s_modIndex );
        if ( strcmp ( log->fromip, "1.2.3.4" ) != 0 ) {
            FAILIF ( ++s_wait > 240, "Log_Modifier never rewrote log %d (from %s, state %s)", s_modIndex, log->fromip.c_str (), TaskState ( s_modifier ).c_str () );
            return 250;
        }
        FAILIF ( log->TYPE != LOG_TYPE_CONNECTIONOPENED, "log %d has type %d after the edit", s_modIndex, log->TYPE );
        // The computer re-arms its security and changes its codes over the edit's game time (Computer::Update):
        // connect and log in again, as phases 4 and 5 do.
        Run ( "connection.disconnect" );
        RiJson c = Run ( "connection.connect", "{\"ip\":\"" + s_paths.ip + "\",\"hops\":0}" );
        FAILIF ( !c.GetBool ( "ok", false ), "reconnect: %s", W ( c ).c_str () );
        s_phase = 10;
        return 500;
    }
    case 11: {
        SecurityOff ( TargetComputer () );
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
            FAILIF ( ++s_wait > 240 || TaskState ( s_logDeleter ) == "gone", "Log_Deleter never removed log %d (state %s, connected %d, screen %s)", s_logIndex, TaskState ( s_logDeleter ).c_str (),
                     (int) p->IsConnected (), W ( Run ( "remote.screen" ) ).c_str () );
            return 250;
        }
        // Log_UnDeleter brings the deleted log back from the internal copy
        FAILIF ( bank.logs.GetData ( s_logIndex )->TYPE != LOG_TYPE_DELETED || !bank.internallogs.ValidIndex ( s_logIndex ),
                 "log %d after Log_Deleter: type %d, internal copy %d", s_logIndex, bank.logs.GetData ( s_logIndex )->TYPE, (int) bank.internallogs.ValidIndex ( s_logIndex ) );
        SecurityOff ( TargetComputer () );
        snprintf ( buf, sizeof ( buf ), "{\"title\":\"Log_UnDeleter\",\"log\":%d}", s_logIndex );
        RiJson u = Run ( "tool.run", buf );
        FAILIF ( !u.GetBool ( "ok", false ), "tool.run Log_UnDeleter: %s", W ( u ).c_str () );
        s_undeleter = Res ( u ).GetInt ( "pid", -1 );
        s_wait = 0;
        s_phase = 12;
        return 250;
    }
    case 12: {
        LogBank &bank = TargetComputer ()->logbank;
        bool back = bank.logs.ValidIndex ( s_logIndex ) && bank.logs.GetData ( s_logIndex )->data1 &&
                    strstr ( bank.logs.GetData ( s_logIndex )->data1, "ri-smoke-copy" );
        if ( !back ) {
            FAILIF ( ++s_wait > 240 || TaskState ( s_undeleter ) == "gone", "Log_UnDeleter never restored log %d (state %s)", s_logIndex, TaskState ( s_undeleter ).c_str () );
            return 250;
        }
        Run ( "connection.disconnect" );
        s_phase = 8;
        return 500;
    }
    case 8: {
        // close the three tools; each one started by tool.run is reported once
        FAILIF ( Code ( Run ( "tool.close", "{\"pid\":-5}" ) ) != "no_task", "tool.close with no task not refused" );
        int pids [7] = { s_copier, s_deleter, s_logDeleter, s_modifier, s_undeleter, s_uploader, s_decrypter };
        for ( int k = 0; k < 7; ++k ) {
            if ( !SvbGetTaskWrapper ( pids [k] ) ) continue;            // a tool may close itself when done
            snprintf ( buf, sizeof ( buf ), "{\"pid\":%d}", pids [k] );
            RiJson r = Run ( "tool.close", buf );
            FAILIF ( !r.GetBool ( "ok", false ) || !r.Get ( "result" )->GetBool ( "closed", false ), "tool.close %d: %s", pids [k], W ( r ).c_str () );
        }
        RiJson ev = RiEventsSince ( s_cursor, 1024 );
        int ended = 0, finished = 0;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i ) {
            const RiJson &e = ev.Get ( "events" )->items [i];
            if ( e.GetString ( "type", "" ) == "tool.ended" ) ++ended;
            const RiJson *d = e.Get ( "data" );
            std::string n = d ? d->GetString ( "name", "" ) : "";
            if ( e.GetString ( "type", "" ) == "tool.finished" && ( n == "File_Deleter" || n == "Log_Deleter" || n == "Log_UnDeleter" || n == "Decrypter" ) ) ++finished;
        }
        SvbCreateInterface ( 335, 15 );        // the HUD's task manager back, as the harness had it
        RiSmokeLog ( "cmdtools: %s, copied, uploaded, decrypted, deleted a file and log %d (then undeleted it), rewrote log %d; %d tool.ended, %d tool.finished", TargetComputer ()->name.c_str (), s_logIndex, s_modIndex, ended, finished );
        FAILIF ( ended != 7, "%d tool.ended events, want 7", ended );
        FAILIF ( finished != 4, "%d tool.finished events from File_Deleter / Log_Deleter / Log_UnDeleter / Decrypter, want 4", finished );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdtools", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
