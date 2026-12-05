// ReImagined (C7): rules and state, see c7rules.h

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "reimagined/data/rijson.h"
#include "reimagined/c7/c7rules.h"

// ---- tuning ---------------------------------------------------------------------------

RiC7Tuning::RiC7Tuning ()
{
    ransomDemandBase = 12000; ransomDemandMin = 3000; ransomDemandMax = 45000;
    ransomTierMult [0] = 1.0f; ransomTierMult [1] = 1.3f; ransomTierMult [2] = 1.6f;
    ransomTierResist [0] = 1.0f; ransomTierResist [1] = 1.4f; ransomTierResist [2] = 1.8f;
    ransomBackupLock = 0.7f;
    ransomRestoreRate = 3.0f;
    ransomPayBase = 20.0f;
    ransomDeadlineHours = 48;
    ransomCooldownDays = 30;
    ransomMaxCases [0] = 1; ransomMaxCases [1] = 2; ransomMaxCases [2] = 3;
    ransomFinePerTier = 3000;
    ransomHeatLock = 20; ransomHeatFailed = 5;

    botMaxNodes [0] = 10; botMaxNodes [1] = 25; botMaxNodes [2] = 50;
    botNodeDiscovery [0] = 4.0f; botNodeDiscovery [1] = 3.0f; botNodeDiscovery [2] = 2.0f;
    botRentDiscoveryMult = 1.5f;
    botAgeDaysPerPercent = 10;
    botRentPerNode = 45;
    botRentTierMult [0] = 1.0f; botRentTierMult [1] = 1.15f; botRentTierMult [2] = 1.3f;
    botFloodMinutesPer5 = 2;
    botFloodMaxMinutes = 20;
    botFloodTraceMult = 0.5f;
    botFloodCooldownHours = 8;
    botFloodDiscoveryMult = 2.0f;
    botHeatNode = 6; botHeatFloodCorp = 10; botHeatFloodFeds = 3;

    implantMax [0] = 1; implantMax [1] = 2;
    implantIncubationDays [0] = 10; implantIncubationDays [1] = 7;
    implantDiscovery [0] = 6.0f; implantDiscovery [1] = 4.0f;
    implantCustomersMin [0] = 5; implantCustomersMax [0] = 8;
    implantCustomersMin [1] = 8; implantCustomersMax [1] = 12;
    implantSalePerCustomer = 1500;
    implantBackdoorFound = 3.0f;
    implantFinePerTier = 5000;
    implantHeatTraced = 25; implantHeatTracedFeds = 10; implantHeatLost = 10; implantHeatExposed = 15;
}

static RiC7Tuning g_tune;

RiC7Tuning &RiC7Tune ()     { return g_tune; }
void RiC7TuneReset ()       { g_tune = RiC7Tuning (); }

namespace {

struct Merger
{
    const RiJson *obj;
    const std::string *source;
    const char *section;
    std::vector<std::string> *warnings;

    const RiJson *Find ( const char *key )
    {
        const RiJson *v = obj ? obj->Get ( key ) : NULL;
        return v;
    }
    void Warn ( const char *key, const char *what )
    {
        warnings->push_back ( *source + ": " + section + "." + key + " " + what + " (kept the previous value)" );
    }
    void Int ( const char *key, int &out, int lo, int hi )
    {
        const RiJson *v = Find ( key );
        if ( !v ) return;
        if ( !v->IsNumber () || v->number < lo || v->number > hi ) { Warn ( key, "is out of range" ); return; }
        out = (int) floor ( v->number + 0.5 );
    }
    void Flt ( const char *key, float &out, float lo, float hi )
    {
        const RiJson *v = Find ( key );
        if ( !v ) return;
        if ( !v->IsNumber () || v->number < lo || v->number > hi ) { Warn ( key, "is out of range" ); return; }
        out = (float) v->number;
    }
    bool ArrOk ( const char *key, int n, double lo, double hi, const RiJson **out )
    {
        const RiJson *v = Find ( key );
        *out = NULL;
        if ( !v ) return false;
        if ( !v->IsArray () || (int) v->items.size () != n ) { Warn ( key, "needs an array of the right length" ); return false; }
        for ( int i = 0; i < n; ++i )
            if ( !v->items [i].IsNumber () || v->items [i].number < lo || v->items [i].number > hi ) { Warn ( key, "has a value out of range" ); return false; }
        *out = v;
        return true;
    }
    void Arr ( const char *key, int *out, int n, double lo, double hi )
    {
        const RiJson *v;
        if ( ArrOk ( key, n, lo, hi, &v ) ) for ( int i = 0; i < n; ++i ) out [i] = (int) floor ( v->items [i].number + 0.5 );
    }
    void Arr ( const char *key, float *out, int n, double lo, double hi )
    {
        const RiJson *v;
        if ( ArrOk ( key, n, lo, hi, &v ) ) for ( int i = 0; i < n; ++i ) out [i] = (float) v->items [i].number;
    }
};

}

