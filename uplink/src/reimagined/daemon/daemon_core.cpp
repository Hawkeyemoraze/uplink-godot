// ReImagined: Script Daemon core (C3-AI). See daemon_core.h.

#include "reimagined/daemon/daemon_core.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

// ---- text -------------------------------------------------------------------

static DaemonTextFn g_textFn = NULL;

void DaemonSetTextFn ( DaemonTextFn fn ) { g_textFn = fn; }

static const char *Text ( const char *key, const char *english )
{
    return g_textFn ? g_textFn ( key, english ) : english;
}

#define T(id, english) Text ( "reimagined.c3ai." id, english )

// {1} {2} {3} placeholders, like UtFormat.
static std::string F ( const char *tmpl, const std::string &a = std::string (), const std::string &b = std::string (),
                       const std::string &c = std::string () )
{
    std::string out;
    for ( const char *p = tmpl; *p; ++p ) {
        if ( p [0] == '{' && p [1] >= '1' && p [1] <= '3' && p [2] == '}' ) {
            out += ( p [1] == '1' ) ? a : ( p [1] == '2' ) ? b : c;
            p += 2;
        }
        else out += *p;
    }
    return out;
}

static std::string Num ( int n )
{
    char buf [24];
    snprintf ( buf, sizeof ( buf ), "%d", n );
    return buf;
}

static std::string Ver ( float v )
{
    char buf [24];
    snprintf ( buf, sizeof ( buf ), "%.1f", v );
    return buf;
}

static std::string Pretty ( const std::string &software )       // "Trace_Tracker" -> "Trace Tracker"
{
    std::string out ( software );
    for ( size_t i = 0; i < out.size (); ++i ) if ( out [i] == '_' ) out [i] = ' ';
    return out;
}

static bool SameVersion ( float a, float b ) { return a - b < 0.01f && b - a < 0.01f; }

int RiDaemonMacroLimit ( int tier ) { return tier >= 3 ? 24 : tier == 2 ? 12 : 0; }
int RiDaemonRuleLimit  ( int tier ) { return tier >= 3 ? 12 : tier == 2 ? 6 : 0; }

static const int kCallouts [] = { 25, 50, 75, 90 };
#define NUM_CALLOUTS 4

// ---- life cycle -------------------------------------------------------------

Daemon::Daemon () : host ( NULL ) { Reset (); }

Daemon &RiDaemon ()
{
    static Daemon daemon;
    return daemon;
}

void Daemon::Reset ()
{
    name = "DAEMON";
    quiet = false;
    monitor = false;
    introSeen = false;
    cpu.clear ();
    held.clear ();
    macros.clear ();
    rules.clear ();
    loadouts.clear ();
    for ( int i = 0; i < DVE_COUNT; ++i ) voiceNext [i] = 0;
    lines.clear ();
    unread = 0;
    revision = 0;
    queue.clear ();
    now = 0;
    nextStep = 0;
    lastRemark = -1000;
    lastCpuCheck = -1000;
    primed = false;
    wasConnected = false;
    wasTrace = false;
    wasTraced = false;
    calloutLevel = 0;
    calledImminent = false;
}

void Daemon::SetHost ( DaemonHost *newhost ) { host = newhost; }

int Daemon::Tier ()
{
    if ( !host ) return 0;
    int t = host->Tier ();
    return t < 0 ? 0 : t > 3 ? 3 : t;
}

// ---- transcript -------------------------------------------------------------

void Daemon::AddLine ( int who, const std::string &text )
{
    DaemonLine line;
    line.who = who;
    line.text = text.substr ( 0, RI_DAEMON_LINE_CHARS );
    for ( size_t i = 0; i < line.text.size (); ++i )
        if ( (unsigned char) line.text [i] < 32 ) line.text [i] = ' ';
    lines.push_back ( line );
    if ( lines.size () > RI_DAEMON_LINES_MAX ) lines.erase ( lines.begin (), lines.begin () + ( lines.size () - RI_DAEMON_LINES_MAX ) );
    if ( who == DAEMON_WHO_DAEMON ) ++unread;
    ++revision;
}

void Daemon::Say ( const std::string &text ) { AddLine ( DAEMON_WHO_DAEMON, text ); }

void Daemon::Remark ( const std::string &text, bool force )
{
    if ( text.empty () || Tier () == 0 ) return;
    if ( !force ) {
        if ( quiet ) return;
        if ( now - lastRemark < RI_DAEMON_REMARK_GAP ) return;
    }
    lastRemark = now;
    Say ( text );
}

void Daemon::Voice ( int event, const char *arg )
{
    if ( event < 0 || event >= DVE_COUNT ) return;
    int count = DaemonVoiceCount ( event );
    if ( count == 0 || Tier () == 0 ) return;
    bool force = ( event == DVE_FIRST_RUN || event == DVE_UPGRADE );
    if ( !force && ( quiet || now - lastRemark < RI_DAEMON_REMARK_GAP ) ) return;   // do not burn a variant
    const DaemonVoiceLine *line = DaemonVoiceGet ( event, voiceNext [event] % count );
    voiceNext [event] = ( voiceNext [event] + 1 ) % count;
    Remark ( F ( Text ( line->key, line->english ), arg ? arg : "" ), force );
}

// ---- input ------------------------------------------------------------------

void Daemon::Submit ( const std::string &typed )
{
    std::string line = typed.substr ( 0, RI_DAEMON_LINE_CHARS );
    size_t b = line.find_first_not_of ( " \t\r\n" );
    if ( b == std::string::npos ) return;
    line = line.substr ( b, line.find_last_not_of ( " \t\r\n" ) - b + 1 );

    AddLine ( DAEMON_WHO_PLAYER, line );

    if ( Tier () == 0 ) {
        Say ( T ( "not_installed", "(no response. the Script Daemon is not in memory.)" ) );
        return;
    }

    std::vector<std::string> orders = DaemonSplitOrders ( line );

    // abort is handled at once, even while a macro is waiting
    if ( !orders.empty () ) {
        DaemonOrder first;
        if ( DaemonParse ( orders [0], first ) && first.verb == DV_ABORT ) {
            if ( queue.empty () ) Say ( T ( "abort_nothing", "nothing is queued." ) );
            else { queue.clear (); Say ( T ( "aborted", "queue dropped. standing by." ) ); }
            nextStep = now;
            return;
        }
    }

    if ( queue.size () + orders.size () > RI_DAEMON_QUEUE_MAX ) {
        Say ( T ( "queue_full", "too many orders queued. say abort, or wait." ) );
        return;
    }
    for ( size_t i = 0; i < orders.size (); ++i ) {
        QItem item;
        item.text = orders [i];
        item.depth = 0;
        queue.push_back ( item );
    }
    Pump ();
}

