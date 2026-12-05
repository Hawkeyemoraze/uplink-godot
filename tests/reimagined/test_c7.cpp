// ReImagined: unit tests for C7 (Ransomware, Botnet_Controller, Update_Implant) rules, tuning
// data, saved state, and a pacing check of expected income against contract pay.

#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "reimagined/data/rijson.h"
#include "reimagined/c7/c7rules.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

// small deterministic generator for the pacing runs
static uint64_t g_rng = 0x9E3779B97F4A7C15ull;
static int Roll ( int n ) { g_rng ^= g_rng << 13; g_rng ^= g_rng >> 7; g_rng ^= g_rng << 17; return (int) ( g_rng % (uint64_t) n ); }

static bool LoadBase ()
{
    std::string text, error;
    if ( !RiReadWholeFile ( RI_CONTENT_DIR "/data/c7/base.json", text ) ) { printf ( "cannot read data/c7/base.json\n" ); return false; }
    RiJson root;
    if ( !RiJsonParse ( text, root, error ) ) { printf ( "base.json: %s\n", error.c_str () ); return false; }
    std::vector<std::string> warnings;
    RiC7TuneReset ();
    RiC7TuneMerge ( root, "base.json", warnings );
    for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "warning: %s\n", warnings [i].c_str () );
    return warnings.empty ();
}

static void TestDataMatchesDefaults ()
{
    // The shipped file and the built-in defaults must agree, so a missing data folder plays the same.
    RiC7TuneReset ();
    RiC7Tuning def = RiC7Tune ();
    CHECK ( LoadBase () );
    const RiC7Tuning &t = RiC7Tune ();
    CHECK ( t.ransomDemandBase == def.ransomDemandBase && t.ransomDeadlineHours == def.ransomDeadlineHours );
    CHECK ( t.ransomMaxCases [2] == def.ransomMaxCases [2] && fabs ( t.ransomTierResist [1] - def.ransomTierResist [1] ) < 1e-6 );
    CHECK ( t.botMaxNodes [2] == def.botMaxNodes [2] && t.botRentPerNode == def.botRentPerNode );
    CHECK ( t.implantIncubationDays [1] == def.implantIncubationDays [1] && t.implantSalePerCustomer == def.implantSalePerCustomer );
    CHECK ( t.implantHeatTraced == def.implantHeatTraced );
}

static void TestTuningMerge ()
{
    RiC7TuneReset ();
    RiJson root; std::string err;
    CHECK ( RiJsonParse ( "{ \"ransomware\": { \"demand_base\": 5000, \"tier_mult\": [1, 2], \"deadline_hours\": -3 },"
                          "  \"botnet\": { \"max_nodes\": [5, 6, 7] }, \"implant\": { \"customers_min\": [9, 9], \"customers_max\": [3, 20] } }", root, err ) );
    std::vector<std::string> w;
    RiC7TuneMerge ( root, "mod.json", w );
    CHECK ( RiC7Tune ().ransomDemandBase == 5000 );
    CHECK ( fabs ( RiC7Tune ().ransomTierMult [1] - 1.3f ) < 1e-6 );        // wrong length: kept
    CHECK ( RiC7Tune ().ransomDeadlineHours == 48 );                         // out of range: kept
    CHECK ( RiC7Tune ().botMaxNodes [0] == 5 && RiC7Tune ().botMaxNodes [2] == 7 );
    CHECK ( RiC7Tune ().implantCustomersMax [0] == 9 );                      // fixed up to min
    CHECK ( w.size () == 2 );
    RiC7TuneReset ();
}