void RiC7TuneMerge ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings )
{
    RiC7Tuning &t = g_tune;
    Merger m; m.source = &source; m.warnings = &warnings;

    m.obj = root.Get ( "ransomware" ); m.section = "ransomware";
    m.Int ( "demand_base", t.ransomDemandBase, 0, 1000000 );
    m.Int ( "demand_min", t.ransomDemandMin, 0, 1000000 );
    m.Int ( "demand_max", t.ransomDemandMax, 0, 1000000 );
    m.Arr ( "tier_mult", t.ransomTierMult, 3, 0.0, 10.0 );
    m.Arr ( "tier_resist", t.ransomTierResist, 3, 0.1, 10.0 );
    m.Flt ( "backup_lock", t.ransomBackupLock, 0.05f, 1.0f );
    m.Flt ( "restore_rate", t.ransomRestoreRate, 0.1f, 100.0f );
    m.Flt ( "pay_base", t.ransomPayBase, 0.0f, 1000.0f );
    m.Int ( "deadline_hours", t.ransomDeadlineHours, 1, 24 * 30 );
    m.Int ( "cooldown_days", t.ransomCooldownDays, 0, 365 );
    m.Arr ( "max_cases", t.ransomMaxCases, 3, 1, 20 );
    m.Int ( "fine_per_tier", t.ransomFinePerTier, 0, 1000000 );
    m.Int ( "heat_lock", t.ransomHeatLock, 0, 100 );
    m.Int ( "heat_failed", t.ransomHeatFailed, 0, 100 );
    if ( t.ransomDemandMin > t.ransomDemandMax ) { warnings.push_back ( source + ": ransomware.demand_min is above demand_max (swapped)" ); int x = t.ransomDemandMin; t.ransomDemandMin = t.ransomDemandMax; t.ransomDemandMax = x; }

    m.obj = root.Get ( "botnet" ); m.section = "botnet";
    m.Arr ( "max_nodes", t.botMaxNodes, 3, 1, 500 );
    m.Arr ( "node_discovery", t.botNodeDiscovery, 3, 0.0, 100.0 );
    m.Flt ( "rent_discovery_mult", t.botRentDiscoveryMult, 1.0f, 10.0f );
    m.Int ( "age_days_per_percent", t.botAgeDaysPerPercent, 1, 1000 );
    m.Int ( "rent_per_node", t.botRentPerNode, 0, 100000 );
    m.Arr ( "rent_tier_mult", t.botRentTierMult, 3, 0.0, 10.0 );
    m.Int ( "flood_minutes_per_5", t.botFloodMinutesPer5, 0, 120 );
    m.Int ( "flood_max_minutes", t.botFloodMaxMinutes, 0, 240 );
    m.Flt ( "flood_trace_mult", t.botFloodTraceMult, 0.05f, 1.0f );
    m.Int ( "flood_cooldown_hours", t.botFloodCooldownHours, 0, 24 * 30 );
    m.Flt ( "flood_discovery_mult", t.botFloodDiscoveryMult, 1.0f, 10.0f );
    m.Int ( "heat_node", t.botHeatNode, 0, 100 );
    m.Int ( "heat_flood_corp", t.botHeatFloodCorp, 0, 100 );
    m.Int ( "heat_flood_feds", t.botHeatFloodFeds, 0, 100 );

    m.obj = root.Get ( "implant" ); m.section = "implant";
    m.Arr ( "max", t.implantMax, 2, 1, 10 );
    m.Arr ( "incubation_days", t.implantIncubationDays, 2, 1, 120 );
    m.Arr ( "discovery", t.implantDiscovery, 2, 0.0, 100.0 );
    m.Arr ( "customers_min", t.implantCustomersMin, 2, 1, 50 );
    m.Arr ( "customers_max", t.implantCustomersMax, 2, 1, 50 );
    m.Int ( "sale_per_customer", t.implantSalePerCustomer, 0, 1000000 );
    m.Flt ( "backdoor_found", t.implantBackdoorFound, 0.0f, 100.0f );
    m.Int ( "fine_per_tier", t.implantFinePerTier, 0, 1000000 );
    m.Int ( "heat_traced", t.implantHeatTraced, 0, 100 );
    m.Int ( "heat_traced_feds", t.implantHeatTracedFeds, 0, 100 );
    m.Int ( "heat_lost", t.implantHeatLost, 0, 100 );
    m.Int ( "heat_exposed", t.implantHeatExposed, 0, 100 );
    for ( int i = 0; i < 2; ++i )
        if ( t.implantCustomersMin [i] > t.implantCustomersMax [i] ) t.implantCustomersMax [i] = t.implantCustomersMin [i];
}