void Daemon::Pump ()
{
    int guard = 0;
    while ( !queue.empty () && now >= nextStep && guard++ < RI_DAEMON_QUEUE_MAX ) {
        QItem item = queue.front ();
        queue.pop_front ();
        if ( item.depth > 0 ) nextStep = now + RI_DAEMON_STEP_DELAY;     // before Execute: "wait" overrides it
        if ( !Execute ( item.text, item.depth ) ) {
            if ( !queue.empty () ) Say ( T ( "dropped", "stopped there. the remaining orders were dropped." ) );
            queue.clear ();
            break;
        }
    }
}

// ---- program names ----------------------------------------------------------

static std::string Initials ( const std::string &software )
{
    std::string out;
    bool start = true;
    for ( size_t i = 0; i < software.size (); ++i ) {
        char c = software [i];
        if ( c == '_' || c == ' ' || c == '-' ) { start = true; continue; }
        if ( start ) out += ( c >= 'A' && c <= 'Z' ) ? (char) ( c - 'A' + 'a' ) : c;
        start = false;
    }
    return out;
}

// names: distinct software names. Exact, then unique prefix, then unique initials. Never guesses.
bool Daemon::Resolve ( const std::string &query, const std::vector<std::string> &names, std::string &out, bool running )
{
    std::string q = DaemonNormalize ( query );
    std::vector<std::string> hits;
    for ( size_t i = 0; i < names.size (); ++i )
        if ( DaemonNormalize ( names [i] ) == q ) { out = names [i]; return true; }
    for ( size_t i = 0; i < names.size (); ++i )
        if ( DaemonNormalize ( names [i] ).compare ( 0, q.size (), q ) == 0 ) hits.push_back ( names [i] );
    if ( hits.empty () && q.size () >= 2 )
        for ( size_t i = 0; i < names.size (); ++i )
            if ( Initials ( names [i] ) == q ) hits.push_back ( names [i] );
    if ( hits.size () == 1 ) { out = hits [0]; return true; }
    if ( hits.empty () ) {
        Say ( F ( running ? T ( "not_running", "'{1}' is not running." )
                          : T ( "not_owned", "there is no '{1}' in memory." ), query ) );
        return false;
    }
    std::string list;
    for ( size_t i = 0; i < hits.size (); ++i ) { if ( i ) list += ", "; list += Pretty ( hits [i] ); }
    Say ( F ( T ( "ambiguous", "'{1}' could be: {2}. be specific. i do not guess." ), query, list ) );
    return false;
}

static std::vector<std::string> DistinctNames ( const std::vector<DaemonProgram> &owned )
{
    std::vector<std::string> names;
    for ( size_t i = 0; i < owned.size (); ++i ) {
        bool seen = false;
        for ( size_t k = 0; k < names.size (); ++k ) if ( names [k] == owned [i].name ) seen = true;
        if ( !seen ) names.push_back ( owned [i].name );
    }
    return names;
}

static std::vector<std::string> RunningNames ( const std::vector<DaemonRunning> &running )
{
    std::vector<std::string> names;
    for ( size_t i = 0; i < running.size (); ++i ) {
        bool seen = false;
        for ( size_t k = 0; k < names.size (); ++k ) if ( names [k] == running [i].name ) seen = true;
        if ( !seen ) names.push_back ( running [i].name );
    }
    return names;
}

// ---- orders -----------------------------------------------------------------

struct UsageLine { DaemonVerb verb; const char *key; const char *english; };

static const UsageLine kUsage [] = {
    { DV_HELP,          "use.help",       "help [order]" },
    { DV_STATUS,        "use.status",     "status" },
    { DV_RUN,           "use.run",        "run <program> [vN] [, <program> ...]" },
    { DV_STOP,          "use.stop",       "stop <program> | stop all" },
    { DV_MONITOR,       "use.monitor",    "monitor trace [on|off]" },
    { DV_CPU,           "use.cpu",        "cpu <program> <percent> [, ...] | cpu preset <name> | cpu off" },
    { DV_RECONNECT,     "use.reconnect",  "reconnect" },
    { DV_DISCONNECT,    "use.disconnect", "disconnect" },
    { DV_NOTE,          "use.note",       "note <text>" },
    { DV_HINT,          "use.hint",       "hint" },
    { DV_NAME,          "use.name",       "name <new name>" },
    { DV_QUIET,         "use.quiet",      "quiet | chatty" },
    { DV_CLEAR,         "use.clear",      "clear" },
    { DV_ABORT,         "use.abort",      "abort" },
    { DV_MACRO_DEF,     "use.macro",      "macro <name>: <order>; <order>; ..." },
    { DV_DO,            "use.do",         "do <macro>" },
    { DV_MACROS,        "use.macros",     "macros | forget macro <name>" },
    { DV_FORGET_MACRO,  "use.forget",     "forget macro <name> | forget rule <n> | forget loadout <name>" },
    { DV_WAIT,          "use.wait",       "wait <seconds 1-60>" },
    { DV_CONNECT,       "use.connect",    "connect <saved route name>" },
    { DV_WHEN,          "use.when",       "when trace starts|trace <percent>|trace imminent|connected|disconnected do <order>" },
    { DV_RULES,         "use.rules",      "rules | forget rule <n>" },
    { DV_FORGET_RULE,   "use.forget",     "forget macro <name> | forget rule <n> | forget loadout <name>" },
    { DV_LOADOUT_SAVE,  "use.loadout",    "loadout save <name> | loadout <name>" },
    { DV_LOADOUT,       "use.loadout",    "loadout save <name> | loadout <name>" },
    { DV_LOADOUTS,      "use.loadouts",   "loadouts | forget loadout <name>" },
    { DV_FORGET_LOADOUT,"use.forget",     "forget macro <name> | forget rule <n> | forget loadout <name>" },
    { DV_NONE, NULL, NULL }
};

static std::string UsageOf ( DaemonVerb verb )
{
    for ( int i = 0; kUsage [i].key; ++i )
        if ( kUsage [i].verb == verb ) {
            std::string key = std::string ( "reimagined.c3ai." ) + kUsage [i].key;
            return Text ( key.c_str (), kUsage [i].english );
        }
    return std::string ();
}

static const char *TierName ( int tier )
{
    if ( tier >= 3 ) return T ( "tier3", "Loadouts" );
    if ( tier == 2 ) return T ( "tier2", "Automation" );
    return T ( "tier1", "Basic" );
}

