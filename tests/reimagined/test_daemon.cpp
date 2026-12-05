// ReImagined: unit tests for the Script Daemon core (C3-AI): language, executor, tiers,
// macros, rules, loadouts, trace call-outs, CPU hold, save round trip.

#include <stdio.h>
#include <string.h>

#include "reimagined/daemon/daemon_core.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

struct FakeHost : DaemonHost
{
    int tier;
    std::vector<DaemonProgram> owned;
    std::vector<DaemonRunning> running;
    int nextPid;
    bool connected;
    DaemonTrace trace;
    std::string lastRoute;                  // what was dialled: "<last>" or a name
    std::vector<std::string> notes;
    std::vector<std::string> log;           // every world-changing call, in order
    std::string refuseRun;                  // Run() of this name fails
    std::string hint;

    FakeHost () : tier ( 1 ), nextPid ( 10 ), connected ( false ) {}

    void Own ( const char *name, float version ) { DaemonProgram p; p.name = name; p.version = version; owned.push_back ( p ); }
    int  Count ( const char *name ) { int n = 0; for ( size_t i = 0; i < running.size (); ++i ) if ( running [i].name == name ) ++n; return n; }
    double Share ( const char *name ) { for ( size_t i = 0; i < running.size (); ++i ) if ( running [i].name == name ) return running [i].share; return -1; }

    int  Tier () { return tier; }
    void OwnedSoftware ( std::vector<DaemonProgram> &out ) { out = owned; }
    void RunningPrograms ( std::vector<DaemonRunning> &out ) { out = running; }
    bool Run ( const char *name, float version, std::string &err )
    {
        if ( refuseRun == name ) { err = "task manager full."; return false; }
        DaemonRunning r; r.pid = nextPid++; r.name = name; r.version = version; r.share = 0;
        running.push_back ( r );
        log.push_back ( std::string ( "run " ) + name );
        return true;
    }
    bool Stop ( int pid )
    {
        for ( size_t i = 0; i < running.size (); ++i )
            if ( running [i].pid == pid ) { log.push_back ( "stop " + running [i].name ); running.erase ( running.begin () + i ); return true; }
        return false;
    }
    bool HoldCpu ( int pid, double share )
    {
        for ( size_t i = 0; i < running.size (); ++i ) if ( running [i].pid == pid ) { running [i].share = share; return true; }
        return false;
    }
    void ReleaseCpu ( int pid ) { for ( size_t i = 0; i < running.size (); ++i ) if ( running [i].pid == pid ) running [i].share = 0; }
    bool Connected () { return connected; }
    bool ReconnectLast ( std::string & ) { connected = true; lastRoute = "<last>"; log.push_back ( "reconnect" ); return true; }
    bool ConnectRoute ( const char *name, std::string & )
    {
        if ( strcmp ( name, "home run" ) != 0 ) return false;
        connected = true; lastRoute = name; log.push_back ( "connect" ); return true;
    }
    bool Disconnect () { connected = false; log.push_back ( "disconnect" ); return true; }
    DaemonTrace Trace () { return trace; }
    bool AddNote ( const char *text ) { notes.push_back ( text ); return true; }
    std::string Hint () { return hint; }
};

static std::string Last ( Daemon &d ) { return d.LineCount () ? d.Line ( d.LineCount () - 1 ).text : std::string (); }
static bool Has ( const std::string &s, const char *part ) { return s.find ( part ) != std::string::npos; }
static bool Said ( Daemon &d, int from, const char *part )
{
    for ( int i = from; i < d.LineCount (); ++i ) if ( d.Line ( i ).who == DAEMON_WHO_DAEMON && Has ( d.Line ( i ).text, part ) ) return true;
    return false;
}