int RiC7Tier ( float version, int maxTier )
{
    int t = (int) ( version + 0.01f );
    if ( t < 1 ) t = 1;
    if ( t > maxTier ) t = maxTier;
    return t;
}

static int Round ( double x ) { return (int) floor ( x + 0.5 ); }
static int ClampPm ( double x ) { int v = Round ( x ); return v < 0 ? 0 : v > 1000 ? 1000 : v; }

// ---- ransomware ---------------------------------------------------------------------

int RiRansomDemand ( int companySize, int tier, float payKnob )
{
    tier = RiC7Tier ( (float) tier, 3 );
    double sizeFactor = companySize / 20.0;
    if ( sizeFactor < 0.5 ) sizeFactor = 0.5;
    if ( sizeFactor > 2.0 ) sizeFactor = 2.0;
    double d = g_tune.ransomDemandBase * sizeFactor * g_tune.ransomTierMult [tier - 1] * ( payKnob > 0 ? payKnob : 0 );
    if ( d < g_tune.ransomDemandMin ) d = g_tune.ransomDemandMin;
    if ( d > g_tune.ransomDemandMax ) d = g_tune.ransomDemandMax;
    return Round ( d / 100.0 ) * 100;
}

float RiRansomRestoreStep ( int security, float sizeMod, int tier )
{
    tier = RiC7Tier ( (float) tier, 3 );
    if ( security < 0 ) security = 0;
    if ( security > 5 ) security = 5;
    double step = g_tune.ransomRestoreRate * ( 1.0 + 0.15 * security ) * ( sizeMod > 0 ? sizeMod : 1.0 ) / g_tune.ransomTierResist [tier - 1];
    if ( tier >= 3 ) step *= g_tune.ransomBackupLock;
    return (float) step;
}

int RiRansomPayChance ( const RiRansomCase &c )
{
    if ( c.progress >= 100.0f || c.payMod <= 0 ) return 0;
    double p = g_tune.ransomPayBase * ( 1.0 + c.hours / 12.0 ) * ( 1.0 - c.progress / 100.0 ) * c.payMod / 100.0;
    return ClampPm ( p );
}

int RiRansomStep ( RiRansomCase &c, int roll )
{
    c.hours += 1;
    c.progress += c.restoreStep;
    if ( c.progress >= 100.0f ) { c.progress = 100.0f; return RI_RANSOM_RESTORED; }
    if ( roll < RiRansomPayChance ( c ) ) return RI_RANSOM_PAID;
    if ( c.hours >= g_tune.ransomDeadlineHours ) return RI_RANSOM_REFUSED;
    return RI_RANSOM_OPEN;
}