bool Daemon::Execute ( const std::string &text, int depth )
{
    int tier = Tier ();
    if ( tier == 0 || !host ) return false;

    DaemonOrder o;
    if ( !DaemonParse ( text, o ) ) {
        if ( o.error == DPE_EMPTY ) return true;
        if ( o.error == DPE_USAGE ) {
            Say ( F ( T ( "usage", "usage: {1}" ), UsageOf ( o.verb ) ) );
            return false;
        }
        // a bare macro name runs the macro
        if ( tier >= 2 && text.find ( ' ' ) == std::string::npos ) {
            for ( size_t i = 0; i < macros.size (); ++i )
                if ( macros [i].name == o.text ) return Execute ( "do " + o.text, depth );
        }
        Say ( F ( T ( "unknown", "'{1}' is not an order i know. type help." ), o.text ) );
        return false;
    }

    if ( DaemonVerbTier ( o.verb ) > tier ) {
        Say ( F ( T ( "need_tier", "that needs the {1} upgrade (Script Daemon v{2}.0). i am v{3}.0." ),
                  TierName ( DaemonVerbTier ( o.verb ) ), Num ( DaemonVerbTier ( o.verb ) ), Num ( tier ) ) );
        return false;
    }
    if ( depth > 0 && !DaemonVerbScriptable ( o.verb ) ) {
        Say ( F ( T ( "not_scriptable", "'{1}' cannot be used inside a macro or a rule." ), text ) );
        return false;
    }

    switch ( o.verb ) {

        case DV_HELP:   DoHelp ( o, tier ); return true;
        case DV_STATUS: DoStatus ( tier ); return true;
        case DV_RUN:    return DoRun ( o );
        case DV_STOP:   return DoStop ( o );
        case DV_CPU:    return DoCpu ( o );

        case DV_MONITOR: {
            if ( o.off ) {
                monitor = false;
                Say ( T ( "monitor_off", "trace monitor off." ) );
                return true;
            }
            DaemonTrace tr = host->Trace ();
            if ( tr.tracker <= 0 ) {
                Say ( T ( "monitor_blind", "no Trace Tracker in memory. i am blind without one." ) );
                return false;
            }
            monitor = true;
            if ( tr.tracker == 1 )      Say ( T ( "monitor_on1", "watching for traces. your tracker is v1: i can tell you when one begins and when it is nearly done." ) );
            else if ( tr.tracker == 2 ) Say ( T ( "monitor_on2", "watching for traces. tracker v2: i will call out the percentage." ) );
            else                        Say ( T ( "monitor_on3", "watching for traces. i will call out the percentage and the seconds left." ) );
            return true;
        }

        case DV_RECONNECT: {
            if ( host->Connected () ) { Say ( T ( "already_connected", "already connected. disconnect first." ) ); return false; }
            std::string err;
            if ( !host->ReconnectLast ( err ) ) {
                Say ( err.empty () ? std::string ( T ( "no_last_route", "there is no last route to redial." ) ) : err );
                return false;
            }
            Say ( T ( "reconnecting", "redialling your last route." ) );
            return true;
        }

        case DV_CONNECT: {
            if ( host->Connected () ) { Say ( T ( "already_connected", "already connected. disconnect first." ) ); return false; }
            std::string err;
            if ( !host->ConnectRoute ( o.text.c_str (), err ) ) {
                Say ( err.empty () ? F ( T ( "no_route", "you have not saved a route named '{1}'." ), o.text ) : err );
                return false;
            }
            Say ( F ( T ( "connecting", "dialling your route '{1}'." ), o.text ) );
            return true;
        }

        case DV_DISCONNECT:
            if ( !host->Connected () ) { Say ( T ( "not_connected", "not connected." ) ); return true; }
            host->Disconnect ();
            Say ( T ( "disconnected", "disconnected." ) );
            return true;

        case DV_NOTE:
            if ( !host->AddNote ( o.text.c_str () ) ) { Say ( T ( "note_full", "the general notes page is full." ) ); return false; }
            Say ( T ( "noted", "noted." ) );
            return true;

        case DV_HINT: {
            std::string hint = host->Hint ();
            Say ( hint.empty () ? std::string ( T ( "no_hint", "no contract in focus. open a mission, then ask again." ) ) : hint );
            return true;
        }

        case DV_NAME: {
            std::string n;
            for ( size_t i = 0; i < o.text.size (); ++i ) {
                char c = o.text [i];
                if ( c >= 'a' && c <= 'z' ) c = (char) ( c - 'a' + 'A' );
                if ( ( c >= 'A' && c <= 'Z' ) || ( c >= '0' && c <= '9' ) ) n += c;
                else { n.clear (); break; }
            }
            if ( n.size () < 2 || n.size () > 12 ) {
                Say ( T ( "bad_name", "a name is 2 to 12 letters or digits." ) );
                return false;
            }
            name = n;
            Say ( F ( T ( "renamed", "i answer to {1} now." ), name ) );
            return true;
        }

        case DV_QUIET:
            quiet = true;
            Say ( T ( "quiet", "understood. orders and trace warnings only." ) );
            return true;

        case DV_CHATTY:
            quiet = false;
            Say ( T ( "chatty", "commentary restored. you may regret this." ) );
            return true;

        case DV_CLEAR:
            lines.clear ();
            unread = 0;
            ++revision;
            return true;

        case DV_ABORT:      // only reached from inside a typed chain: nothing left to drop
            return true;

        case DV_MACRO_DEF: return DoMacroDef ( o, tier );

        case DV_DO: {
            for ( size_t i = 0; i < macros.size (); ++i ) {
                if ( macros [i].name != o.text ) continue;
                if ( depth >= RI_DAEMON_MACRO_DEPTH ) {
                    Say ( T ( "too_deep", "macros nested too deep. stopping." ) );
                    return false;
                }
                if ( queue.size () + macros [i].steps.size () > RI_DAEMON_QUEUE_MAX ) {
                    Say ( T ( "queue_full", "too many orders queued. say abort, or wait." ) );
                    return false;
                }
                for ( size_t k = macros [i].steps.size (); k > 0; --k ) {
                    QItem item;
                    item.text = macros [i].steps [k - 1];
                    item.depth = depth + 1;
                    queue.push_front ( item );
                }
                Say ( F ( T ( "macro_run", "macro '{1}': {2} step(s)." ), o.text, Num ( (int) macros [i].steps.size () ) ) );
                return true;
            }
            Say ( F ( T ( "no_macro", "there is no macro '{1}'." ), o.text ) );
            return false;
        }

        case DV_MACROS:
            if ( macros.empty () ) Say ( T ( "no_macros", "no macros stored. macro <name>: <order>; <order>" ) );
            for ( size_t i = 0; i < macros.size (); ++i ) {
                std::string body;
                for ( size_t k = 0; k < macros [i].steps.size (); ++k ) { if ( k ) body += "; "; body += macros [i].steps [k]; }
                Say ( macros [i].name + ": " + body );
            }
            return true;

        case DV_FORGET_MACRO:
            for ( size_t i = 0; i < macros.size (); ++i )
                if ( macros [i].name == o.text ) {
                    macros.erase ( macros.begin () + i );
                    Say ( F ( T ( "macro_forgotten", "macro '{1}' forgotten." ), o.text ) );
                    return true;
                }
            Say ( F ( T ( "no_macro", "there is no macro '{1}'." ), o.text ) );
            return false;

        case DV_WAIT:
            nextStep = now + o.number;
            return true;

        case DV_WHEN: return DoWhen ( o, tier );

        case DV_RULES:
            if ( rules.empty () ) Say ( T ( "no_rules", "no rules stored. when <event> do <order>" ) );
            for ( size_t i = 0; i < rules.size (); ++i )
                Say ( F ( T ( "rule_line", "rule {1}: when {2} do {3}" ), Num ( (int) i + 1 ),
                          DaemonEventText ( rules [i].event, rules [i].arg ), rules [i].body ) );
            return true;

        case DV_FORGET_RULE:
            if ( o.number < 1 || o.number > (int) rules.size () ) {
                Say ( F ( T ( "no_rule", "there is no rule {1}." ), Num ( o.number ) ) );
                return false;
            }
            rules.erase ( rules.begin () + ( o.number - 1 ) );
            Say ( F ( T ( "rule_forgotten", "rule {1} forgotten. the others have moved up." ), Num ( o.number ) ) );
            return true;

        case DV_LOADOUT_SAVE: return DoLoadoutSave ( o );
        case DV_LOADOUT:      return DoLoadout ( o );

        case DV_LOADOUTS:
            if ( loadouts.empty () ) Say ( T ( "no_loadouts", "no loadouts stored. start your programs, then: loadout save <name>" ) );
            for ( size_t i = 0; i < loadouts.size (); ++i ) {
                std::string body;
                for ( size_t k = 0; k < loadouts [i].progs.size (); ++k ) {
                    if ( k ) body += ", ";
                    body += Pretty ( loadouts [i].progs [k].name ) + " v" + Ver ( loadouts [i].progs [k].version );
                }
                for ( size_t k = 0; k < loadouts [i].cpu.size (); ++k )
                    body += ( k ? ", " : " | cpu " ) + Pretty ( loadouts [i].cpu [k].name ) + " " + Num ( loadouts [i].cpu [k].percent ) + "%";
                Say ( loadouts [i].name + ": " + body );
            }
            return true;

        case DV_FORGET_LOADOUT:
            for ( size_t i = 0; i < loadouts.size (); ++i )
                if ( loadouts [i].name == o.text ) {
                    loadouts.erase ( loadouts.begin () + i );
                    Say ( F ( T ( "loadout_forgotten", "loadout '{1}' forgotten." ), o.text ) );
                    return true;
                }
            Say ( F ( T ( "no_loadout", "there is no loadout '{1}'." ), o.text ) );
            return false;

        default:
            break;
    }
    return false;
}

