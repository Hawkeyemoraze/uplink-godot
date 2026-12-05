/*

  ReImagined: bounce routing rules (docs/reimagined/design/BOUNCE_ROUTING.md)

  Pure rules, no game dependencies (unit tested in ri_bounce_tests). The game
  side (bounce_game.cpp) fills one RiBounceFacts per server from the world and
  asks these functions:

      knowledge   which tier a server is and whether the player may bounce through it
      quality     trace multiplier, logs, guard band, latency
      planner     RiBouncePlan: pick and order hops for a target
      outages     chances and durations; the saved table lives in RiBounceState

  Tunables come from the files in data/bounce/ (RiBounceConfig::Apply).

  */

#ifndef _included_reimagined_bouncerules_h
#define _included_reimagined_bouncerules_h

#include <stdio.h>
#include <map>
#include <string>
#include <vector>

class RiJson;

// Knowledge tiers
#define RI_BOUNCE_TIER_OPEN     0       // discovered is enough
#define RI_BOUNCE_TIER_LOGIN    1       // needs an account, a code, a remembered login or an owned node
#define RI_BOUNCE_TIER_ADMIN    2       // needs admin access or an owned node

// Owned nodes
#define RI_BOUNCE_OWN_NONE      0
#define RI_BOUNCE_OWN_BOTNET    1
#define RI_BOUNCE_OWN_BACKDOOR  2

// Why a server can't be a bounce (RiBounceCheck)
#define RI_BOUNCE_OK            0
#define RI_BOUNCE_UNKNOWN       1       // not in your links
#define RI_BOUNCE_NEEDLOGIN     2
#define RI_BOUNCE_NEEDADMIN     3
#define RI_BOUNCE_OFFLINE       4

// Logs a hop leaves
#define RI_BOUNCE_LOGS_NONE     0
#define RI_BOUNCE_LOGS_WIPEABLE 1       // kept, but you hold admin there
#define RI_BOUNCE_LOGS_KEPT     2

// Planner modes
#define RI_BOUNCE_PLAN_TRACE    0       // slowest trace
#define RI_BOUNCE_PLAN_LOGS     1       // fewest logs
#define RI_BOUNCE_PLAN_CHEAP    2       // cheapest

#define RI_BOUNCE_MAX_HOPS      28      // A4 routes hold 30 locations: gateway + 28 + target

// Vanilla computer types (world/computer/computer.h), repeated so this file stays pure.
#define RI_BOUNCE_CT_PUBLICACCESS   1
#define RI_BOUNCE_CT_INTERNAL       2
#define RI_BOUNCE_CT_MAINFRAME      4
#define RI_BOUNCE_CT_BANK           8
#define RI_BOUNCE_CT_PERSONAL       16
#define RI_BOUNCE_CT_PHONE          32
#define RI_BOUNCE_CT_LAN            64

struct RiAnonymizer
{
    std::string id;
    std::string name;
    int    hops;            // virtual hops (shown to the player)
    double hopTrace;        // each hidden hop slows a trace like this fraction of an admin bounce
    double latencyMs;
    int    dailyCost;
    int    rating;          // Uplink rating needed to rent
    RiAnonymizer () : hops ( 1 ), hopTrace ( 1.0 ), latencyMs ( 0 ), dailyCost ( 0 ), rating ( 0 ) {}
};

struct RiBounceConfig
{
    // knowledge
    std::map<int, int> tierByType;          // computer type -> tier; missing types: tierDefault
    int    tierDefault;
    int    heavyGuard;                      // total security level that makes a server Admin tier
    bool   governmentAdmin;
    std::map<std::string, int> overrides;   // ip -> tier

    // quality
    double botnetTrace, backdoorTrace;      // extra multiplier on top of admin
    int    guardBands [3];                  // light from [0], medium from [1], heavy from [2]

    // latency
    double baseMs, msPerUnit;
    double bwScaleMs, bwMinFactor;

    // outages (chances per hour, as fractions)
    double outageHour [3];                  // by tier
    double outageOwned, outageAnon, outageLiveMult;
    int    outageMinHours, outageMaxHours;
    double patchDaily;
    int    rerouteSeconds;

    // planner
    int    planHopsDefault, planMinHops;

    std::vector<RiAnonymizer> anonymizers;

    RiBounceConfig ();
    void Reset ();
    // Merges one data file; problems go to 'warnings'.
    void Apply ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings );
    const RiAnonymizer *FindAnonymizer ( const std::string &id ) const;
};

