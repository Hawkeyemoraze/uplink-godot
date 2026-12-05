// ReImagined (C8): tests for dirty money, the tumbler and (later) stuffing and exchange prices.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "reimagined/data/rijson.h"
#include "reimagined/c8/c8rules.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

static bool LoadJson ( const char *path, RiJson &root )
{
    std::string text, error;
    if ( !RiReadWholeFile ( path, text ) ) { printf ( "cannot read %s\n", path ); return false; }
    if ( !RiJsonParse ( text, root, error ) ) { printf ( "%s: %s\n", path, error.c_str () ); return false; }
    return true;
}

static void TestShippedData ()
{
    RiC8Tuning defaults, t;
    RiJson root;
    CHECK ( LoadJson ( RI_CONTENT_DIR "/data/c8/base.json", root ) );
    std::vector<std::string> w;
    RiC8TuningMerge ( root, "base.json", t, w );
    CHECK ( w.empty () );
    for ( size_t i = 0; i < w.size (); ++i ) printf ( "  %s\n", w [i].c_str () );

    // The shipped file says what the code defaults say (so a missing data folder plays the same).
    CHECK ( t.receiptPer == defaults.receiptPer && t.receiptMax == defaults.receiptMax );
    CHECK ( t.dailyPer == defaults.dailyPer && t.dailyMax == defaults.dailyMax );
    CHECK ( t.dirtyMissions == defaults.dirtyMissions );
    for ( int i = 0; i < RI_TUMBLER_VERSIONS; ++i ) {
        CHECK ( t.tumbler [i].fee == defaults.tumbler [i].fee );
        CHECK ( t.tumbler [i].dailyCap == defaults.tumbler [i].dailyCap );
        CHECK ( t.tumbler [i].settleHours == defaults.tumbler [i].settleHours );
        CHECK ( t.tumbler [i].leadChance == defaults.tumbler [i].leadChance );
        CHECK ( t.tumbler [i].autoMode == defaults.tumbler [i].autoMode );
    }

    for ( int i = 0; i < RI_TUMBLER_VERSIONS; ++i ) CHECK ( t.stuffSameDb [i] == defaults.stuffSameDb [i] );
    CHECK ( t.stuffPerCode == defaults.stuffPerCode && t.stuffCodesMax == defaults.stuffCodesMax );
    CHECK ( t.stuffPerOtherDb == defaults.stuffPerOtherDb && t.stuffOtherMax == defaults.stuffOtherMax );
    CHECK ( t.stuffCap == defaults.stuffCap && t.stuffPolicyBase == defaults.stuffPolicyBase && t.stuffPolicyPerLevel == defaults.stuffPolicyPerLevel );
    CHECK ( t.stuffTicksPerDifficulty == defaults.stuffTicksPerDifficulty && t.stuffLockoutHours == defaults.stuffLockoutHours );
    CHECK ( t.dbChanceInternal == defaults.dbChanceInternal && t.dbChanceMainframe == defaults.dbChanceMainframe );
    CHECK ( t.dbEncryptChance == defaults.dbEncryptChance && t.dbSizeMin == defaults.dbSizeMin && t.dbSizeMax == defaults.dbSizeMax );

    // Difficulty knobs exist and patch the presets.
    RiJson diff;
    CHECK ( LoadJson ( RI_CONTENT_DIR "/data/difficulty/c8.json", diff ) );
    const RiJson *knobs = diff.Get ( "knobs" );
    CHECK ( knobs && knobs->Get ( "c8_dirty_heat" ) && knobs->Get ( "c8_market_price" ) && knobs->Get ( "c8_stuff_chance" ) );
}

static void TestMerge ()
{
    RiC8Tuning t;
    RiJson root;
    std::string error;
    CHECK ( RiJsonParse ( "{ \"dirty\": { \"receipt_per\": 1000, \"daily_max\": -3, \"missions\": { \"stealfile\": 0.25, \"frameuser\": 7 } },"
                          "  \"tumbler\": { \"versions\": [ { \"fee\": 0.2 }, 5 ] } }", root, error ) );
    std::vector<std::string> w;
    RiC8TuningMerge ( root, "mod", t, w );
    CHECK ( t.receiptPer == 1000 );
    CHECK ( t.dailyMax == 6 );                          // bad value kept
    CHECK ( RiDirtyMissionShare ( t, "stealfile" ) == 0.25 );
    CHECK ( RiDirtyMissionShare ( t, "frameuser" ) == 0.5 );
    CHECK ( t.tumbler [0].fee == 0.2 && t.tumbler [0].dailyCap == 25000 );
    CHECK ( w.size () == 3 );
}