bool Daemon::DoRun ( const DaemonOrder &o )
{
    std::vector<DaemonProgram> owned;
    host->OwnedSoftware ( owned );
    std::vector<std::string> names = DistinctNames ( owned );

    for ( size_t i = 0; i < o.progs.size (); ++i ) {
        std::string sw;
        if ( !Resolve ( o.progs [i].query, names, sw, false ) ) return false;
        float version = 0;
        for ( size_t k = 0; k < owned.size (); ++k ) {
            if ( owned [k].name != sw ) continue;
            if ( o.progs [i].version > 0 ) { if ( SameVersion ( owned [k].version, o.progs [i].version ) ) version = owned [k].version; }
            else if ( owned [k].version > version ) version = owned [k].version;
        }
        if ( version <= 0 ) {
            Say ( F ( T ( "no_version", "{1} v{2} is not in memory." ), Pretty ( sw ), Ver ( o.progs [i].version ) ) );
            return false;
        }
        std::string err;
        if ( !host->Run ( sw.c_str (), version, err ) ) {
            Say ( err.empty () ? F ( T ( "run_failed", "{1} would not start." ), Pretty ( sw ) ) : err );
            return false;
        }
        Say ( F ( T ( "running", "running {1} v{2}." ), Pretty ( sw ), Ver ( version ) ) );
    }
    ApplyCpu ();
    return true;
}

bool Daemon::DoStop ( const DaemonOrder &o )
{
    std::vector<DaemonRunning> running;
    host->RunningPrograms ( running );
    int stopped = 0;

    if ( o.all ) {
        for ( size_t i = 0; i < running.size (); ++i ) if ( host->Stop ( running [i].pid ) ) ++stopped;
    }
    else {
        std::vector<std::string> names = RunningNames ( running );
        std::vector<std::string> targets;
        for ( size_t i = 0; i < o.progs.size (); ++i ) {
            std::string sw;
            if ( !Resolve ( o.progs [i].query, names, sw, true ) ) return false;
            targets.push_back ( sw );
        }
        for ( size_t i = 0; i < running.size (); ++i )
            for ( size_t k = 0; k < targets.size (); ++k )
                if ( running [i].name == targets [k] && host->Stop ( running [i].pid ) ) { ++stopped; break; }
    }
    Say ( F ( T ( "stopped", "{1} program(s) closed." ), Num ( stopped ) ) );
    return true;
}