// What the game knows about one server, filled by bounce_game.cpp.
struct RiBounceFacts
{
    std::string ip;
    int    type;            // COMPUTER_TYPE_*
    bool   known;           // in the player's links
    bool   frontLogin;      // its first screen asks for a password / user id / high security
    int    guard;           // sum of its security system levels
    bool   government;      // owned by a government company
    int    access;          // Agent::HasAccount: -1 none, 1 admin, 2+ user
    bool   remembered;      // A4 has a working login for it
    int    owned;           // RI_BOUNCE_OWN_*
    bool   patched;         // logins stopped counting (section 5)
    bool   offline;
    int    x, y;            // map position
    double traceSeconds;    // TimeToTrace from the current target through this hop (0 = no target)

    RiBounceFacts () : type ( 0 ), known ( true ), frontLogin ( true ), guard ( 0 ), government ( false ),
                       access ( -1 ), remembered ( false ), owned ( RI_BOUNCE_OWN_NONE ), patched ( false ),
                       offline ( false ), x ( 0 ), y ( 0 ), traceSeconds ( 0 ) {}
};

// ---- knowledge -----------------------------------------------------------------------

int  RiBounceTier  ( const RiBounceConfig &c, const RiBounceFacts &f );
// RI_BOUNCE_OK or the reason it can't be a bounce. 'enforce' false (C6 knob off): only
// "unknown" and "offline" still apply.
int  RiBounceCheck ( const RiBounceConfig &c, const RiBounceFacts &f, bool enforce );
bool RiBounceHasLogin ( const RiBounceFacts &f );       // account, code or remembered login, not patched
bool RiBounceHasAdmin ( const RiBounceFacts &f );

// ---- quality -------------------------------------------------------------------------

// Extra multiplier this feature puts on Player::TimeToTrace for a hop (owned nodes).
double RiBounceOwnedTraceMult ( const RiBounceConfig &c, int owned );
int    RiBounceLogs      ( const RiBounceFacts &f );
int    RiBounceGuardBand ( const RiBounceConfig &c, int guard );     // 0 none .. 3 heavy

// ---- latency ---------------------------------------------------------------------------

double RiBounceHopLatency   ( const RiBounceConfig &c, int x1, int y1, int x2, int y2 );
// pts: x,y pairs from the gateway to the target.
double RiBounceRouteLatency ( const RiBounceConfig &c, const std::vector< std::pair<int,int> > &pts, double extraMs );
double RiBounceBandwidthFactor ( const RiBounceConfig &c, double latencyMs );

// ---- planner -----------------------------------------------------------------------------

struct RiBouncePlanResult
{
    std::vector<int> hops;      // indices into the candidates, gateway side first
    double traceSeconds;        // sum of the chosen hops' traceSeconds
    int    logsBack;            // hops that keep logs before the first no-log hop (from the target)
    double latencyMs;
    RiBouncePlanResult () : traceSeconds ( 0 ), logsBack ( 0 ), latencyMs ( 0 ) {}
};

// Picks up to maxHops usable candidates for 'mode' and orders them nearest-next from the
// gateway towards the target. Candidates that fail RiBounceCheck are skipped.
RiBouncePlanResult RiBouncePlan ( const RiBounceConfig &c, const std::vector<RiBounceFacts> &cands,
                                  int gx, int gy, int tx, int ty, int mode, int maxHops, bool enforce );

// Logs that lead back to the gateway: walking from the target side, the log-keeping hops
// up to the first no-log hop. All hops keep logs: every hop counts.
int RiBounceLogsBack ( const std::vector<int> &logsGatewayFirst );

// ---- outages -------------------------------------------------------------------------------

double RiBounceOutageChance ( const RiBounceConfig &c, int tier, int owned, bool live, double knob );
int    RiBounceOutageHours  ( const RiBounceConfig &c, int roll );       // roll: any non-negative number

// ---- saved state ---------------------------------------------------------------------------

struct RiBounceState
{
    std::map<std::string, long long> offlineUntil;  // ip -> absolute game minute
    std::vector<std::string> patched;
    std::string anonymizer;         // active rental id, "" = none
    int         anonPaidDay;        // game day of the last charge
    std::string liveAnon;           // anonymizer the live connection was dialled with
    std::string droppedIp;          // a hop of the live route that went down, "" = none
    long long   rerouteDeadline;    // absolute game second

    RiBounceState () { Reset (); }
    void Reset ();
    bool IsOffline ( const std::string &ip, long long minuteNow ) const;
    bool IsPatched ( const std::string &ip ) const;
    void SetPatched ( const std::string &ip, bool on );
    void Expire ( long long minuteNow );            // drops outages that ended

    void Save ( FILE *f ) const;
    bool Load ( FILE *f, int version );
};

#define RI_BOUNCE_STATE_VERSION 1

#endif