static void TestHeat ()
{
    RiC8Tuning t;
    CHECK ( RiDirtyReceiptHeat ( t, 0, 1.0 ) == 0.0 );
    CHECK ( RiDirtyReceiptHeat ( t, 1, 1.0 ) == 1.0 );
    CHECK ( RiDirtyReceiptHeat ( t, 4000, 1.0 ) == 1.0 );
    CHECK ( RiDirtyReceiptHeat ( t, 4001, 1.0 ) == 2.0 );
    CHECK ( RiDirtyReceiptHeat ( t, 20000, 1.0 ) == 5.0 );
    CHECK ( RiDirtyReceiptHeat ( t, 1000000, 1.0 ) == 8.0 );
    CHECK ( RiDirtyReceiptHeat ( t, 20000, 0.5 ) == 2.5 );
    CHECK ( RiDirtyReceiptHeat ( t, 20000, 0.0 ) == 0.0 );

    CHECK ( RiDirtyDailyHeat ( t, 24999, 1.0 ) == 0.0 );
    CHECK ( RiDirtyDailyHeat ( t, 50000, 1.0 ) == 2.0 );        // cancels the normal 2/day decay
    CHECK ( RiDirtyDailyHeat ( t, 10000000, 1.0 ) == 6.0 );
    CHECK ( RiDirtyDailyHeat ( t, 150000, 1.5 ) == 9.0 );

    CHECK ( RiDirtyMissionShare ( t, RiMissionTypeName ( 7 ) ) == 1.0 );     // change account
    CHECK ( RiDirtyMissionShare ( t, RiMissionTypeName ( 5 ) ) == 0.5 );     // frame user
    CHECK ( RiDirtyMissionShare ( t, RiMissionTypeName ( 1 ) ) == 0.0 );     // steal file stays clean
    CHECK ( RiDirtyMissionShare ( t, RiMissionTypeName ( 999 ) ) == 0.0 );
}

static void TestLedger ()
{
    RiC8Tuning t;
    RiDirtyLedger l;
    l.dirty = 100000;

    // Daily cap per version, per day
    CHECK ( RiTumblerAllowance ( t, l, 1, 100000, 10 ) == 25000 );
    CHECK ( RiTumblerAllowance ( t, l, 2, 100000, 10 ) == 80000 );
    CHECK ( RiTumblerAllowance ( t, l, 3, 100000, 10 ) == 100000 );
    CHECK ( RiTumblerAllowance ( t, l, 0, 100000, 10 ) == 0 );

    CHECK ( RiTumblerFee ( t, 1, 10000 ) == 1200 );
    CHECK ( RiTumblerFee ( t, 2, 10000 ) == 800 );
    CHECK ( RiTumblerFee ( t, 3, 10001 ) == 501 );               // rounded up, never free
    CHECK ( RiTumblerFee ( t, 3, 1 ) == 1 );

    CHECK ( RiTumblerLaunder ( t, l, 1, 20000, 240, 10 ) == 20000 );
    CHECK ( l.dirty == 80000 && l.PendingTotal () == 20000 && l.Exposure () == 100000 );
    CHECK ( RiTumblerAllowance ( t, l, 1, 100000, 10 ) == 5000 );
    CHECK ( RiTumblerAllowance ( t, l, 1, 100000, 11 ) == 25000 );     // new day

    long long settled = -1;
    CHECK ( RiTumblerSettle ( l, 251, &settled ) == 0 && settled == 0 );
    CHECK ( RiTumblerSettle ( l, 252, &settled ) == 1 && settled == 20000 );
    CHECK ( l.PendingTotal () == 0 && l.launderedTotal == 20000 );

    // Spent money is gone: dirty first, then the newest batch
    RiTumblerLaunder ( t, l, 3, 30000, 300, 12 );
    CHECK ( l.dirty == 50000 && l.PendingTotal () == 30000 );
    RiDirtyClampToBalance ( l, 60000 );
    CHECK ( l.dirty == 30000 && l.PendingTotal () == 30000 );
    RiDirtyClampToBalance ( l, 10000 );
    CHECK ( l.dirty == 0 && l.PendingTotal () == 10000 );
    RiDirtyClampToBalance ( l, -500 );
    CHECK ( l.Exposure () == 0 );
}

static void TestBalanceRules ()
{
    // Spec rule 4: laundering is cheaper than 10% and never free.
    RiC8Tuning t;
    for ( int v = 1; v <= RI_TUMBLER_VERSIONS; ++v ) {
        CHECK ( t.tumbler [v - 1].fee > 0.0 );
        CHECK ( t.tumbler [v - 1].fee <= 0.12 );
        if ( v > 1 ) {
            CHECK ( t.tumbler [v - 1].fee < t.tumbler [v - 2].fee );
            CHECK ( t.tumbler [v - 1].dailyCap > t.tumbler [v - 2].dailyCap );
            CHECK ( t.tumbler [v - 1].leadChance < t.tumbler [v - 2].leadChance );
        }
    }
    // A typical 20,000 ransom: laundering on V2 costs 1,600 and avoids +5 receipt heat.
    CHECK ( RiTumblerFee ( t, 2, 20000 ) == 1600 );
    CHECK ( RiDirtyReceiptHeat ( t, 20000, 1.0 ) == 5.0 );
}

int main ()
{
    TestShippedData ();
    TestMerge ();
    TestHeat ();
    TestLedger ();
    TestBalanceRules ();
    if ( failures ) { printf ( "%d failure(s)\n", failures ); return 1; }
    printf ( "ri_c8_tests: all passed\n" );
    return 0;
}