static void TestRansom ()
{
    RiC7TuneReset ();
    CHECK ( RiC7Tier ( 0.0f, 3 ) == 1 && RiC7Tier ( 2.0f, 3 ) == 2 && RiC7Tier ( 9.0f, 3 ) == 3 && RiC7Tier ( 3.0f, 2 ) == 2 );

    CHECK ( RiRansomDemand ( 20, 1, 1.0f ) == 12000 );
    CHECK ( RiRansomDemand ( 20, 3, 1.0f ) == 19200 );
    CHECK ( RiRansomDemand ( 1, 1, 1.0f ) == 6000 );                  // size floor 0.5
    CHECK ( RiRansomDemand ( 200, 3, 1.0f ) == 38400 );               // size cap 2.0
    CHECK ( RiRansomDemand ( 1, 1, 0.1f ) == 3000 );                  // demand floor
    CHECK ( RiRansomDemand ( 200, 3, 5.0f ) == 45000 );               // demand cap
    CHECK ( RiRansomDemand ( 20, 2, 0.8f ) == 12500 );                // Elite payment knob, rounded to 100

    // restore is faster on better-defended and bigger systems, slower at higher tiers
    CHECK ( RiRansomRestoreStep ( 5, 1.0f, 1 ) > RiRansomRestoreStep ( 1, 1.0f, 1 ) );
    CHECK ( RiRansomRestoreStep ( 2, 1.5f, 1 ) > RiRansomRestoreStep ( 2, 1.0f, 1 ) );
    CHECK ( RiRansomRestoreStep ( 2, 1.0f, 3 ) < RiRansomRestoreStep ( 2, 1.0f, 2 ) );
    CHECK ( RiRansomRestoreStep ( 2, 1.0f, 2 ) < RiRansomRestoreStep ( 2, 1.0f, 1 ) );

    RiRansomCase c; c.tier = 1; c.hours = 0; c.progress = 0; c.restoreStep = 10.0f; c.demand = 9000; c.payMod = 100;
    CHECK ( RiRansomPayChance ( c ) == 20 );
    c.hours = 12; c.progress = 50.0f;
    CHECK ( RiRansomPayChance ( c ) == 20 );                          // 20 x 2 x 0.5
    c.payMod = 0;
    CHECK ( RiRansomPayChance ( c ) == 0 );                           // banks and Government never pay

    // a case that is never paid ends restored when progress reaches 100
    c.hours = 0; c.progress = 0; c.payMod = 100;
    int r = RI_RANSOM_OPEN, steps = 0;
    while ( r == RI_RANSOM_OPEN && steps < 100 ) { r = RiRansomStep ( c, 999 ); ++steps; }
    CHECK ( r == RI_RANSOM_RESTORED && steps == 10 );

    // a slow restore runs into the deadline
    c.hours = 0; c.progress = 0; c.restoreStep = 0.5f;
    r = RI_RANSOM_OPEN; steps = 0;
    while ( r == RI_RANSOM_OPEN && steps < 100 ) { r = RiRansomStep ( c, 999 ); ++steps; }
    CHECK ( r == RI_RANSOM_REFUSED && steps == 48 );

    // a low roll pays at once
    c.hours = 0; c.progress = 0; c.restoreStep = 3.0f;
    CHECK ( RiRansomStep ( c, 0 ) == RI_RANSOM_PAID );

    RiC7Get ().Clear ();
    CHECK ( !RiRansomOnCooldown ( "Acme", 100 ) );
    RiRansomSetCooldown ( "Acme", 100 );
    CHECK ( RiRansomOnCooldown ( "Acme", 129 ) && !RiRansomOnCooldown ( "Acme", 130 ) && !RiRansomOnCooldown ( "Other", 110 ) );
}

static void TestBotnet ()
{
    RiC7TuneReset ();
    CHECK ( RiBotMaxNodes ( 1 ) == 10 && RiBotMaxNodes ( 3 ) == 50 );
    CHECK ( RiBotNodeDiscovery ( 1, 0, false, 1.0f ) == 40 );
    CHECK ( RiBotNodeDiscovery ( 3, 0, false, 1.0f ) == 20 );
    CHECK ( RiBotNodeDiscovery ( 1, 25, false, 1.0f ) == 60 );        // +2 % at 25 days
    CHECK ( RiBotNodeDiscovery ( 1, 0, true, 1.0f ) == 60 );          // renting x1.5
    CHECK ( RiBotNodeDiscovery ( 1, 0, false, 1.4f ) == 56 );         // Elite knob
    CHECK ( RiBotDailyRent ( 0, 1, 1.0f ) == 0 );
    CHECK ( RiBotDailyRent ( 10, 1, 1.0f ) == 450 );
    CHECK ( RiBotDailyRent ( 25, 2, 1.0f ) == 1294 );
    CHECK ( RiBotFloodMinutes ( 4 ) == 0 && RiBotFloodMinutes ( 10 ) == 4 && RiBotFloodMinutes ( 50 ) == 20 && RiBotFloodMinutes ( 500 ) == 20 );
    CHECK ( fabs ( RiBotFloodTraceMult () - 0.5f ) < 1e-6 );
}

