// ReImagined (A10): tests for the achievements framework and the stats rows.

#include <stdio.h>
#include <string.h>

#include "reimagined/achievements/achievements.h"
#include "reimagined/achievements/statsrows.h"
#include "reimagined/data/rijson.h"
#include "reimagined/stats/lifestats.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

static bool Add ( const char *json, std::string *err = 0 )
{
    RiJson j; std::string e;
    bool ok = RiJsonParse ( json, j, e );
    CHECK ( ok );
    if ( !ok ) return false;
    std::string error;
    bool r = RiAchAddFromJson ( j, error );
    if ( err ) *err = error;
    return r;
}

int main ()
{
    RiStatsSetFile ( "" );                      // memory only
    RiAchClear ();

    CHECK ( Add ( "{ \"id\": \"award.one\", \"award\": 0, \"title\": \"One\", \"description\": \"d\" }" ) );
    CHECK ( Add ( "{ \"id\": \"award.three\", \"award\": 3, \"title\": \"Three\" }" ) );
    CHECK ( Add ( "{ \"id\": \"stat.conn\", \"stat\": \"a4.connections\", \"min\": 5, \"title\": \"Conn\" }" ) );
    CHECK ( RiAchCount () == 3 );

    std::string err;
    CHECK ( !Add ( "{ \"title\": \"no id\", \"award\": 1 }", &err ) && !err.empty () );
    CHECK ( !Add ( "{ \"id\": \"bad bit\", \"award\": 1 }", &err ) );
    CHECK ( !Add ( "{ \"id\": \"bad.award\", \"award\": 40 }", &err ) );
    CHECK ( !Add ( "{ \"id\": \"nothing\" }", &err ) );
    CHECK ( RiAchCount () == 3 );

    // patch and remove by id
    CHECK ( Add ( "{ \"id\": \"award.one\", \"title\": \"Uno\" }" ) );
    CHECK ( RiAchFind ( "award.one" ) && RiAchFind ( "award.one" )->title == "Uno" && RiAchFind ( "award.one" )->description == "d" );
    CHECK ( Add ( "{ \"id\": \"award.three\", \"remove\": true }" ) );
    CHECK ( RiAchCount () == 2 && !RiAchFind ( "award.three" ) );

    // evaluation
    std::vector<int> newly;
    CHECK ( RiAchEvaluate ( 0, newly ) == 0 && RiAchUnlockedCount () == 0 );
    CHECK ( RiAchEvaluate ( 1u << 0, newly ) == 1 && newly.size () == 1 && RiAchAt ( newly [0] )->id == "award.one" );
    CHECK ( RiAchUnlocked ( "award.one" ) && !RiAchUnlocked ( "stat.conn" ) );
    newly.clear ();
    CHECK ( RiAchEvaluate ( 1u << 0, newly ) == 0 );             // not twice
    RiStatAdd ( "a4.connections", 4 );
    CHECK ( RiAchEvaluate ( 0, newly ) == 0 );
    RiStatAdd ( "a4.connections", 1 );
    CHECK ( RiAchEvaluate ( 0, newly ) == 1 && RiAchUnlockedCount () == 2 );

    // stats rows
    CHECK ( RiStatsFormatTime ( 43500 ) == "12:05" && RiStatsFormatTime ( -5 ) == "0:00" && RiStatsFormatTime ( 59 ) == "0:00" );
    std::map<std::string, long long> s;
    s ["a3.saves"] = 7;
    s ["a10.seconds_played"] = 3660;
    s ["zz.custom"] = 2;
    s ["ach.award.one"] = 1;
    s ["a3.deaths_normal"] = 0;
    std::vector<RiStatRow> rows;
    RiStatsBuildRows ( s, false, rows );
    CHECK ( rows.size () == 3 );                                  // time, saves, custom (no zero, no ach.*)
    CHECK ( rows [0].label == "Time played (h:mm)" && rows [0].value == "1:01" );
    CHECK ( rows [1].label == "Saves" && rows [1].value == "7" );
    CHECK ( rows [2].label == "zz.custom" );
    rows.clear ();
    RiStatsBuildRows ( s, true, rows );
    CHECK ( rows.size () > 20 );
    CHECK ( RiStatsKnownLabel ( "a3.saves" ) && !RiStatsKnownLabel ( "nope" ) );

    if ( failures ) { printf ( "%d failure(s)\n", failures ); return 1; }
    printf ( "ri_a10_tests: all passed\n" );
    return 0;
}