static void TestLanguage ()
{
    DaemonOrder o;
    CHECK ( DaemonNormalize ( "Trace_Tracker" ) == "tracetracker" && DaemonNormalize ( "trace tracker" ) == "tracetracker" );

    CHECK ( DaemonParse ( "run trace tracker v2, Decrypter and log_deleter", o ) && o.verb == DV_RUN && o.progs.size () == 3 );
    CHECK ( o.progs [0].query == "trace tracker" && o.progs [0].version == 2.0f && o.progs [1].query == "Decrypter" && o.progs [1].version == 0 );
    CHECK ( o.progs [2].query == "log_deleter" );
    CHECK ( !DaemonParse ( "run", o ) && o.error == DPE_USAGE && o.verb == DV_RUN );
    CHECK ( DaemonParse ( "STOP all", o ) && o.verb == DV_STOP && o.all );
    CHECK ( DaemonParse ( "kill decrypter", o ) && o.verb == DV_STOP && !o.all && o.progs.size () == 1 );
    CHECK ( DaemonParse ( "monitor my trace", o ) && o.verb == DV_MONITOR && !o.off );
    CHECK ( DaemonParse ( "monitor trace off", o ) && o.off );
    CHECK ( !DaemonParse ( "monitor the bank", o ) && o.error == DPE_USAGE );
    CHECK ( DaemonParse ( "cpu password breaker 60, trace tracker 20%", o ) && o.verb == DV_CPU && o.progs.size () == 2 );
    CHECK ( o.progs [0].query == "password breaker" && o.progs [0].percent == 60 && o.progs [1].percent == 20 );
    CHECK ( DaemonParse ( "maintain cpu split decrypter 50", o ) && o.verb == DV_CPU && o.progs.size () == 1 && o.progs [0].percent == 50 );
    CHECK ( DaemonParse ( "cpu off", o ) && o.off && !o.preset );
    CHECK ( DaemonParse ( "cpu preset cracking", o ) && o.verb == DV_CPU && o.preset && o.text == "cracking" && o.progs.empty () );
    CHECK ( DaemonParse ( "cpu presets", o ) && o.preset && o.text.empty () );
    CHECK ( !DaemonParse ( "cpu decrypter", o ) && !DaemonParse ( "cpu decrypter 0", o ) && !DaemonParse ( "cpu decrypter 140", o ) );
    CHECK ( DaemonParse ( "note  call Bob back ", o ) && o.verb == DV_NOTE && o.text == "call Bob back" );
    CHECK ( DaemonParse ( "reconnect", o ) && o.verb == DV_RECONNECT && DaemonParse ( "redial", o ) && o.verb == DV_RECONNECT );
    CHECK ( DaemonParse ( "connect to Home Run", o ) && o.verb == DV_CONNECT && o.text == "Home Run" );
    CHECK ( DaemonParse ( "wait 5", o ) && o.number == 5 && !DaemonParse ( "wait 0", o ) && !DaemonParse ( "wait 600", o ) );
    CHECK ( DaemonParse ( "macro Prep: run a; run b", o ) && o.verb == DV_MACRO_DEF && o.text == "prep" && o.body == "run a; run b" );
    CHECK ( !DaemonParse ( "macro run: run a", o ) );            // verb words are not names
    CHECK ( DaemonParse ( "when trace 90% do disconnect", o ) && o.verb == DV_WHEN && o.event == DEV_TRACE_PERCENT && o.eventArg == 90 && o.body == "disconnect" );
    CHECK ( DaemonParse ( "when trace starts do run trace tracker", o ) && o.event == DEV_TRACE_START && o.body == "run trace tracker" );
    CHECK ( DaemonParse ( "when connected then prep", o ) && o.event == DEV_CONNECTED && o.body == "prep" );
    CHECK ( !DaemonParse ( "when it rains do disconnect", o ) && !DaemonParse ( "when trace 90", o ) );
    CHECK ( DaemonParse ( "forget rule 2", o ) && o.verb == DV_FORGET_RULE && o.number == 2 );
    CHECK ( DaemonParse ( "forget loadout bank", o ) && o.verb == DV_FORGET_LOADOUT && o.text == "bank" );
    CHECK ( DaemonParse ( "loadout save Bank", o ) && o.verb == DV_LOADOUT_SAVE && o.text == "bank" );
    CHECK ( DaemonParse ( "loadout bank", o ) && o.verb == DV_LOADOUT && o.text == "bank" );
    CHECK ( !DaemonParse ( "hack the bank", o ) && o.error == DPE_UNKNOWN && o.text == "hack" );

    std::vector<std::string> s = DaemonSplitOrders ( " run a ;; stop all; macro x: run a; run b" );
    CHECK ( s.size () == 3 && s [0] == "run a" && s [1] == "stop all" && s [2] == "macro x: run a; run b" );

    CHECK ( DaemonVerbTier ( DV_RUN ) == 1 && DaemonVerbTier ( DV_WHEN ) == 2 && DaemonVerbTier ( DV_LOADOUT ) == 3 );
    CHECK ( DaemonVerbScriptable ( DV_DISCONNECT ) && !DaemonVerbScriptable ( DV_MACRO_DEF ) && !DaemonVerbScriptable ( DV_WHEN ) );
}