bool Daemon::DoCpu ( const DaemonOrder &o )
{
    if ( o.preset ) {           // (HW) a saved CPU preset takes over from a dictated split
        ReleaseAllCpu ();
        cpu.clear ();
        std::string said;
        bool ok = host->CpuPreset ( o.text.c_str (), said );
        Say ( !said.empty () ? said : T ( "cpu_preset_none", "i have no cpu presets here." ) );
        return ok;
    }
    host->CpuPresetOff ();      // (HW) a dictated split (or "cpu off") ends an active preset
    if ( o.off ) {
        ReleaseAllCpu ();
        cpu.clear ();
        Say ( T ( "cpu_off", "cpu split released." ) );
        return true;
    }
    std::vector<DaemonProgram> owned;
    host->OwnedSoftware ( owned );
    std::vector<std::string> names = DistinctNames ( owned );

    std::vector<DaemonCpuHold> wanted;
    int total = 0;
    for ( size_t i = 0; i < o.progs.size (); ++i ) {
        DaemonCpuHold h;
        if ( !Resolve ( o.progs [i].query, names, h.name, false ) ) return false;
        for ( size_t k = 0; k < wanted.size (); ++k )
            if ( wanted [k].name == h.name ) {
                Say ( F ( T ( "cpu_twice", "{1} is listed twice." ), Pretty ( h.name ) ) );
                return false;
            }
        h.percent = o.progs [i].percent;
        total += h.percent;
        wanted.push_back ( h );
    }
    if ( total > 100 ) {
        Say ( F ( T ( "cpu_over", "that adds up to {1}%. there is only one cpu." ), Num ( total ) ) );
        return false;
    }
    ReleaseAllCpu ();
    cpu = wanted;
    ApplyCpu ();

    std::string list;
    for ( size_t i = 0; i < cpu.size (); ++i ) { if ( i ) list += ", "; list += Pretty ( cpu [i].name ) + " " + Num ( cpu [i].percent ) + "%"; }
    Say ( F ( T ( "cpu_holding", "holding: {1}. it applies whenever they are running." ), list ) );
    return true;
}

void Daemon::ReleaseAllCpu ()
{
    if ( host )
        for ( std::map<int, int>::iterator it = held.begin (); it != held.end (); ++it ) host->ReleaseCpu ( it->first );
    held.clear ();
}

void Daemon::ApplyCpu ()
{
    if ( !host ) return;
    if ( cpu.empty () && held.empty () ) return;

    std::vector<DaemonRunning> running;
    host->RunningPrograms ( running );

    std::map<int, int> want;                // pid -> percent
    for ( size_t i = 0; i < cpu.size (); ++i ) {
        int pid = -1;
        for ( size_t k = 0; k < running.size (); ++k )
            if ( running [k].name == cpu [i].name && ( pid == -1 || running [k].pid < pid ) ) pid = running [k].pid;
        if ( pid != -1 ) want [pid] = cpu [i].percent;
    }

    for ( std::map<int, int>::iterator it = held.begin (); it != held.end (); ) {
        if ( want.find ( it->first ) == want.end () ) {
            bool alive = false;
            for ( size_t k = 0; k < running.size (); ++k ) if ( running [k].pid == it->first ) alive = true;
            if ( alive ) host->ReleaseCpu ( it->first );
            held.erase ( it++ );
        }
        else ++it;
    }
    for ( std::map<int, int>::iterator it = want.begin (); it != want.end (); ++it ) {
        std::map<int, int>::iterator h = held.find ( it->first );
        if ( h != held.end () && h->second == it->second ) continue;
        if ( host->HoldCpu ( it->first, it->second / 100.0 ) ) held [it->first] = it->second;
    }
}

// Checks every step of a macro or rule body. steps gets the cleaned orders.
bool Daemon::ValidateScript ( const std::string &body, std::vector<std::string> &steps, int tier, bool allowMacroName )
{
    steps = DaemonSplitOrders ( body );
    if ( steps.empty () ) return false;
    if ( steps.size () > RI_DAEMON_MACRO_STEPS ) {
        Say ( F ( T ( "too_many_steps", "that is {1} steps. the limit is {2}." ), Num ( (int) steps.size () ), Num ( RI_DAEMON_MACRO_STEPS ) ) );
        return false;
    }
    for ( size_t i = 0; i < steps.size (); ++i ) {
        DaemonOrder o;
        if ( !DaemonParse ( steps [i], o ) ) {
            if ( o.error == DPE_USAGE ) { Say ( F ( T ( "usage", "usage: {1}" ), UsageOf ( o.verb ) ) ); return false; }
            bool isMacro = false;
            if ( allowMacroName && steps [i].find ( ' ' ) == std::string::npos )
                for ( size_t k = 0; k < macros.size (); ++k ) if ( macros [k].name == o.text ) isMacro = true;
            if ( isMacro ) continue;
            Say ( F ( T ( "unknown", "'{1}' is not an order i know. type help." ), o.text ) );
            return false;
        }
        if ( !DaemonVerbScriptable ( o.verb ) ) {
            Say ( F ( T ( "not_scriptable", "'{1}' cannot be used inside a macro or a rule." ), steps [i] ) );
            return false;
        }
        if ( DaemonVerbTier ( o.verb ) > tier ) {
            Say ( F ( T ( "need_tier", "that needs the {1} upgrade (Script Daemon v{2}.0). i am v{3}.0." ),
                      TierName ( DaemonVerbTier ( o.verb ) ), Num ( DaemonVerbTier ( o.verb ) ), Num ( tier ) ) );
            return false;
        }
    }
    return true;
}

bool Daemon::DoMacroDef ( const DaemonOrder &o, int tier )
{
    std::vector<std::string> steps;
    if ( !ValidateScript ( o.body, steps, tier, true ) ) return false;

    for ( size_t i = 0; i < macros.size (); ++i )
        if ( macros [i].name == o.text ) {
            macros [i].steps = steps;
            Say ( F ( T ( "macro_replaced", "macro '{1}' replaced: {2} step(s)." ), o.text, Num ( (int) steps.size () ) ) );
            return true;
        }
    if ( (int) macros.size () >= RiDaemonMacroLimit ( tier ) ) {
        Say ( F ( T ( "macros_full", "i can hold {1} macros at this tier. forget one first." ), Num ( RiDaemonMacroLimit ( tier ) ) ) );
        return false;
    }
    DaemonMacro m;
    m.name = o.text;
    m.steps = steps;
    macros.push_back ( m );
    Say ( F ( T ( "macro_stored", "macro '{1}' stored: {2} step(s). say '{1}' to run it." ), o.text, Num ( (int) steps.size () ) ) );
    return true;
}

bool Daemon::DoWhen ( const DaemonOrder &o, int tier )
{
    std::vector<std::string> steps;
    if ( !ValidateScript ( o.body, steps, tier, true ) ) return false;
    if ( (int) rules.size () >= RiDaemonRuleLimit ( tier ) ) {
        Say ( F ( T ( "rules_full", "i can hold {1} rules at this tier. forget one first." ), Num ( RiDaemonRuleLimit ( tier ) ) ) );
        return false;
    }
    DaemonRule r;
    r.event = o.event;
    r.arg = o.eventArg;
    r.fired = true;         // armed from the next trace on, never in the middle of this one
    for ( size_t i = 0; i < steps.size (); ++i ) { if ( i ) r.body += "; "; r.body += steps [i]; }
    rules.push_back ( r );
    Say ( F ( T ( "rule_stored", "rule {1} stored: when {2} do {3}" ), Num ( (int) rules.size () ),
              DaemonEventText ( r.event, r.arg ), r.body ) );
    if ( r.event == DEV_TRACE_PERCENT && host->Trace ().tracker < 2 )
        Say ( T ( "rule_needs_tracker", "warning: i need Trace Tracker v2 or better to see percentages. until then this rule sleeps." ) );
    if ( ( r.event == DEV_TRACE_START || r.event == DEV_TRACE_IMMINENT ) && host->Trace ().tracker < 1 )
        Say ( T ( "rule_needs_tracker1", "warning: i need a Trace Tracker in memory to see traces. until then this rule sleeps." ) );
    return true;
}

