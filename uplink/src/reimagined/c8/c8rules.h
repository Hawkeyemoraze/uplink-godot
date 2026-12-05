/*

  ReImagined (C8): pure rules for dirty money, the crypto tumbler, credential
  stuffing and the exchange. No engine dependencies; unit tested in
  tests/reimagined/test_underground.cpp (ri_c8_tests).

  Tuning comes from the JSON files in data/c8/, merged in layer order (later files win
  field by field). See docs/reimagined/design/C8_UNDERGROUND.md.

  */

#ifndef _included_reimagined_c8rules_h
#define _included_reimagined_c8rules_h

#include <map>
#include <string>
#include <vector>

class RiJson;

#define RI_TUMBLER_VERSIONS     3

struct RiTumblerTier
{
    double fee;             // share of the laundered amount, charged at once
    int    dailyCap;        // credits per game day
    int    settleHours;     // until a batch is clean
    double leadChance;      // chance a settled batch gives the feds a lead
    bool   autoMode;        // can launder incoming payments by itself
};

struct RiC8Tuning
{
    // Dirty money -> feds heat
    int    receiptPer;      // +1 feds heat per this many credits received ...
    int    receiptMax;      // ... at most this much per payment (at least 1)
    int    dailyPer;        // +1 feds heat a day per this many unlaundered credits ...
    int    dailyMax;        // ... at most this much a day
    std::map<std::string, double> dirtyMissions;    // mission type name -> dirty share (0..1)

    // Tumbler
    RiTumblerTier tumbler [RI_TUMBLER_VERSIONS];
    double leadHeat;        // feds heat for a chain-analysis lead

    // Credential stuffing
    double stuffSameDb [RI_TUMBLER_VERSIONS];   // a user DB of the target's company, per Cred_Stuffer version
    double stuffPerCode, stuffCodesMax;         // per known login on another machine of the same company
    double stuffPerOtherDb, stuffOtherMax;      // per user DB of another company (password reuse)
    double stuffCap;
    double stuffPolicyBase, stuffPolicyPerLevel;    // x (base - perLevel x highest security level)
    int    stuffTicksPerDifficulty;             // CPU ticks per point of screen difficulty, divided by version
    int    stuffLockoutHours;

    // User DBs (and found exploits) placed on company file servers, new profiles only
    int    dbChanceInternal, dbChanceMainframe;     // percent
    int    dbEncryptChance;                         // percent
    int    dbSizeMin, dbSizeMax;                    // GQ

    // Exchange
    double exploitBase [5], exploitPerLevel [5];    // list price = base + perLevel x level, per RI_EXPLOIT_*
    double dbBase;                                  // user DB list price before size and valuation
    double sellExploit, sellDb;                     // share of today's list the exchange pays
    double noise;                                   // daily price noise, +-
    int    stockExploitsMin, stockExploitsMax, stockDbsMin, stockDbsMax;
    double leakCorpHeat;                            // corp heat for selling a company's user DB
    int    exploitChance;                           // percent: a found exploit on a Technology company's server

    RiC8Tuning ();
};

// Defaults (also what the unit tests and a missing data folder get).
void RiC8TuningDefaults ( RiC8Tuning &t );

// Merges one data file over t. Unknown keys are ignored; bad values give a
// warning and keep the old value.
void RiC8TuningMerge ( const RiJson &root, const std::string &source, RiC8Tuning &t, std::vector<std::string> &warnings );


// ---- Dirty money -----------------------------------------------------------------------

// Feds heat for receiving 'credits' of dirty money (knob = C6 c8_dirty_heat). 0 for credits <= 0.
double RiDirtyReceiptHeat ( const RiC8Tuning &t, long long credits, double knob );

// Feds heat for one game day with 'dirty' unlaundered credits on the books.
double RiDirtyDailyHeat ( const RiC8Tuning &t, long long dirty, double knob );

// Dirty share of a contract payment ("changeaccount" -> 1.0). 0 for unknown types.
double RiDirtyMissionShare ( const RiC8Tuning &t, const char *missionTypeName );

// The vanilla MISSION_* number as a data key ("stealfile", "changeaccount", ...), or NULL.
const char *RiMissionTypeName ( int TYPE );


// ---- The ledger (one per agent) ----------------------------------------------------------

struct RiDirtyBatch
{
    long long amount;
    long long settleHour;       // game hour at which it becomes clean
};

struct RiDirtyLedger
{
    long long dirty;            // unlaundered, not in a batch
    std::vector<RiDirtyBatch> pending;
    long long receivedTotal;    // lifetime, for stats and the smoke test
    long long launderedTotal;
    long long launderedToday;
    long long day;              // game day launderedToday belongs to
    bool      autoTumble;

