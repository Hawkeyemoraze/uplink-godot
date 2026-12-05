/*

  ReImagined: Script Daemon core (C3-AI). Pure, unit tested.

  State (name, scripts, transcript), the executor, the macro queue, rules,
  trace call-outs and the CPU hold. It reaches the game only through
  DaemonHost (daemon_host.h). Design: docs/reimagined/DAEMON.md.

  Text goes through a hook (DaemonSetTextFn) so the game can plug in UT()
  while the tests run on the English defaults.

  */

#ifndef _included_reimagined_daemon_core_h
#define _included_reimagined_daemon_core_h

#include <stdio.h>

#include <deque>
#include <map>
#include <string>
#include <vector>

#include "reimagined/daemon/daemon_host.h"
#include "reimagined/daemon/daemon_lang.h"
#include "reimagined/daemon/daemon_voice.h"

#define RI_DAEMON_MACRO_STEPS       12
#define RI_DAEMON_LOADOUTS_MAX      8
#define RI_DAEMON_LOADOUT_PROGS     10
#define RI_DAEMON_MACRO_DEPTH       4
#define RI_DAEMON_QUEUE_MAX         64
#define RI_DAEMON_LINES_MAX         200     // kept in memory
#define RI_DAEMON_LINES_SAVED       40
#define RI_DAEMON_LINE_CHARS        300
#define RI_DAEMON_STEP_DELAY        0.3     // seconds between macro steps
#define RI_DAEMON_REMARK_GAP        20.0    // seconds between unprompted remarks

int RiDaemonMacroLimit ( int tier );        // 0, 0, 12, 24
int RiDaemonRuleLimit  ( int tier );        // 0, 0, 6, 12

enum { DAEMON_WHO_PLAYER = 0, DAEMON_WHO_DAEMON = 1 };

struct DaemonLine
{
    int         who;
    std::string text;
};

struct DaemonMacro
{
    std::string              name;
    std::vector<std::string> steps;
};

struct DaemonRule
{
    DaemonEvent event;
    int         arg;
    std::string body;
    bool        fired;      // per trace, not saved
};

struct DaemonCpuHold
{
    std::string name;       // software name
    int         percent;
};

struct DaemonLoadout
{
    std::string                name;
    std::vector<DaemonProgram> progs;
    std::vector<DaemonCpuHold> cpu;
};

typedef const char *(*DaemonTextFn) ( const char *key, const char *english );
void DaemonSetTextFn ( DaemonTextFn fn );       // NULL: English defaults

class Daemon
{
public:
    Daemon ();

    void Reset ();                              // new game / before load
    void SetHost ( DaemonHost *host );

    void Submit ( const std::string &line );    // the player typed this
    void Tick   ( double now );                 // seconds, monotonic; call a few times a second

    // Unprompted remarks (rate limited, dropped when quiet unless force).
    void Voice  ( int voiceEvent, const char *arg = NULL );
    void Remark ( const std::string &text, bool force = false );

    int  Tier ();
    const std::string &Name () const { return name; }
    bool Quiet () const { return quiet; }
    bool Monitoring () const { return monitor; }
    bool Busy () const { return !queue.empty (); }
    bool IntroSeen () const { return introSeen; }
    void SetIntroSeen () { introSeen = true; }

    int               LineCount () const { return (int) lines.size (); }
    const DaemonLine &Line ( int index ) const { return lines [index]; }
    int               Unread () const { return unread; }
    void              MarkRead () { unread = 0; }
    unsigned          Revision () const { return revision; }    // changes whenever the transcript does

    const std::vector<DaemonMacro>   &Macros () const { return macros; }
    const std::vector<DaemonRule>    &Rules () const { return rules; }
    const std::vector<DaemonLoadout> &Loadouts () const { return loadouts; }
    const std::vector<DaemonCpuHold> &CpuHold () const { return cpu; }

    void Save ( FILE *file ) const;
    bool Load ( FILE *file, int version );

private:
    struct QItem { std::string text; int depth; };

    void AddLine ( int who, const std::string &text );
    void Say ( const std::string &text );
    void Pump ();
    bool Execute ( const std::string &order, int depth );
    bool ValidateScript ( const std::string &body, std::vector<std::string> &steps, int tier, bool allowMacroName );

    bool Resolve ( const std::string &query, const std::vector<std::string> &names, std::string &out, bool running );
    void ApplyCpu ();
    void ReleaseAllCpu ();
    void FireRules ( DaemonEvent event, const DaemonTrace &trace );
    void TraceCallouts ( const DaemonTrace &trace );

    bool DoRun ( const DaemonOrder &o );
    bool DoStop ( const DaemonOrder &o );
    bool DoCpu ( const DaemonOrder &o );
    bool DoMacroDef ( const DaemonOrder &o, int tier );
    bool DoWhen ( const DaemonOrder &o, int tier );
    bool DoLoadoutSave ( const DaemonOrder &o );
    bool DoLoadout ( const DaemonOrder &o );
    void DoStatus ( int tier );
    void DoHelp ( const DaemonOrder &o, int tier );

    DaemonHost *host;

    std::string name;
    bool quiet;
    bool monitor;
    bool introSeen;

    std::vector<DaemonCpuHold> cpu;
    std::map<int, int>         held;        // pid -> percent currently pinned
    std::vector<DaemonMacro>   macros;
    std::vector<DaemonRule>    rules;
    std::vector<DaemonLoadout> loadouts;
    int voiceNext [DVE_COUNT];

    std::vector<DaemonLine> lines;
    int      unread;
    unsigned revision;

    std::deque<QItem> queue;
    double now;
    double nextStep;
    double lastRemark;
    double lastCpuCheck;

    bool primed;
    bool wasConnected;
    bool wasTrace;
    bool wasTraced;
    int  calloutLevel;      // index of the next percentage to call out
    bool calledImminent;
};

Daemon &RiDaemon ();

#endif