// ---- botnet -------------------------------------------------------------------------

int RiBotMaxNodes ( int tier ) { return g_tune.botMaxNodes [RiC7Tier ( (float) tier, 3 ) - 1]; }

int RiBotNodeDiscovery ( int tier, int age, bool renting, float knob )
{
    double pct = g_tune.botNodeDiscovery [RiC7Tier ( (float) tier, 3 ) - 1];
    if ( age > 0 ) pct += (double) ( age / g_tune.botAgeDaysPerPercent );
    if ( renting ) pct *= g_tune.botRentDiscoveryMult;
    pct *= knob > 0 ? knob : 0;
    return ClampPm ( pct * 10.0 );
}

int RiBotDailyRent ( int nodes, int tier, float payKnob )
{
    if ( nodes <= 0 ) return 0;
    double r = (double) nodes * g_tune.botRentPerNode * g_tune.botRentTierMult [RiC7Tier ( (float) tier, 3 ) - 1] * ( payKnob > 0 ? payKnob : 0 );
    return Round ( r );
}

int RiBotFloodMinutes ( int nodes )
{
    if ( nodes < 5 ) return 0;
    int m = ( nodes / 5 ) * g_tune.botFloodMinutesPer5;
    return m > g_tune.botFloodMaxMinutes ? g_tune.botFloodMaxMinutes : m;
}

float RiBotFloodTraceMult () { return g_tune.botFloodTraceMult; }

// ---- implant ------------------------------------------------------------------------

int RiImplantMax        ( int tier ) { return g_tune.implantMax [RiC7Tier ( (float) tier, 2 ) - 1]; }
int RiImplantIncubation ( int tier ) { return g_tune.implantIncubationDays [RiC7Tier ( (float) tier, 2 ) - 1]; }

int RiImplantDiscovery ( int tier, float knob )
{
    return ClampPm ( g_tune.implantDiscovery [RiC7Tier ( (float) tier, 2 ) - 1] * 10.0 * ( knob > 0 ? knob : 0 ) );
}

int RiImplantCustomers ( int tier, int roll )
{
    int t = RiC7Tier ( (float) tier, 2 ) - 1;
    int lo = g_tune.implantCustomersMin [t], hi = g_tune.implantCustomersMax [t];
    if ( roll < 0 ) roll = -roll;
    return lo + roll % ( hi - lo + 1 );
}

int RiImplantSaleValue ( int customers, float payKnob )
{
    if ( customers <= 0 ) return 0;
    return Round ( customers * g_tune.implantSalePerCustomer * ( payKnob > 0 ? payKnob : 0 ) / 100.0 ) * 100;
}

bool RiImplantShouldExpose ( const RiImplant &i )
{
    return i.shipped && !i.exposed && i.customers > 0 && i.found * 2 >= i.customers;
}

bool RiImplantFinished ( const RiImplant &i )
{
    return i.shipped && ( i.sold || i.exposed ) && i.doors.empty ();
}

// ---- state --------------------------------------------------------------------------

void RiC7State::Clear ()
{
    cases.clear ();
    cooldowns.clear ();
    nodes.clear ();
    botTier = 0;
    renting = false;
    floodCooldownEnd = 0;
    floodTarget.clear ();
    floodEnd = 0;
    floodMonitorMask = 0;
    implants.clear ();
    hourCounter = 0;
}

static RiC7State g_state;
RiC7State &RiC7Get () { return g_state; }

bool RiRansomOnCooldown ( const char *company, int today )
{
    for ( size_t i = 0; i < g_state.cooldowns.size (); ++i )
        if ( g_state.cooldowns [i].first == company ) return today < g_state.cooldowns [i].second;
    return false;
}

void RiRansomSetCooldown ( const char *company, int today )
{
    int until = today + g_tune.ransomCooldownDays;
    for ( size_t i = 0; i < g_state.cooldowns.size (); ++i )
        if ( g_state.cooldowns [i].first == company ) { g_state.cooldowns [i].second = until; return; }
    g_state.cooldowns.push_back ( std::make_pair ( std::string ( company ), until ) );
}