    RiDirtyLedger () : dirty ( 0 ), receivedTotal ( 0 ), launderedTotal ( 0 ), launderedToday ( 0 ), day ( 0 ), autoTumble ( false ) {}

    long long PendingTotal () const;
    long long Exposure () const { return dirty + PendingTotal (); }     // what the daily heat looks at
};

// The money is gone once the bank balance is below what is on the books:
// trims dirty first, then the newest pending batches.
void RiDirtyClampToBalance ( RiDirtyLedger &l, long long balance );

// How much of 'want' the tumbler of this version may take today (respects the daily cap and dirty).
long long RiTumblerAllowance ( const RiC8Tuning &t, const RiDirtyLedger &l, int version, long long want, long long today );

// Fee for laundering 'amount' with this version (rounded up to whole credits).
long long RiTumblerFee ( const RiC8Tuning &t, int version, long long amount );

// Moves 'amount' from dirty into a pending batch settling settleHours from 'hourNow'.
// The caller checked the allowance and charged the fee. Returns the amount moved.
long long RiTumblerLaunder ( const RiC8Tuning &t, RiDirtyLedger &l, int version, long long amount, long long hourNow, long long today );

// Removes the batches that have settled by hourNow; returns how many settled
// (and their total in *settledAmount).
int RiTumblerSettle ( RiDirtyLedger &l, long long hourNow, long long *settledAmount );


// ---- Credential stuffing --------------------------------------------------------------------

struct RiStuffPool
{
    bool sameCompanyDb;         // a user DB of the target's company is in memory
    int  codesSameCompany;      // logins known for other machines of the target's company
    int  otherDbs;              // user DBs of other companies in memory
};

// Chance (0..cap) that a Cred_Stuffer of this version gets in. maxSecurityLevel: the
// target's highest security system level (0 = none). knob: C6 c8_stuff_chance.
double RiStuffChance ( const RiC8Tuning &t, const RiStuffPool &pool, int version, int maxSecurityLevel, double knob );

// Deterministic roll in [0, 1) for one computer, game day and pool: retrying the
// same day with the same data gives the same answer.
double RiStuffRoll ( unsigned int salt, const char *ip, long long day, const RiStuffPool &pool );

// CPU ticks a run takes.
int RiStuffTicks ( const RiC8Tuning &t, int screenDifficulty, int version );

// User DB files: "<Company> user DB". Returns false for other titles; company may be cut
// short by the 64-char title limit, so compare with RiUserDbMatches.
#define RI_USERDB_SUFFIX " user DB"
std::string RiUserDbTitle ( const char *company, int maxlen );
bool        RiUserDbCompany ( const char *title, std::string &company );
bool        RiUserDbMatches ( const char *title, const char *company );

// ---- Exchange ----------------------------------------------------------------------------

#define RI_EXPLOIT_PROXY        0
#define RI_EXPLOIT_FIREWALL     1
#define RI_EXPLOIT_MONITOR      2
#define RI_EXPLOIT_LOGIN        3
#define RI_EXPLOIT_LOCK         4
#define RI_EXPLOIT_KINDS        5
#define RI_EXPLOIT_MAXLEVEL     5

const char *RiExploitProgram ( int kind );          // "0day_Proxy", ...
int         RiExploitKindOf  ( const char *program );   // -1 if not an exploit

double RiExploitListPrice ( const RiC8Tuning &t, int kind, int level );

// Valuation factor shared with C7: a company's share price against the market median,
// softened (square root) and clamped to 0.6 .. 2.0. 1.0 when either is unknown.
double RiValuationFactor ( double sharePrice, double medianPrice );
double RiUserDbListPrice ( const RiC8Tuning &t, int sizeGq, double valuation );

// What the exchange asks today: list x noise x demand (market mood -100..100: a falling market
// pays a little more) x knob (C6 c8_market_price) x New Game+ (1 + 0.1 N). Rounded to 10.
int RiExchangeAsk ( double list, double noise, int marketMood, double knob, int ngLevel );
// What it pays for the same item: share x ask, rounded down to 10, at least 10, always below the ask.
int RiExchangeBid ( int ask, double share );

// Daily stock, deterministic from the salt and the day. The player's rating picks the levels.
struct RiStockItem
{
    int kind;           // RI_EXPLOIT_* or -1 for a user DB
    int level;          // exploits: 1..5; user DBs: size in GQ
    int pick;           // user DBs: index into the candidate companies (mod their count)
    double noise;       // 1 +- t.noise
};
void RiExchangeStock ( const RiC8Tuning &t, unsigned int salt, long long day, int rating, std::vector<RiStockItem> &out );

// Small stable hash (FNV-1a) for placement and rolls.
unsigned int RiC8Hash ( unsigned int salt, const char *a, const char *b, unsigned int extra );

#endif
