// ReImagined: unit tests for A4 routes and remembered credentials.

#include <stdio.h>
#include <string.h>

#include "reimagined/core/saveext.h"
#include "reimagined/routes/routes.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static std::vector<std::string> R ( std::initializer_list<const char *> l )
{
    std::vector<std::string> v;
    for ( const char *s : l ) v.push_back ( s );
    return v;
}

int main ()
{
    RiRoutesResetAll ();
    CHECK ( RiRouteCount () == 0 && RiRouteLast ().empty () );

    CHECK ( RiRouteSave ( "  Bank run ", R ( { "127.0.0.1", "10.0.0.1", "10.0.0.2" } ) ) );
    CHECK ( RiRouteCount () == 1 && RiRouteAt ( 0 )->name == "Bank run" );
    CHECK ( RiRouteFind ( "bank RUN" ) != NULL );
    CHECK ( RiRouteSave ( "BANK RUN", R ( { "127.0.0.1", "10.9.9.9" } ) ) );          // replace, same slot
    CHECK ( RiRouteCount () == 1 && RiRouteAt ( 0 )->ips.size () == 2 && RiRouteAt ( 0 )->name == "BANK RUN" );
    CHECK ( !RiRouteSave ( "", R ( { "a" } ) ) );
    CHECK ( !RiRouteSave ( "x", R ( {} ) ) );
    CHECK ( !RiRouteSave ( "!!!", R ( { "a" } ) ) );
    CHECK ( RiRouteAt ( 5 ) == NULL );

    for ( int i = 1; i < RI_ROUTES_MAX; ++i ) { char n [16]; snprintf ( n, sizeof ( n ), "r%d", i ); CHECK ( RiRouteSave ( n, R ( { "a", "b" } ) ) ); }
    CHECK ( RiRouteCount () == RI_ROUTES_MAX );
    CHECK ( !RiRouteSave ( "overflow", R ( { "a", "b" } ) ) );
    CHECK ( RiRouteRemove ( "r5" ) && !RiRouteRemove ( "r5" ) && RiRouteCount () == RI_ROUTES_MAX - 1 );

    RiRouteNoteConnected ( R ( { "127.0.0.1", "1.1.1.1", "2.2.2.2" } ) );
    RiRouteNoteConnected ( R ( { "only-one" } ) );                                    // single hop is kept (caller filters)
    CHECK ( RiRouteLast ().size () == 1 );
    RiRouteNoteConnected ( R ( { "127.0.0.1", "1.1.1.1", "2.2.2.2" } ) );

    CHECK ( RiCredGet ( "9.9.9.9" ) == NULL );
    RiCredRemember ( "9.9.9.9", "admin", "pw1" );
    RiCredRemember ( "9.9.9.9", "", "onlypw" );
    RiCredRemember ( "9.9.9.9", "admin", "pw1" );                                     // duplicate moves to front
    CHECK ( RiCredGet ( "9.9.9.9" )->size () == 2 && (*RiCredGet ( "9.9.9.9" )) [0].pass == "pw1" );
    for ( int i = 0; i < 10; ++i ) { char p [16]; snprintf ( p, sizeof ( p ), "p%d", i ); RiCredRemember ( "8.8.8.8", "u", p ); }
    CHECK ( RiCredGet ( "8.8.8.8" )->size () == RI_CREDS_PER_IP && (*RiCredGet ( "8.8.8.8" )) [0].pass == "p9" );
    RiCredRemember ( "7.7.7.7", "u", "" );                                            // empty password ignored
    CHECK ( RiCredGet ( "7.7.7.7" ) == NULL );
    CHECK ( RiCredForget ( "9.9.9.9", 1 ) && RiCredGet ( "9.9.9.9" )->size () == 1 && !RiCredForget ( "9.9.9.9", 5 ) );

    // save extension round trip
    const char *file = "ri_a4_test.bin";
    FILE *f = fopen ( file, "wb" );
    CHECK ( f && RiSaveExtWriteChunk ( f ) );
    fclose ( f );
    RiRoutesResetAll ();
    RiSaveExtResetAll ();
    CHECK ( RiRouteCount () == 0 && RiCredGet ( "8.8.8.8" ) == NULL );
    f = fopen ( file, "rb" );
    CHECK ( f && RiSaveExtReadChunk ( f ) );
    fclose ( f );
    CHECK ( RiRouteCount () == RI_ROUTES_MAX - 1 && RiRouteFind ( "bank run" ) != NULL );
    CHECK ( RiRouteLast ().size () == 3 && RiRouteLast () [2] == "2.2.2.2" );
    CHECK ( RiCredGet ( "8.8.8.8" ) && RiCredGet ( "8.8.8.8" )->size () == RI_CREDS_PER_IP );
    CHECK ( RiCredGet ( "9.9.9.9" ) && (*RiCredGet ( "9.9.9.9" )) [0].user == "admin" );
    remove ( file );

    // empty state writes no blocks (shouldSave) and loads as defaults
    RiRoutesResetAll ();
    f = fopen ( file, "wb" );
    CHECK ( f && RiSaveExtWriteChunk ( f ) );
    fclose ( f );
    f = fopen ( file, "rb" );
    CHECK ( f && RiSaveExtReadChunk ( f ) );
    fclose ( f );
    CHECK ( RiRouteCount () == 0 );
    remove ( file );

    printf ( g_failures ? "%d FAILED\n" : "all A4 tests passed\n", g_failures );
    return g_failures ? 1 : 0;
}