bool Daemon::DoLoadoutSave ( const DaemonOrder &o )
{
    std::vector<DaemonRunning> running;
    host->RunningPrograms ( running );

    DaemonLoadout lo;
    lo.name = o.text;
    for ( size_t i = 0; i < running.size () && lo.progs.size () < RI_DAEMON_LOADOUT_PROGS; ++i ) {
        bool seen = false;
        for ( size_t k = 0; k < lo.progs.size (); ++k ) if ( lo.progs [k].name == running [i].name ) seen = true;
        if ( seen ) continue;
        DaemonProgram p;
        p.name = running [i].name;
        p.version = running [i].version;
        lo.progs.push_back ( p );
    }
    if ( lo.progs.empty () ) {
        Say ( T ( "loadout_empty", "nothing is running. start the programs first, then save." ) );
        return false;
    }
    lo.cpu = cpu;

    bool replaced = false;
    for ( size_t i = 0; i < loadouts.size (); ++i )
        if ( loadouts [i].name == lo.name ) { loadouts [i] = lo; replaced = true; }
    if ( !replaced ) {
        if ( loadouts.size () >= RI_DAEMON_LOADOUTS_MAX ) {
            Say ( F ( T ( "loadouts_full", "i can hold {1} loadouts. forget one first." ), Num ( RI_DAEMON_LOADOUTS_MAX ) ) );
            return false;
        }
        loadouts.push_back ( lo );
    }
    Say ( F ( T ( "loadout_saved", "loadout '{1}' saved: {2} program(s), {3} cpu hold(s)." ), lo.name,
              Num ( (int) lo.progs.size () ), Num ( (int) lo.cpu.size () ) ) );
    return true;
}

bool Daemon::DoLoadout ( const DaemonOrder &o )
{
    const DaemonLoadout *lo = NULL;
    for ( size_t i = 0; i < loadouts.size (); ++i ) if ( loadouts [i].name == o.text ) lo = &loadouts [i];
    if ( !lo ) {
        Say ( F ( T ( "no_loadout", "there is no loadout '{1}'." ), o.text ) );
        return false;
    }
    DaemonLoadout copy = *lo;

    std::vector<DaemonProgram> owned;
    host->OwnedSoftware ( owned );
    std::vector<DaemonRunning> running;
    host->RunningPrograms ( running );

    int started = 0, already = 0;
    for ( size_t i = 0; i < copy.progs.size (); ++i ) {
        bool isRunning = false;
        for ( size_t k = 0; k < running.size (); ++k ) if ( running [k].name == copy.progs [i].name ) isRunning = true;
        if ( isRunning ) { ++already; continue; }
        bool have = false;
        for ( size_t k = 0; k < owned.size (); ++k )
            if ( owned [k].name == copy.progs [i].name && SameVersion ( owned [k].version, copy.progs [i].version ) ) have = true;
        if ( !have ) {
            Say ( F ( T ( "no_version", "{1} v{2} is not in memory." ), Pretty ( copy.progs [i].name ), Ver ( copy.progs [i].version ) ) );
            return false;
        }
        std::string err;
        if ( !host->Run ( copy.progs [i].name.c_str (), copy.progs [i].version, err ) ) {
            Say ( err.empty () ? F ( T ( "run_failed", "{1} would not start." ), Pretty ( copy.progs [i].name ) ) : err );
            return false;
        }
        ++started;
    }
    if ( !copy.cpu.empty () ) {
        ReleaseAllCpu ();
        cpu = copy.cpu;
    }
    ApplyCpu ();
    Say ( F ( T ( "loadout_loaded", "loadout '{1}': {2} started, {3} already running." ), copy.name, Num ( started ), Num ( already ) ) );
    return true;
}

void Daemon::DoStatus ( int tier )
{
    Say ( F ( T ( "status_tier", "{1}: Script Daemon v{2}.0 ({3})." ), name, Num ( tier ), TierName ( tier ) ) );

    std::vector<DaemonRunning> running;
    host->RunningPrograms ( running );
    std::string list;
    for ( size_t i = 0; i < running.size (); ++i ) {
        if ( i ) list += ", ";
        list += Pretty ( running [i].name ) + " " + Num ( (int) ( running [i].share * 100 + 0.5 ) ) + "%";
    }
    Say ( running.empty () ? std::string ( T ( "status_idle", "no programs running." ) )
                           : F ( T ( "status_running", "running: {1}." ), list ) );

    DaemonTrace tr = host->Trace ();
    std::string link = host->Connected () ? T ( "status_connected", "connected" ) : T ( "status_offline", "offline" );
    std::string mon = monitor ? T ( "status_mon_on", "trace monitor on" ) : T ( "status_mon_off", "trace monitor off" );
    Say ( F ( T ( "status_link", "{1}. {2}. trace tracker: {3}." ), link, mon,
              tr.tracker > 0 ? "v" + Num ( tr.tracker ) : std::string ( T ( "status_none", "none" ) ) ) );

    if ( !cpu.empty () ) {
        std::string hold;
        for ( size_t i = 0; i < cpu.size (); ++i ) { if ( i ) hold += ", "; hold += Pretty ( cpu [i].name ) + " " + Num ( cpu [i].percent ) + "%"; }
        Say ( F ( T ( "status_cpu", "cpu hold: {1}." ), hold ) );
    }
    if ( tier >= 2 )
        Say ( F ( T ( "status_scripts", "{1} macro(s), {2} rule(s), {3} loadout(s)." ), Num ( (int) macros.size () ),
                  Num ( (int) rules.size () ), Num ( (int) loadouts.size () ) ) );
}

