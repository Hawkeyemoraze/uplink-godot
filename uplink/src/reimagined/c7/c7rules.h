// ReImagined (C7): rules and state for Ransomware, Botnet_Controller and Update_Implant.
// No engine dependencies, unit tested (tests/reimagined/test_c7.cpp, ri_c7_tests).
// Design and numbers: docs/reimagined/design/C7_CYBERCRIME.md
//
// Everything here is game arithmetic: odds per hour or per day, credits and counters.
// Rolls are passed in by the caller (0..999 "per mille" rolls) so the rules stay deterministic.

#ifndef _included_c7rules_h
#define _included_c7rules_h

#include <stdio.h>
#include <string>
#include <vector>

class RiJson;

// ---- tuning (data/c7/*.json, merged by key) ----------------------------------------

struct RiC7Tuning
{
    // ransomware
    int    ransomDemandBase;        // credits for a size-20 company at V1
    int    ransomDemandMin, ransomDemandMax;
    float  ransomTierMult [3];
    float  ransomTierResist [3];    // divides the restore rate
    float  ransomBackupLock;        // extra restore multiplier at V3
    float  ransomRestoreRate;       // % per hour before modifiers
    float  ransomPayBase;           // per mille per hour before pressure
    int    ransomDeadlineHours;
    int    ransomCooldownDays;
    int    ransomMaxCases [3];
    int    ransomFinePerTier;
    int    ransomHeatLock, ransomHeatFailed;

    // botnet
    int    botMaxNodes [3];
    float  botNodeDiscovery [3];    // % per day
    float  botRentDiscoveryMult;
    int    botAgeDaysPerPercent;
    int    botRentPerNode;          // credits per node per day
    float  botRentTierMult [3];
    int    botFloodMinutesPer5;     // flood minutes per 5 nodes
    int    botFloodMaxMinutes;
    float  botFloodTraceMult;
    int    botFloodCooldownHours;
    float  botFloodDiscoveryMult;
    int    botHeatNode, botHeatFloodCorp, botHeatFloodFeds;

    // supply-chain implant
    int    implantMax [2];
    int    implantIncubationDays [2];
    float  implantDiscovery [2];    // % per day while incubating
    int    implantCustomersMin [2], implantCustomersMax [2];
    int    implantSalePerCustomer;
    float  implantBackdoorFound;    // % per backdoor per day after shipping
    int    implantFinePerTier;
    int    implantHeatTraced, implantHeatTracedFeds, implantHeatLost, implantHeatExposed;

    RiC7Tuning ();
};

RiC7Tuning &RiC7Tune ();
void RiC7TuneReset ();
// Merges one data file. Unknown keys are ignored; bad values keep the previous value and add a warning.
void RiC7TuneMerge ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings );

int  RiC7Tier ( float version, int maxTier );           // 1..maxTier

// ---- ransomware ---------------------------------------------------------------------

#define RI_RANSOM_OPEN      0
#define RI_RANSOM_PAID      1
#define RI_RANSOM_RESTORED  2
#define RI_RANSOM_REFUSED   3   // deadline passed

struct RiRansomCase
{
    std::string ip;
    std::string company;
    int         tier;           // 1..3
    int         hours;          // hours locked so far
    float       progress;       // company restore progress, 0..100
    float       restoreStep;    // % per hour, fixed when the case opens
    int         demand;         // credits
    int         payMod;         // % pay multiplier from the company's behaviour (100 = normal)
};

// size: vanilla Company::size. payKnob: C6 "payment" x New Game+ scaling.
int   RiRansomDemand      ( int companySize, int tier, float payKnob );
// security: highest security level on the machine (0..5); sizeMod: 1.0, 1.25 large, 1.5 bank
float RiRansomRestoreStep ( int security, float sizeMod, int tier );
int   RiRansomPayChance   ( const RiRansomCase &c );                 // per mille this hour
// Advances one hour. roll: 0..999. Returns RI_RANSOM_*.
int   RiRansomStep        ( RiRansomCase &c, int roll );

// ---- botnet -------------------------------------------------------------------------

struct RiBotNode
{
    std::string ip;
    int         age;            // days
};

int   RiBotMaxNodes        ( int tier );
int   RiBotNodeDiscovery   ( int tier, int age, bool renting, float knob );   // per mille per day
int   RiBotDailyRent       ( int nodes, int tier, float payKnob );
int   RiBotFloodMinutes    ( int nodes );
float RiBotFloodTraceMult  ();

// ---- supply-chain implant -----------------------------------------------------------

struct RiImplant
{
    std::string vendor;
    std::string ip;
    int         tier;           // 1..2
    int         days;           // days since planted
    bool        shipped;
    int         customers;      // backdoors handed out at shipping
    int         found;          // backdoors found since
    bool        sold;
    bool        exposed;        // the vendor went public
    std::vector<std::string> doors;     // open backdoors after shipping: "ip|username", removed when found
};

int   RiImplantMax          ( int tier );
int   RiImplantIncubation   ( int tier );
int   RiImplantDiscovery    ( int tier, float knob );                 // per mille per day while incubating
int   RiImplantCustomers    ( int tier, int roll );                   // roll: any non-negative number
int   RiImplantSaleValue    ( int customers, float payKnob );
bool  RiImplantShouldExpose ( const RiImplant &i );                   // half the backdoors found
// An implant can be forgotten once the update shipped, it was exposed or every door is gone, and
// it has nothing left to sell.
bool  RiImplantFinished     ( const RiImplant &i );

// ---- state ------------------------------------------------------------------------

struct RiC7State
{
    std::vector<RiRansomCase> cases;
    std::vector< std::pair<std::string, int> > cooldowns;     // company, game day it ends
    std::vector<RiBotNode> nodes;
    int  botTier;               // tier of the controller that recruited (highest seen)
    bool renting;
    // times in absolute game minutes (see RiC7MinuteNow in c7game)
    long long floodCooldownEnd; // no renting and no flood before this
    std::string floodTarget;    // ip of the current flood target
    long long floodEnd;         // the flood is active while now < floodEnd
    int  floodMonitorMask;      // monitor systems of the target the flood switched off (bit = index), switched back on at the end
    std::vector<RiImplant> implants;
    int  hourCounter;           // ticks since the last daily step

    RiC7State () { Clear (); }
    void Clear ();
};

RiC7State &RiC7Get ();

bool RiRansomOnCooldown   ( const char *company, int today );
void RiRansomSetCooldown  ( const char *company, int today );
int  RiRansomCountOpen    ();
int  RiBotFindNode        ( const char *ip );                        // index or -1
int  RiImplantCountActive ();                                        // not yet shipped

// Save payloads (one per block, so a broken block only resets its own tool).
void RiC7SaveRansom ( FILE *f );
bool RiC7LoadRansom ( FILE *f, int version );
void RiC7SaveBotnet ( FILE *f );
bool RiC7LoadBotnet ( FILE *f, int version );
void RiC7SaveSupply ( FILE *f );
bool RiC7LoadSupply ( FILE *f, int version );

#endif
