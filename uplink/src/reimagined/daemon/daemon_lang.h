/*

  ReImagined: Script Daemon command language (C3-AI). Pure, unit tested.

  One order per call; DaemonSplitOrders cuts a typed line at ';' first
  (except "macro ..." and "when ...", which keep the rest of the line).
  Grammar: docs/reimagined/DAEMON.md section 3.

  */

#ifndef _included_reimagined_daemon_lang_h
#define _included_reimagined_daemon_lang_h

#include <string>
#include <vector>

enum DaemonVerb
{
    DV_NONE = 0,            // not a known verb: text holds the first word (may be a macro name)
    DV_HELP, DV_STATUS, DV_RUN, DV_STOP, DV_MONITOR, DV_CPU, DV_RECONNECT, DV_DISCONNECT,
    DV_NOTE, DV_HINT, DV_NAME, DV_QUIET, DV_CHATTY, DV_CLEAR, DV_ABORT,
    // tier 2
    DV_MACRO_DEF, DV_DO, DV_MACROS, DV_FORGET_MACRO, DV_WAIT, DV_CONNECT, DV_WHEN, DV_RULES, DV_FORGET_RULE,
    // tier 3
    DV_LOADOUT_SAVE, DV_LOADOUT, DV_LOADOUTS, DV_FORGET_LOADOUT,
    DV_COUNT
};

enum DaemonEvent
{
    DEV_NONE = 0,
    DEV_TRACE_START,
    DEV_TRACE_PERCENT,      // arg = percent 1..99
    DEV_TRACE_IMMINENT,
    DEV_CONNECTED,
    DEV_DISCONNECTED
};

enum DaemonParseError
{
    DPE_OK = 0,
    DPE_EMPTY,
    DPE_UNKNOWN,            // text = the word
    DPE_USAGE               // verb is set: show its usage line
};

struct DaemonProgArg
{
    std::string query;      // what the player typed for the program
    float       version;    // 0 = best installed
    int         percent;    // cpu only
    DaemonProgArg () : version ( 0 ), percent ( 0 ) {}
};

struct DaemonOrder
{
    DaemonVerb                 verb;
    DaemonParseError           error;
    std::string                text;        // name / note text / help topic / route name / unknown word
    std::vector<DaemonProgArg> progs;       // run, stop, cpu
    bool                       all;         // stop all
    bool                       off;         // monitor off, cpu off
    bool                       preset;      // cpu preset [<name>] (HW): text = the name, "" lists them
    int                        number;      // wait seconds, rule number
    DaemonEvent                event;       // when
    int                        eventArg;
    std::string                body;        // macro / when: the orders, ';' separated

    DaemonOrder () { Clear (); }
    void Clear ();
};

// Lower case, without spaces, '_' and '-': "Trace Tracker" == "trace_tracker".
std::string DaemonNormalize ( const std::string &s );

// A usable macro / loadout name (1..16 of a-z 0-9 _ -, lower-cased, not a verb), or "".
std::string DaemonCleanName ( const std::string &s );

std::vector<std::string> DaemonSplitOrders ( const std::string &line );

bool DaemonParse ( const std::string &order, DaemonOrder &out );

int  DaemonVerbTier ( DaemonVerb verb );            // 1..3
bool DaemonVerbScriptable ( DaemonVerb verb );      // allowed inside macros and rules
bool DaemonIsVerbWord ( const std::string &word );

// "trace 90" -> "trace 90%" etc, for listing rules (English keywords, like the grammar).
std::string DaemonEventText ( DaemonEvent event, int arg );

#endif