void Daemon::DoHelp ( const DaemonOrder &o, int tier )
{
    if ( !o.text.empty () ) {
        DaemonOrder probe;
        DaemonParse ( o.text, probe );
        std::string u = UsageOf ( probe.verb );
        if ( probe.verb == DV_NONE || u.empty () ) Say ( F ( T ( "unknown", "'{1}' is not an order i know. type help." ), o.text ) );
        else Say ( F ( T ( "usage", "usage: {1}" ), u ) );
        return;
    }
    // one short line each: the panel is narrow
    Say ( T ( "help.1", "orders i take. i do exactly what they say and nothing more:" ) );
    Say ( T ( "help.run", "run <program> [vN], ..." ) );
    Say ( T ( "help.stop", "stop <program> | stop all" ) );
    Say ( T ( "help.monitor", "monitor trace [on|off]" ) );
    Say ( T ( "help.cpu", "cpu <program> <percent>, ... | cpu off" ) );
    Say ( T ( "help.link", "reconnect | disconnect" ) );
    Say ( T ( "help.misc", "note <text> | hint | status" ) );
    Say ( T ( "help.self", "name <new name> | quiet | chatty" ) );
    Say ( T ( "help.console", "clear | abort | help <order>" ) );
    if ( tier >= 2 ) {
        Say ( T ( "help.macro", "macro <name>: <order>; <order>" ) );
        Say ( T ( "help.do", "do <name> | macros | wait <seconds>" ) );
        Say ( T ( "help.connect", "connect <saved route>" ) );
        Say ( T ( "help.when", "when <event> do <order> | rules" ) );
        Say ( T ( "help.forget", "forget macro|rule|loadout <x>" ) );
    }
    else Say ( T ( "help.locked2", "(v2.0 Automation adds macros, saved routes and when-rules.)" ) );
    if ( tier >= 3 ) Say ( T ( "help.loadout", "loadout save <name> | loadout <name> | loadouts" ) );
    else Say ( T ( "help.locked3", "(v3.0 Loadouts adds saved program loadouts.)" ) );
    Say ( T ( "help.last", "i start programs. where you point them is your business." ) );
}

// ---- tick ---------------------------------------------------------------------

void Daemon::FireRules ( DaemonEvent event, const DaemonTrace &trace )
{
    if ( Tier () < 2 ) return;
    // collect first: running a rule may add or remove nothing here, but keep it simple and safe
    std::vector<size_t> hits;
    for ( size_t i = 0; i < rules.size (); ++i ) {
        DaemonRule &r = rules [i];
        if ( r.event != event ) continue;
        if ( event == DEV_TRACE_START || event == DEV_TRACE_IMMINENT || event == DEV_TRACE_PERCENT ) {
            if ( r.fired ) continue;
            if ( event == DEV_TRACE_PERCENT && ( trace.tracker < 2 || trace.percent < r.arg ) ) continue;
            r.fired = true;
        }
        hits.push_back ( i );
    }
    // later rules go in first so that rule 1 ends up at the head of the queue
    for ( size_t h = hits.size (); h > 0; --h ) {
        const DaemonRule &r = rules [ hits [h - 1] ];
        std::vector<std::string> steps = DaemonSplitOrders ( r.body );
        if ( queue.size () + steps.size () > RI_DAEMON_QUEUE_MAX ) continue;
        for ( size_t k = steps.size (); k > 0; --k ) {
            QItem item;
            item.text = steps [k - 1];
            item.depth = 1;
            queue.push_front ( item );
        }
        Say ( F ( T ( "rule_fired", "rule {1} ({2}): {3}" ), Num ( (int) hits [h - 1] + 1 ),
                  DaemonEventText ( r.event, r.arg ), r.body ) );
    }
    if ( !hits.empty () ) nextStep = now;       // a rule pre-empts a waiting macro
}

void Daemon::TraceCallouts ( const DaemonTrace &tr )
{
    if ( !monitor || tr.tracker < 1 ) return;
    if ( tr.tracker >= 2 ) {
        int level = calloutLevel;
        while ( level < NUM_CALLOUTS && tr.percent >= kCallouts [level] ) ++level;
        if ( level > calloutLevel ) {
            calloutLevel = level;
            if ( tr.tracker >= 3 )
                Say ( F ( T ( "trace_pct_secs", "trace at {1}%. about {2} seconds left." ), Num ( tr.percent ), Num ( tr.seconds ) ) );
            else
                Say ( F ( T ( "trace_pct", "trace at {1}%." ), Num ( tr.percent ) ) );
        }
    }
    if ( tr.imminent && !calledImminent ) {
        calledImminent = true;
        Say ( T ( "trace_imminent", "trace imminent. they are almost on us." ) );
    }
}

void Daemon::Tick ( double newnow )
{
    now = newnow;
    if ( !host ) return;

    int tier = Tier ();
    if ( tier == 0 ) {              // uninstalled: let go of everything, keep the scripts
        if ( !held.empty () ) ReleaseAllCpu ();
        queue.clear ();
        primed = false;
        return;
    }

    bool connected = host->Connected ();
    DaemonTrace tr = host->Trace ();

    if ( !primed ) {                // first look after a load: no edges
        primed = true;
        wasConnected = connected;
        wasTrace = tr.active;
        wasTraced = tr.traced;
        calloutLevel = NUM_CALLOUTS;
        calledImminent = true;
        for ( size_t i = 0; i < rules.size (); ++i ) rules [i].fired = true;
    }

    if ( tr.active && !wasTrace ) {
        calloutLevel = 0;
        calledImminent = false;
        for ( size_t i = 0; i < rules.size (); ++i ) rules [i].fired = false;
        if ( monitor && tr.tracker >= 1 ) Say ( T ( "trace_begun", "trace begun." ) );
        else if ( !monitor ) Voice ( DVE_TRACE_UNWATCHED );
        if ( tr.tracker >= 1 ) FireRules ( DEV_TRACE_START, tr );
    }
    if ( tr.active ) {
        TraceCallouts ( tr );
        FireRules ( DEV_TRACE_PERCENT, tr );
        if ( tr.imminent && tr.tracker >= 1 ) FireRules ( DEV_TRACE_IMMINENT, tr );
    }
    if ( tr.traced && !wasTraced && monitor && tr.tracker >= 1 )
        Say ( T ( "traced", "we have been traced. whatever you were doing, stop." ) );
    if ( !tr.active && wasTrace && !tr.traced && monitor && tr.tracker >= 1 )
        Say ( T ( "trace_over", "trace dropped. we are clear." ) );

    if ( connected && !wasConnected ) FireRules ( DEV_CONNECTED, tr );
    if ( !connected && wasConnected ) FireRules ( DEV_DISCONNECTED, tr );

    wasConnected = connected;
    wasTrace = tr.active;
    wasTraced = tr.traced;

    Pump ();

    if ( now - lastCpuCheck >= 0.5 ) {
        lastCpuCheck = now;
        ApplyCpu ();
    }
}