static void TestBasic ()
{
    FakeHost h;
    h.Own ( "Trace_Tracker", 1 ); h.Own ( "Trace_Tracker", 3 ); h.Own ( "Log_Deleter", 2 ); h.Own ( "Log_Modifier", 1 );
    h.Own ( "Password_Breaker", 1 ); h.Own ( "Decrypter", 4 );
    Daemon d;
    d.SetHost ( &h );
    d.Tick ( 1 );

    d.Submit ( "run trace" );                           // unique prefix, best version
    CHECK ( h.Count ( "Trace_Tracker" ) == 1 && h.running [0].version == 3.0f && Has ( Last ( d ), "Trace Tracker v3.0" ) );
    d.Submit ( "run trace tracker v1" );
    CHECK ( h.Count ( "Trace_Tracker" ) == 2 && h.running [1].version == 1.0f );
    d.Submit ( "run trace tracker v2" );                // not owned
    CHECK ( h.Count ( "Trace_Tracker" ) == 2 && Has ( Last ( d ), "not in memory" ) );
    d.Submit ( "run log" );                             // ambiguous: refuses, never guesses
    CHECK ( h.running.size () == 2 && Has ( Last ( d ), "Log Deleter" ) && Has ( Last ( d ), "Log Modifier" ) );
    d.Submit ( "run pb" );                              // initials
    CHECK ( h.Count ( "Password_Breaker" ) == 1 );
    d.Submit ( "run voice analyser" );
    CHECK ( Has ( Last ( d ), "no 'voice analyser'" ) );

    size_t before = h.running.size ();
    d.Submit ( "run decrypter, nothing, log deleter" ); // stops at the first failure
    CHECK ( h.running.size () == before + 1 && h.Count ( "Log_Deleter" ) == 0 );

    h.refuseRun = "Log_Deleter";
    d.Submit ( "run log deleter" );
    CHECK ( Has ( Last ( d ), "task manager full" ) && h.Count ( "Log_Deleter" ) == 0 );
    h.refuseRun.clear ();

    d.Submit ( "stop trace tracker" );
    CHECK ( h.Count ( "Trace_Tracker" ) == 0 && Has ( Last ( d ), "2 program" ) );
    d.Submit ( "stop trace tracker" );
    CHECK ( Has ( Last ( d ), "not running" ) );
    d.Submit ( "stop all" );
    CHECK ( h.running.empty () );

    // tiers: a v1 daemon refuses v2 and v3 orders and does nothing
    h.log.clear ();
    d.Submit ( "macro prep: run decrypter" );
    CHECK ( Has ( Last ( d ), "Automation" ) && d.Macros ().empty () );
    d.Submit ( "when trace 90 do disconnect" );
    CHECK ( d.Rules ().empty () );
    d.Submit ( "loadout save bank" );
    CHECK ( Has ( Last ( d ), "Loadouts" ) && d.Loadouts ().empty () && h.log.empty () );
    d.Submit ( "connect home run" );
    CHECK ( !h.connected );

    // connection orders
    d.Submit ( "reconnect" );
    CHECK ( h.connected && h.lastRoute == "<last>" );
    d.Submit ( "reconnect" );
    CHECK ( Has ( Last ( d ), "already connected" ) );
    d.Submit ( "disconnect" );
    CHECK ( !h.connected );

    d.Submit ( "note remember the logs" );
    CHECK ( h.notes.size () == 1 && h.notes [0] == "remember the logs" );
    d.Submit ( "hint" );
    CHECK ( Has ( Last ( d ), "no contract" ) );
    h.hint = "find the file, copy it, deliver it.";
    d.Submit ( "hint" );
    CHECK ( Last ( d ) == h.hint );

    d.Submit ( "name hal9" );
    CHECK ( d.Name () == "HAL9" );
    d.Submit ( "name x" );
    CHECK ( d.Name () == "HAL9" );
    d.Submit ( "hack the bank for me" );
    CHECK ( Has ( Last ( d ), "not an order" ) );
    d.Submit ( "help" );
    d.Submit ( "status" );
    CHECK ( Said ( d, 0, "v1.0" ) );
    CHECK ( d.Unread () > 0 );
    d.MarkRead ();
    CHECK ( d.Unread () == 0 );

    // uninstalled: silent, does nothing
    h.tier = 0;
    h.log.clear ();
    d.Submit ( "run decrypter" );
    d.Tick ( 2 );
    CHECK ( h.log.empty () && Has ( Last ( d ), "not in memory" ) );
}

