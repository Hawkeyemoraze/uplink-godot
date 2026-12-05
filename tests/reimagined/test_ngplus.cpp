// ReImagined (B3): tests for the New Game+ rules (profile file, levels, perk slots, overlay).

#include <stdio.h>

#include <string>

#include "reimagined/ngplus/ngrules.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

int main ()
{
    RiNgLevels l;
    RiNgProfile p;
    CHECK ( !p.Any () && RiNgHighestLevel ( p, l ) == 0 && RiNgPerkSlots ( p ) == 0 );

    // first ending, from an ordinary game: level 1 and one perk on offer
    CHECK ( RiNgProfileRecord ( p, "arunmor", 0, "Agent One", "date 1" ) );
    CHECK ( p.Any () && p.maxLevel == 0 && RiNgHighestLevel ( p, l ) == 1 && RiNgPerkSlots ( p ) == 1 );
    CHECK ( !RiNgProfileRecord ( p, "arunmor", 0, "Agent One", "date 1" ) );           // nothing new
    // a second distinct ending at level 1: level 2 and two perks
    CHECK ( RiNgProfileRecord ( p, "echoes", 1, "Agent Two", "date\n2" ) );
    CHECK ( p.maxLevel == 1 && RiNgHighestLevel ( p, l ) == 2 && RiNgPerkSlots ( p ) == 2 && p.lastDate == "date 2" );
    CHECK ( RiNgProfileRecord ( p, "sinkhole", 2, "Agent Three", "d3" ) && RiNgProfileRecord ( p, "arc_busted", 3, "Agent Four", "d4" ) );
    CHECK ( RiNgHighestLevel ( p, l ) == 3 && RiNgPerkSlots ( p ) == 3 );               // both capped at 3
    CHECK ( !RiNgProfileRecord ( p, "", 0, "x", "y" ) && !RiNgProfileRecord ( p, "two words", 0, "x", "y" ) );

    // file round trip
    std::string path = "ri_ngplus_test.txt";
    CHECK ( RiNgProfileWrite ( path, p ) );
    RiNgProfile q;
    CHECK ( RiNgProfileRead ( path, q ) );
    CHECK ( q.endings == p.endings && q.maxLevel == p.maxLevel && q.lastHandle == "Agent Four" && q.lastEnding == "arc_busted" && q.lastDate == "d4" );
    CHECK ( RiNgProfileWrite ( path, q ) && RiNgProfileRead ( path, q ) && q.endings.size () == 4 );    // overwrite works
    remove ( path.c_str () );
    RiNgProfile none;
    CHECK ( !RiNgProfileRead ( "ri_ngplus_missing.txt", none ) && !none.Any () );

    // overlay
    CHECK ( RiNgTraceSpeed ( 20, 0, l ) == 20 && RiNgTraceSpeed ( 20, 1, l ) == 18 && RiNgTraceSpeed ( 20, 3, l ) == 14 );
    CHECK ( RiNgTraceSpeed ( -1, 3, l ) == -1 && RiNgTraceSpeed ( 0, 3, l ) == 0 && RiNgTraceSpeed ( 1, 3, l ) == 1 );
    CHECK ( RiNgSecurityLevel ( 1, 2, l ) == 3 && RiNgSecurityLevel ( 4, 3, l ) == 5 && RiNgSecurityLevel ( 0, 3, l ) == 0 && RiNgSecurityLevel ( 3, 0, l ) == 3 );
    CHECK ( RiNgPayment ( 10000, 0, l ) == 10000 && RiNgPayment ( 10000, 1, l ) == 11000 && RiNgPayment ( 10000, 3, l ) == 13000 && RiNgPayment ( 0, 3, l ) == 0 );
    CHECK ( RiNgAggression ( 0, l ) == 1.0 && RiNgAggression ( 2, l ) == 1.5 );

    if ( failures ) { printf ( "ri_ngplus_tests: %d failure(s)\n", failures ); return 1; }
    printf ( "ri_ngplus_tests: all passed\n" );
    return 0;
}