static void TestImplant ()
{
    RiC7TuneReset ();
    CHECK ( RiImplantMax ( 1 ) == 1 && RiImplantMax ( 2 ) == 2 && RiImplantMax ( 3 ) == 2 );
    CHECK ( RiImplantIncubation ( 1 ) == 10 && RiImplantIncubation ( 2 ) == 7 );
    CHECK ( RiImplantDiscovery ( 1, 1.0f ) == 60 && RiImplantDiscovery ( 2, 0.7f ) == 28 );
    for ( int roll = 0; roll < 50; ++roll ) {
        int n1 = RiImplantCustomers ( 1, roll ), n2 = RiImplantCustomers ( 2, roll );
        CHECK ( n1 >= 5 && n1 <= 8 && n2 >= 8 && n2 <= 12 );
    }
    CHECK ( RiImplantSaleValue ( 8, 1.0f ) == 12000 && RiImplantSaleValue ( 0, 1.0f ) == 0 );

    RiImplant m; m.tier = 1; m.days = 0; m.shipped = false; m.customers = 6; m.found = 3; m.sold = false; m.exposed = false;
    CHECK ( !RiImplantShouldExpose ( m ) );
    m.shipped = true;
    CHECK ( RiImplantShouldExpose ( m ) );
    m.found = 2;
    CHECK ( !RiImplantShouldExpose ( m ) );
    m.doors.push_back ( "1.2.3.4|upd_a" );
    m.sold = true;
    CHECK ( !RiImplantFinished ( m ) );
    m.doors.clear ();
    CHECK ( RiImplantFinished ( m ) );
    m.shipped = false;
    CHECK ( !RiImplantFinished ( m ) );
}

static void TestSave ()
{
    RiC7State &s = RiC7Get ();
    s.Clear ();
    RiRansomCase c; c.ip = "1.2.3.4"; c.company = "Acme Systems"; c.tier = 2; c.hours = 7; c.progress = 21.5f; c.restoreStep = 2.786f; c.demand = 11700; c.payMod = 130;
    s.cases.push_back ( c );
    s.cooldowns.push_back ( std::make_pair ( std::string ( "Acme Systems" ), 455 ) );
    s.hourCounter = 17;
    RiBotNode n; n.ip = "5.6.7.8"; n.age = 12; s.nodes.push_back ( n ); n.ip = "9.9.9.9"; n.age = 0; s.nodes.push_back ( n );
    s.botTier = 2; s.renting = true; s.floodCooldownEnd = 123456789012ll; s.floodTarget = "4.4.4.4"; s.floodEnd = 99; s.floodMonitorMask = 5;
    RiImplant m; m.vendor = "Vendor Soft"; m.ip = "7.7.7.7"; m.tier = 2; m.days = 4; m.shipped = true; m.customers = 9; m.found = 1; m.sold = true; m.exposed = false;
    m.doors.push_back ( "1.1.1.1|upd_abcd" ); m.doors.push_back ( "2.2.2.2|upd_wxyz" );
    s.implants.push_back ( m );

    FILE *f = tmpfile ();
    CHECK ( f != NULL );
    if ( !f ) return;
    RiC7SaveRansom ( f ); RiC7SaveBotnet ( f ); RiC7SaveSupply ( f );
    long size = ftell ( f );
    rewind ( f );
    s.Clear ();
    CHECK ( RiC7LoadRansom ( f, 1 ) && RiC7LoadBotnet ( f, 1 ) && RiC7LoadSupply ( f, 1 ) );
    CHECK ( ftell ( f ) == size );
    CHECK ( s.cases.size () == 1 && s.cases [0].company == "Acme Systems" && s.cases [0].demand == 11700 && s.cases [0].payMod == 130 );
    CHECK ( fabs ( s.cases [0].progress - 21.5f ) < 0.001f && fabs ( s.cases [0].restoreStep - 2.786f ) < 0.001f );
    CHECK ( s.cooldowns.size () == 1 && s.cooldowns [0].second == 455 && s.hourCounter == 17 );
    CHECK ( s.nodes.size () == 2 && s.nodes [0].age == 12 && s.nodes [1].ip == "9.9.9.9" );
    CHECK ( s.botTier == 2 && s.renting && s.floodCooldownEnd == 123456789012ll && s.floodTarget == "4.4.4.4" && s.floodEnd == 99 && s.floodMonitorMask == 5 );
    CHECK ( s.implants.size () == 1 && s.implants [0].vendor == "Vendor Soft" && s.implants [0].shipped && s.implants [0].sold && !s.implants [0].exposed && s.implants [0].customers == 9 );
    CHECK ( s.implants [0].doors.size () == 2 && s.implants [0].doors [1] == "2.2.2.2|upd_wxyz" );

    // truncated payload fails cleanly
    fclose ( f );
    s.Clear (); s.cases.push_back ( c );
    f = tmpfile ();
    RiC7SaveRansom ( f );
    long full = ftell ( f );
    rewind ( f );
    char buf [1024]; size_t got = fread ( buf, 1, sizeof ( buf ), f );
    fclose ( f );
    CHECK ( (long) got == full && full > 8 );
    f = tmpfile ();
    fwrite ( buf, 1, got - 3, f );
    rewind ( f );
    CHECK ( !RiC7LoadRansom ( f, 1 ) );
    fclose ( f );
    s.Clear ();
}