// ---- save ---------------------------------------------------------------------

static void WriteInt ( FILE *f, int32_t v ) { fwrite ( &v, 4, 1, f ); }
static void WriteStr ( FILE *f, const std::string &s ) { WriteInt ( f, (int32_t) s.size () ); fwrite ( s.data (), 1, s.size (), f ); }
static bool ReadInt ( FILE *f, int32_t &v ) { return fread ( &v, 4, 1, f ) == 1; }
static bool ReadCount ( FILE *f, int32_t &v, int32_t max ) { return ReadInt ( f, v ) && v >= 0 && v <= max; }
static bool ReadStr ( FILE *f, std::string &s )
{
    int32_t n;
    if ( !ReadCount ( f, n, 2048 ) ) return false;
    s.assign ( (size_t) n, '\0' );
    return n == 0 || fread ( &s [0], 1, (size_t) n, f ) == (size_t) n;
}

static void WriteCpu ( FILE *f, const std::vector<DaemonCpuHold> &cpu )
{
    WriteInt ( f, (int32_t) cpu.size () );
    for ( size_t i = 0; i < cpu.size (); ++i ) { WriteStr ( f, cpu [i].name ); WriteInt ( f, cpu [i].percent ); }
}

static bool ReadCpu ( FILE *f, std::vector<DaemonCpuHold> &cpu )
{
    int32_t n;
    if ( !ReadCount ( f, n, 64 ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        DaemonCpuHold h;
        int32_t pct;
        if ( !ReadStr ( f, h.name ) || !ReadInt ( f, pct ) || pct < 1 || pct > 100 ) return false;
        h.percent = pct;
        cpu.push_back ( h );
    }
    return true;
}

void Daemon::Save ( FILE *f ) const
{
    WriteStr ( f, name );
    WriteInt ( f, quiet ? 1 : 0 );
    WriteInt ( f, monitor ? 1 : 0 );
    WriteInt ( f, introSeen ? 1 : 0 );
    WriteCpu ( f, cpu );

    WriteInt ( f, (int32_t) macros.size () );
    for ( size_t i = 0; i < macros.size (); ++i ) {
        WriteStr ( f, macros [i].name );
        WriteInt ( f, (int32_t) macros [i].steps.size () );
        for ( size_t k = 0; k < macros [i].steps.size (); ++k ) WriteStr ( f, macros [i].steps [k] );
    }

    WriteInt ( f, (int32_t) rules.size () );
    for ( size_t i = 0; i < rules.size (); ++i ) {
        WriteInt ( f, (int32_t) rules [i].event );
        WriteInt ( f, rules [i].arg );
        WriteStr ( f, rules [i].body );
    }

    WriteInt ( f, (int32_t) loadouts.size () );
    for ( size_t i = 0; i < loadouts.size (); ++i ) {
        WriteStr ( f, loadouts [i].name );
        WriteInt ( f, (int32_t) loadouts [i].progs.size () );
        for ( size_t k = 0; k < loadouts [i].progs.size (); ++k ) {
            WriteStr ( f, loadouts [i].progs [k].name );
            WriteInt ( f, (int32_t) ( loadouts [i].progs [k].version * 100 + 0.5f ) );
        }
        WriteCpu ( f, loadouts [i].cpu );
    }

    WriteInt ( f, DVE_COUNT );
    for ( int i = 0; i < DVE_COUNT; ++i ) WriteInt ( f, voiceNext [i] );

    size_t first = lines.size () > RI_DAEMON_LINES_SAVED ? lines.size () - RI_DAEMON_LINES_SAVED : 0;
    WriteInt ( f, (int32_t) ( lines.size () - first ) );
    for ( size_t i = first; i < lines.size (); ++i ) { WriteInt ( f, lines [i].who ); WriteStr ( f, lines [i].text ); }
}

bool Daemon::Load ( FILE *f, int )
{
    int32_t n, a, b, c;
    std::string s;

    if ( !ReadStr ( f, s ) || s.empty () || s.size () > 12 ) return false;
    if ( !ReadInt ( f, a ) || !ReadInt ( f, b ) || !ReadInt ( f, c ) ) return false;
    name = s;
    quiet = ( a != 0 );
    monitor = ( b != 0 );
    introSeen = ( c != 0 );
    if ( !ReadCpu ( f, cpu ) ) return false;

    if ( !ReadCount ( f, n, 64 ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        DaemonMacro m;
        int32_t steps;
        if ( !ReadStr ( f, m.name ) || !ReadCount ( f, steps, RI_DAEMON_MACRO_STEPS ) ) return false;
        for ( int32_t k = 0; k < steps; ++k ) { if ( !ReadStr ( f, s ) ) return false; m.steps.push_back ( s ); }
        macros.push_back ( m );
    }

    if ( !ReadCount ( f, n, 64 ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        DaemonRule r;
        int32_t ev;
        if ( !ReadInt ( f, ev ) || ev <= DEV_NONE || ev > DEV_DISCONNECTED || !ReadInt ( f, a ) || !ReadStr ( f, r.body ) ) return false;
        r.event = (DaemonEvent) ev;
        r.arg = a;
        r.fired = true;
        rules.push_back ( r );
    }

    if ( !ReadCount ( f, n, RI_DAEMON_LOADOUTS_MAX ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        DaemonLoadout lo;
        int32_t progs;
        if ( !ReadStr ( f, lo.name ) || !ReadCount ( f, progs, RI_DAEMON_LOADOUT_PROGS ) ) return false;
        for ( int32_t k = 0; k < progs; ++k ) {
            DaemonProgram p;
            if ( !ReadStr ( f, p.name ) || !ReadInt ( f, a ) ) return false;
            p.version = a / 100.0f;
            lo.progs.push_back ( p );
        }
        if ( !ReadCpu ( f, lo.cpu ) ) return false;
        loadouts.push_back ( lo );
    }

    if ( !ReadCount ( f, n, 256 ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        if ( !ReadInt ( f, a ) ) return false;
        if ( i < DVE_COUNT && a >= 0 ) voiceNext [i] = a;
    }

    if ( !ReadCount ( f, n, RI_DAEMON_LINES_MAX ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        DaemonLine line;
        if ( !ReadInt ( f, a ) || !ReadStr ( f, line.text ) ) return false;
        line.who = ( a == DAEMON_WHO_PLAYER ) ? DAEMON_WHO_PLAYER : DAEMON_WHO_DAEMON;
        lines.push_back ( line );
    }
    unread = 0;
    ++revision;
    return true;
}