int RiRansomCountOpen () { return (int) g_state.cases.size (); }

int RiBotFindNode ( const char *ip )
{
    for ( size_t i = 0; i < g_state.nodes.size (); ++i )
        if ( g_state.nodes [i].ip == ip ) return (int) i;
    return -1;
}

int RiImplantCountActive ()
{
    int n = 0;
    for ( size_t i = 0; i < g_state.implants.size (); ++i ) if ( !g_state.implants [i].shipped ) ++n;
    return n;
}

// ---- save helpers -------------------------------------------------------------------

#define RI_C7_STR_MAX   256
#define RI_C7_LIST_MAX  4096

static void PutI ( FILE *f, int32_t v )        { fwrite ( &v, 4, 1, f ); }
static void PutL ( FILE *f, long long v )      { int64_t x = (int64_t) v; fwrite ( &x, 8, 1, f ); }
static void PutF ( FILE *f, float v )          { int32_t x = (int32_t) Round ( v * 1000.0 ); fwrite ( &x, 4, 1, f ); }
static void PutS ( FILE *f, const std::string &s )
{
    int32_t n = (int32_t) ( s.size () > RI_C7_STR_MAX ? RI_C7_STR_MAX : s.size () );
    fwrite ( &n, 4, 1, f );
    if ( n > 0 ) fwrite ( s.data (), 1, (size_t) n, f );
}
static bool GetI ( FILE *f, int &v )           { int32_t x; if ( fread ( &x, 4, 1, f ) != 1 ) return false; v = x; return true; }
static bool GetL ( FILE *f, long long &v )     { int64_t x; if ( fread ( &x, 8, 1, f ) != 1 ) return false; v = (long long) x; return true; }
static bool GetF ( FILE *f, float &v )         { int32_t x; if ( fread ( &x, 4, 1, f ) != 1 ) return false; v = x / 1000.0f; return true; }
static bool GetS ( FILE *f, std::string &s )
{
    int32_t n;
    if ( fread ( &n, 4, 1, f ) != 1 || n < 0 || n > RI_C7_STR_MAX ) return false;
    s.assign ( (size_t) n, ' ' );
    return n == 0 || fread ( &s [0], 1, (size_t) n, f ) == (size_t) n;
}
static bool GetCount ( FILE *f, int &n )       { return GetI ( f, n ) && n >= 0 && n <= RI_C7_LIST_MAX; }

void RiC7SaveRansom ( FILE *f )
{
    PutI ( f, (int32_t) g_state.cases.size () );
    for ( size_t i = 0; i < g_state.cases.size (); ++i ) {
        const RiRansomCase &c = g_state.cases [i];
        PutS ( f, c.ip ); PutS ( f, c.company );
        PutI ( f, c.tier ); PutI ( f, c.hours ); PutF ( f, c.progress ); PutF ( f, c.restoreStep );
        PutI ( f, c.demand ); PutI ( f, c.payMod );
    }
    PutI ( f, (int32_t) g_state.cooldowns.size () );
    for ( size_t i = 0; i < g_state.cooldowns.size (); ++i ) { PutS ( f, g_state.cooldowns [i].first ); PutI ( f, g_state.cooldowns [i].second ); }
    PutI ( f, g_state.hourCounter );
}

bool RiC7LoadRansom ( FILE *f, int version )
{
    (void) version;
    g_state.cases.clear ();
    g_state.cooldowns.clear ();
    int n;
    if ( !GetCount ( f, n ) ) return false;
    for ( int i = 0; i < n; ++i ) {
        RiRansomCase c;
        if ( !GetS ( f, c.ip ) || !GetS ( f, c.company ) || !GetI ( f, c.tier ) || !GetI ( f, c.hours ) ||
             !GetF ( f, c.progress ) || !GetF ( f, c.restoreStep ) || !GetI ( f, c.demand ) || !GetI ( f, c.payMod ) ) return false;
        c.tier = RiC7Tier ( (float) c.tier, 3 );
        g_state.cases.push_back ( c );
    }
    if ( !GetCount ( f, n ) ) return false;
    for ( int i = 0; i < n; ++i ) {
        std::string name; int until;
        if ( !GetS ( f, name ) || !GetI ( f, until ) ) return false;
        g_state.cooldowns.push_back ( std::make_pair ( name, until ) );
    }
    int hc;
    if ( !GetI ( f, hc ) ) return false;
    g_state.hourCounter = hc < 0 ? 0 : hc % 24;
    return true;
}