static void TestTraceAndCpu ()
{
    FakeHost h;
    h.Own ( "Password_Breaker", 1 ); h.Own ( "Decrypter", 1 ); h.Own ( "Trace_Tracker", 1 );
    Daemon d;
    d.SetHost ( &h );
    d.Tick ( 1 );

    d.Submit ( "monitor trace" );                       // no tracker
    CHECK ( !d.Monitoring () && Has ( Last ( d ), "blind" ) );

    h.trace.tracker = 1;
    d.Submit ( "monitor trace" );
    CHECK ( d.Monitoring () );
    h.connected = true; h.trace.active = true; h.trace.percent = 10;
    int from = d.LineCount ();
    d.Tick ( 2 );
    CHECK ( Said ( d, from, "trace begun" ) );
    h.trace.percent = 60;
    from = d.LineCount ();
    d.Tick ( 3 );
    CHECK ( d.LineCount () == from );                   // tracker v1 cannot see percentages
    h.trace.imminent = true;
    d.Tick ( 4 );
    d.Tick ( 5 );
    CHECK ( Said ( d, from, "imminent" ) && d.LineCount () == from + 1 );
    h.trace = DaemonTrace (); h.trace.tracker = 3;
    d.Tick ( 6 );
    CHECK ( Has ( Last ( d ), "clear" ) );

    // tracker v3: percentages with seconds, each threshold once
    h.trace.active = true; h.trace.percent = 0; h.trace.seconds = 80;
    d.Tick ( 7 );
    h.trace.percent = 55; h.trace.seconds = 30;
    from = d.LineCount ();
    d.Tick ( 8 );
    d.Tick ( 9 );
    CHECK ( d.LineCount () == from + 1 && Has ( Last ( d ), "55%" ) && Has ( Last ( d ), "30 seconds" ) );
    h.trace.percent = 95;
    d.Tick ( 10 );
    CHECK ( Has ( Last ( d ), "95%" ) );
    h.trace.active = false; h.trace.traced = true;
    d.Tick ( 11 );
    CHECK ( Has ( Last ( d ), "traced" ) );
    h.trace = DaemonTrace (); h.trace.tracker = 3; h.connected = false;
    d.Tick ( 12 );

    // cpu split: held on the running instance, re-applied to a new one, released on demand
    d.Submit ( "cpu password breaker 70, decrypter 50" );
    CHECK ( Has ( Last ( d ), "120%" ) && d.CpuHold ().empty () );
    d.Submit ( "cpu password breaker 70, pb 20" );
    CHECK ( d.CpuHold ().empty () );
    d.Submit ( "cpu password breaker 70, decrypter 20" );
    CHECK ( d.CpuHold ().size () == 2 );
    d.Submit ( "run password breaker" );
    CHECK ( h.Share ( "Password_Breaker" ) == 0.70 );
    h.running [0].share = 0.1;                          // the pid is already pinned: not re-sent
    d.Tick ( 13 );
    CHECK ( h.Share ( "Password_Breaker" ) == 0.1 );
    d.Submit ( "stop all" );
    d.Submit ( "run password breaker, decrypter" );
    d.Tick ( 14 );
    CHECK ( h.Share ( "Password_Breaker" ) == 0.70 && h.Share ( "Decrypter" ) == 0.20 );
    d.Submit ( "cpu off" );
    CHECK ( h.Share ( "Password_Breaker" ) == 0 && h.Share ( "Decrypter" ) == 0 && d.CpuHold ().empty () );
}