// Pacing. Normal speed runs one game second per real second and players fast-forward through
// waits, so income per game day says little. The fair yardstick is credits per break-in: each
// tool use costs about the effort of one contract (find, crack, get admin, clean the logs).
// Bands from the spec, against a contract's mid pay at the stage the tool is bought:
//   Ransomware  expected 0.9x to 2x a contract per case (paid demand 2x to 5x: high payout)
//   Botnet      lifetime rent of one node 0.1x to 0.5x a contract (a side line)
//   Implant     expected sale 0.4x to 1.5x a contract per plant (the logins are the real prize)
static void TestPacing ()
{
    CHECK ( LoadBase () );

    const double contract [3] = { 3000.0, 7000.0, 14000.0 };    // mid pay early, mid, late game
    const int CASES = 20000;
    double paidRate [3], evCase [3];
    printf ( "c7 pacing (Agent difficulty), credits per break-in:\n" );
    for ( int tier = 1; tier <= 3; ++tier ) {
        int paid = 0; double credits = 0, demands = 0;
        for ( int i = 0; i < CASES; ++i ) {
            RiRansomCase c; c.tier = tier; c.hours = 0; c.progress = 0; c.payMod = 100;
            int sec = 1 + Roll ( 5 ), size = 5 + Roll ( 36 );
            c.restoreStep = RiRansomRestoreStep ( sec, size > 30 ? 1.25f : 1.0f, tier );
            c.demand = RiRansomDemand ( size, tier, 1.0f );
            demands += c.demand;
            int r = RI_RANSOM_OPEN;
            while ( r == RI_RANSOM_OPEN ) r = RiRansomStep ( c, Roll ( 1000 ) );
            if ( r == RI_RANSOM_PAID ) { ++paid; credits += c.demand; }
        }
        int t = tier - 1;
        paidRate [t] = (double) paid / CASES;
        evCase [t] = credits / CASES;
        double demandAvg = demands / CASES;

        double life = 1000.0 / RiBotNodeDiscovery ( tier, 0, true, 1.0f );          // days a rented node lasts
        double node = life * RiBotDailyRent ( 1, tier, 1.0f );

        printf ( "  V%d ransom: paid %2.0f%%, demand %6.0f, expected %6.0f (%.2fx) | botnet node: %3.0f days, %5.0f (%.2fx) | contract %5.0f\n",
                 tier, paidRate [t] * 100.0, demandAvg, evCase [t], evCase [t] / contract [t], life, node, node / contract [t], contract [t] );

        CHECK ( evCase [t] > 0.9 * contract [t] && evCase [t] < 2.0 * contract [t] );
        CHECK ( demandAvg > 1.3 * contract [t] && demandAvg < 5.0 * contract [t] );
        CHECK ( node > 0.1 * contract [t] && node < 0.5 * contract [t] );
    }
    CHECK ( paidRate [0] > 0.2 && paidRate [0] < 0.5 );
    CHECK ( paidRate [1] > paidRate [0] && paidRate [2] > paidRate [1] && paidRate [2] < 0.9 );

    for ( int t = 1; t <= 2; ++t ) {
        double survive = pow ( 1.0 - RiImplantDiscovery ( t, 1.0f ) / 1000.0, RiImplantIncubation ( t ) );
        double avgCustomers = ( RiC7Tune ().implantCustomersMin [t - 1] + RiC7Tune ().implantCustomersMax [t - 1] ) / 2.0;
        double sale = survive * RiImplantSaleValue ( (int) ( avgCustomers + 0.5 ), 1.0f );
        double yard = contract [t];                                   // bought mid (V1) or late (V2)
        printf ( "  implant V%d: survives %2.0f%%, expected sale %6.0f (%.2fx) plus %.1f customer logins\n", t, survive * 100.0, sale, sale / yard, avgCustomers );
        CHECK ( survive > 0.5 && survive < 0.9 );
        CHECK ( sale > 0.4 * yard && sale < 1.5 * yard );
    }
    // the V1 tools pay for themselves in a handful of uses
    CHECK ( 9000 / evCase [0] < 4.0 );
}

int main ()
{
    TestDataMatchesDefaults ();
    TestTuningMerge ();
    TestRansom ();
    TestBotnet ();
    TestImplant ();
    TestSave ();
    TestPacing ();
    if ( g_failures ) { printf ( "ri_c7_tests: %d failure(s)\n", g_failures ); return 1; }
    printf ( "ri_c7_tests: all passed\n" );
    return 0;
}