void RiC7SaveBotnet ( FILE *f )
{
    PutI ( f, (int32_t) g_state.nodes.size () );
    for ( size_t i = 0; i < g_state.nodes.size (); ++i ) { PutS ( f, g_state.nodes [i].ip ); PutI ( f, g_state.nodes [i].age ); }
    PutI ( f, g_state.botTier );
    PutI ( f, g_state.renting ? 1 : 0 );
    PutL ( f, g_state.floodCooldownEnd );
    PutS ( f, g_state.floodTarget );
    PutL ( f, g_state.floodEnd );
    PutI ( f, g_state.floodMonitorMask );
}

bool RiC7LoadBotnet ( FILE *f, int version )
{
    (void) version;
    g_state.nodes.clear ();
    int n;
    if ( !GetCount ( f, n ) ) return false;
    for ( int i = 0; i < n; ++i ) {
        RiBotNode b;
        if ( !GetS ( f, b.ip ) || !GetI ( f, b.age ) ) return false;
        g_state.nodes.push_back ( b );
    }
    int tier, renting;
    if ( !GetI ( f, tier ) || !GetI ( f, renting ) || !GetL ( f, g_state.floodCooldownEnd ) ||
         !GetS ( f, g_state.floodTarget ) || !GetL ( f, g_state.floodEnd ) || !GetI ( f, g_state.floodMonitorMask ) ) return false;
    g_state.botTier = tier < 0 ? 0 : tier > 3 ? 3 : tier;
    g_state.renting = renting != 0;
    return true;
}

void RiC7SaveSupply ( FILE *f )
{
    PutI ( f, (int32_t) g_state.implants.size () );
    for ( size_t i = 0; i < g_state.implants.size (); ++i ) {
        const RiImplant &m = g_state.implants [i];
        PutS ( f, m.vendor ); PutS ( f, m.ip );
        PutI ( f, m.tier ); PutI ( f, m.days ); PutI ( f, m.shipped ? 1 : 0 );
        PutI ( f, m.customers ); PutI ( f, m.found ); PutI ( f, m.sold ? 1 : 0 ); PutI ( f, m.exposed ? 1 : 0 );
        PutI ( f, (int32_t) m.doors.size () );
        for ( size_t d = 0; d < m.doors.size (); ++d ) PutS ( f, m.doors [d] );
    }
}

bool RiC7LoadSupply ( FILE *f, int version )
{
    (void) version;
    g_state.implants.clear ();
    int n;
    if ( !GetCount ( f, n ) ) return false;
    for ( int i = 0; i < n; ++i ) {
        RiImplant m; int shipped, sold, exposed;
        if ( !GetS ( f, m.vendor ) || !GetS ( f, m.ip ) || !GetI ( f, m.tier ) || !GetI ( f, m.days ) || !GetI ( f, shipped ) ||
             !GetI ( f, m.customers ) || !GetI ( f, m.found ) || !GetI ( f, sold ) || !GetI ( f, exposed ) ) return false;
        m.tier = RiC7Tier ( (float) m.tier, 2 );
        m.shipped = shipped != 0; m.sold = sold != 0; m.exposed = exposed != 0;
        int doors;
        if ( !GetCount ( f, doors ) ) return false;
        for ( int d = 0; d < doors; ++d ) { std::string door; if ( !GetS ( f, door ) ) return false; m.doors.push_back ( door ); }
        g_state.implants.push_back ( m );
    }
    return true;
}