static void TestScripts ()
{
    FakeHost h;
    h.tier = 2;
    h.trace.tracker = 2;
    h.Own ( "Password_Breaker", 1 ); h.Own ( "Decrypter", 1 ); h.Own ( "Trace_Tracker", 2 ); h.Own ( "Log_Deleter", 1 );
    Daemon d;
    d.SetHost ( &h );
    d.Tick ( 100 );

    d.Submit ( "macro prep: run trace tracker; wait 2; run password breaker; monitor trace" );
    CHECK ( d.Macros ().size () == 1 && d.Macros () [0].steps.size () == 4 );
    d.Submit ( "macro bad: run decrypter; macro inner: run decrypter" );
    CHECK ( d.Macros ().size () == 1 );
    d.Submit ( "macro bad: hack everything" );
    CHECK ( d.Macros ().size () == 1 );
    d.Submit ( "macro bad: loadout bank" );             // tier 3 order in a tier 2 macro
    CHECK ( d.Macros ().size () == 1 );

    // the first step runs at once, then one step per interval; wait holds the queue
    d.Submit ( "prep" );
    CHECK ( h.Count ( "Trace_Tracker" ) == 1 && d.Busy () );
    d.Tick ( 100.1 );
    d.Tick ( 100.4 );                                   // the wait step
    d.Tick ( 101.5 );
    CHECK ( h.Count ( "Password_Breaker" ) == 0 );
    d.Tick ( 102.9 );
    CHECK ( h.Count ( "Password_Breaker" ) == 1 && !d.Monitoring () );
    d.Tick ( 103.3 );
    CHECK ( d.Monitoring () && !d.Busy () );

    // a failing step drops the rest; abort drops a waiting queue
    d.Submit ( "stop all" );
    d.Submit ( "macro broken: run decrypter; run nothing; run log deleter" );
    d.Submit ( "do broken" );
    for ( int i = 0; i < 10; ++i ) d.Tick ( 104 + i );
    CHECK ( h.Count ( "Decrypter" ) == 1 && h.Count ( "Log_Deleter" ) == 0 && !d.Busy () );
    d.Submit ( "run log deleter; wait 30; stop all" );
    CHECK ( d.Busy () && h.Count ( "Log_Deleter" ) == 1 );
    d.Submit ( "abort" );
    d.Tick ( 200 );
    CHECK ( !d.Busy () && h.Count ( "Log_Deleter" ) == 1 );

    // nesting is bounded
    d.Submit ( "macro loop: do loop" );
    d.Submit ( "loop" );
    for ( int i = 0; i < 20; ++i ) d.Tick ( 201 + i );
    CHECK ( !d.Busy () && Said ( d, 0, "too deep" ) );

    // rules: fire once per trace, at the precision of the tracker
    d.Submit ( "stop all" );
    d.Submit ( "when trace 80 do disconnect; note bailed out" );
    d.Submit ( "when trace starts do run trace tracker" );
    d.Submit ( "when connected do prep" );
    CHECK ( d.Rules ().size () == 3 );
    d.Submit ( "when trace 50 do macro x: run decrypter" );
    CHECK ( d.Rules ().size () == 3 );

    h.log.clear ();
    h.connected = true;
    d.Tick ( 300 );                                     // connected -> prep
    for ( int i = 1; i < 12; ++i ) d.Tick ( 300 + i );
    CHECK ( h.Count ( "Password_Breaker" ) == 1 && h.Count ( "Trace_Tracker" ) == 1 );

    h.trace.active = true; h.trace.percent = 5;
    d.Tick ( 320 );
    d.Tick ( 321 );
    CHECK ( h.Count ( "Trace_Tracker" ) == 2 );          // trace starts -> run trace tracker (exactly as told)
    h.trace.percent = 79;
    d.Tick ( 322 );
    CHECK ( h.connected );
    h.trace.percent = 83;
    d.Tick ( 323 );
    d.Tick ( 324 );
    CHECK ( !h.connected && h.notes.size () == 1 && h.notes [0] == "bailed out" );
    h.connected = true;                                  // same trace still running: no second firing
    d.Tick ( 325 ); d.Tick ( 326 );
    CHECK ( h.connected );
    h.trace.active = false; h.trace.percent = 0; h.connected = false;
    d.Tick ( 327 );

    // tracker v1 cannot trigger a percentage rule
    h.trace.tracker = 1;
    h.connected = true; h.trace.active = true; h.trace.percent = 99;
    for ( int i = 0; i < 12; ++i ) d.Tick ( 330 + i );
    CHECK ( h.connected );
    h.trace = DaemonTrace (); h.trace.tracker = 2; h.connected = false;
    d.Tick ( 350 );

    d.Submit ( "forget rule 1" );
    CHECK ( d.Rules ().size () == 2 && d.Rules () [0].event == DEV_TRACE_START );
    d.Submit ( "forget rule 9" );
    CHECK ( d.Rules ().size () == 2 );
    d.Submit ( "rules" ); d.Submit ( "macros" );

    // saved routes
    d.Submit ( "forget rule 2" );
    d.Submit ( "connect nowhere" );
    CHECK ( !h.connected );
    d.Submit ( "connect home run" );
    CHECK ( h.connected && h.lastRoute == "home run" );
    h.connected = false;
    d.Tick ( 360 );

    // a tier 1 daemon keeps the scripts but will not run them
    h.tier = 1;
    h.connected = true; h.trace.active = true;
    size_t n = h.log.size ();
    d.Tick ( 361 ); d.Tick ( 362 );
    CHECK ( h.log.size () == n );
    d.Submit ( "prep" );
    CHECK ( h.log.size () == n );
    h.connected = false; h.trace.active = false;
    d.Tick ( 363 );

    // loadouts (tier 3)
    h.tier = 3;
    d.Submit ( "stop all" );
    d.Submit ( "loadout save empty" );
    CHECK ( d.Loadouts ().empty () );
    d.Submit ( "run password breaker, trace tracker" );
    d.Submit ( "cpu password breaker 80" );
    d.Submit ( "loadout save bank" );
    CHECK ( d.Loadouts ().size () == 1 && d.Loadouts () [0].progs.size () == 2 && d.Loadouts () [0].cpu.size () == 1 );
    d.Submit ( "stop trace tracker" );
    d.Submit ( "cpu off" );
    d.Submit ( "loadout bank" );
    CHECK ( h.Count ( "Trace_Tracker" ) == 1 && h.Count ( "Password_Breaker" ) == 1 && h.Share ( "Password_Breaker" ) == 0.80 );
    CHECK ( Has ( Last ( d ), "1 started, 1 already" ) );
    d.Submit ( "loadouts" );
    d.Submit ( "loadout nope" );
    CHECK ( Has ( Last ( d ), "no loadout" ) );

    // save round trip
    d.Submit ( "macro again: run decrypter; disconnect" );
    d.Submit ( "when trace imminent do disconnect" );
    d.Submit ( "name vox" );
    d.Submit ( "quiet" );
    FILE *f = tmpfile ();
    CHECK ( f != NULL );
    if ( !f ) return;
    d.Save ( f );
    long size = ftell ( f );
    rewind ( f );
    Daemon e;
    e.SetHost ( &h );
    CHECK ( e.Load ( f, 1 ) && ftell ( f ) == size );
    CHECK ( e.Name () == "VOX" && e.Quiet () && e.Monitoring () == d.Monitoring () );
    CHECK ( e.Macros ().size () == d.Macros ().size () && e.Macros ().back ().steps.size () == 2 );
    CHECK ( e.Rules ().size () == d.Rules ().size () && e.Rules ().back ().event == DEV_TRACE_IMMINENT );
    CHECK ( e.Loadouts ().size () == 1 && e.Loadouts () [0].progs [0].version == d.Loadouts () [0].progs [0].version );
    CHECK ( e.CpuHold ().size () == 1 && e.CpuHold () [0].percent == 80 );
    CHECK ( e.LineCount () == RI_DAEMON_LINES_SAVED && e.Unread () == 0 );
    CHECK ( e.Line ( e.LineCount () - 1 ).text == d.Line ( d.LineCount () - 1 ).text );

    // a truncated block fails cleanly
    rewind ( f );
    FILE *g = tmpfile ();
    if ( g ) {
        char buf [64];
        size_t got = fread ( buf, 1, 40, f );
        fwrite ( buf, 1, got, g );
        rewind ( g );
        Daemon bad;
        CHECK ( !bad.Load ( g, 1 ) );
        fclose ( g );
    }
    fclose ( f );

    // after a load in the middle of a trace nothing fires until the next one
    h.connected = true; h.trace.active = true; h.trace.imminent = true;
    e.Tick ( 1 ); e.Tick ( 2 );
    CHECK ( h.connected );
}

