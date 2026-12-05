// ReImagined (D2-c): mission tables read from data/missions/*.json.
//
// This part is pure data (no game objects), so it can be unit tested on its
// own (tests/reimagined/test_missions.cpp). The game side, which turns these
// rows into missions, lives in missionregistry.cpp and missiontwists.cpp.
//
// A file holds up to three lists, all merged by "id" in layer order (base game
// first, then mods), the same rules as D2-a/D2-b: a new id is added, an
// existing id only changes the fields given, "remove": true drops it.
//
//   "missions": contracts posted on the Uplink BBS. Each names a "kind" (a
//               generator registered in code, see missionregistry.h) and a
//               weight per Uplink rating.
//   "twists":   modifiers rolled on top of a posted contract ("timed").
//   "chains":   multi-stage contracts: an ordered list of kinds for one
//               employer against one target.
//
// Format and examples: docs/reimagined/MODDING.md ("Missions (D2-c)") and
// docs/reimagined/MISSIONS.md.

#ifndef _included_reimagined_missiondata_h
#define _included_reimagined_missiondata_h

#include <string>
#include <vector>

#include "reimagined/data/rijson.h"

#define RI_MISSION_RATINGS      17          // == NUM_UPLINKRATINGS (checked in missionregistry.cpp)

struct RiMissionEntryDef
{
    std::string id;
    std::string kind;
    double      weight [RI_MISSION_RATINGS];
    double      paymentScale;               // multiplies the generated payment, default 1
    std::string hub;                        // HUBS: "legal" or "black_market"; empty = the kind's default (hubs.h)
    bool        enabled;
    RiJson      params;                     // kind-specific settings ("params": { ... }), merged member by member
    std::string source;                     // file of the last change, for messages

    RiMissionEntryDef ();
};

struct RiMissionTwistDef
{
    std::string id;
    std::string kind;                       // "timed"
    double      chance [RI_MISSION_RATINGS];   // percent, per Uplink rating
    std::vector<std::string> appliesTo;     // mission entry ids; empty = every entry
    int         hoursMin, hoursMax;         // time allowed from acceptance
    double      paymentScale;
    bool        enabled;
    std::string source;

    RiMissionTwistDef ();
};

struct RiMissionChainDef
{
    std::string id;
    double      weight [RI_MISSION_RATINGS];
    std::vector<std::string> stages;        // kind keys, in order (2 to RI_MISSION_CHAIN_MAX)
    std::string target;                     // "internal", "mainframe", "bank", "any"
    double      bonus;                      // final bonus as a fraction of the stage payments
    int         hoursPerStage;              // 0 = no time limit
    double      paymentScale;
    bool        enabled;
    std::string source;

    RiMissionChainDef ();
};

#define RI_MISSION_CHAIN_MAX    5

struct RiMissionTables
{
    std::vector<RiMissionEntryDef> entries;
    std::vector<RiMissionTwistDef> twists;
    std::vector<RiMissionChainDef> chains;
    std::vector<std::string>       warnings;

    void Clear () { entries.clear (); twists.clear (); chains.clear (); warnings.clear (); }

    const RiMissionEntryDef *FindEntry ( const std::string &id ) const;
    const RiMissionChainDef *FindChain ( const std::string &id ) const;
};

// Merges one parsed data file into the tables. Problems become warnings
// ("DATA : <source> line N: ...") and skip the bad row; nothing throws.
void RiMissionTablesApplyFile ( RiMissionTables &tables, const RiJson &root, const std::string &source );

// Reads a per-rating table: a number (same for every rating) or an array
// (a short array repeats its last value). Returns false if the value has the
// wrong type; 'out' is left unchanged then.
bool RiMissionReadRatingTable ( const RiJson &value, double out [RI_MISSION_RATINGS] );

// Weighted choice. r is a uniform random number in [0, 1). Returns the index,
// or -1 if no weight is positive. Negative weights count as 0.
int RiWeightedPick ( const std::vector<double> &weights, double r );

// Replaces the first "<oldpayment> credits" in text with "<newpayment> credits"
// (the payment line the generators write into a contract's details).
std::string RiMissionRewritePayment ( const std::string &text, int oldpayment, int newpayment );

// Rounds a payment the way the generators do (down to whole hundreds, at least 100).
int RiMissionRoundPayment ( double payment );

#endif