static void TestVoice ()
{
    for ( int ev = 0; ev < DVE_COUNT; ++ev ) {
        CHECK ( DaemonVoiceCount ( ev ) >= 1 );
        for ( int i = 0; i < DaemonVoiceCount ( ev ); ++i ) {
            const DaemonVoiceLine *l = DaemonVoiceGet ( ev, i );
            CHECK ( l && l->key && l->english && strncmp ( l->key, "reimagined.c3ai.voice.", 22 ) == 0 );
            for ( int k = 0; k < i; ++k ) CHECK ( strcmp ( DaemonVoiceGet ( ev, k )->key, l->key ) != 0 );
        }
    }
    CHECK ( DaemonVoiceGet ( DVE_IDLE, 999 ) == NULL );

    FakeHost h;
    Daemon d;
    d.SetHost ( &h );
    d.Tick ( 1000 );
    d.Voice ( DVE_CONNECT, "Uplink Test Machine" );
    CHECK ( d.LineCount () == 1 && Has ( Last ( d ), "Uplink Test Machine" ) );
    d.Voice ( DVE_IDLE );                               // rate limited
    CHECK ( d.LineCount () == 1 );
    d.Tick ( 1030 );
    d.Voice ( DVE_CONNECT, "A" );
    d.Tick ( 1060 );
    d.Voice ( DVE_CONNECT, "A" );
    CHECK ( d.LineCount () == 3 && d.Line ( 1 ).text != d.Line ( 2 ).text );     // round robin
    d.Submit ( "quiet" );
    d.Tick ( 1100 );
    int n = d.LineCount ();
    d.Voice ( DVE_IDLE );
    d.Remark ( "world event" );
    CHECK ( d.LineCount () == n );
    d.Remark ( "forced", true );
    d.Voice ( DVE_UPGRADE );                            // always heard
    CHECK ( d.LineCount () == n + 2 );
    h.tier = 0;
    d.Voice ( DVE_UPGRADE );
    CHECK ( d.LineCount () == n + 2 );
}

int main ()
{
    TestLanguage ();
    TestBasic ();
    TestTraceAndCpu ();
    TestScripts ();
    TestVoice ();
    if ( g_failures ) { printf ( "%d failure(s)\n", g_failures ); return 1; }
    printf ( "ri_c3ai_tests: all passed\n" );
    return 0;
}
