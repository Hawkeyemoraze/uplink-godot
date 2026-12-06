// ReImagined (saves v2): unit tests for the JSON writer and JSON save blocks
// (uplink/src/reimagined/core/savejson.h). Plain checks, exit code = failures.
#include <stdio.h>
#include <string>

#include "reimagined/core/registrar.h"
#include "reimagined/core/savejson.h"
#include "reimagined/data/rijson.h"

static int g_failures = 0, g_checks = 0;
#define CHECK(cond) do { ++g_checks; if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

// ---- test blocks ----
static int    g_count = 0;
static std::string g_name = "default";
static RiJson Count_Save () { return RiJson::Object ().Set ( "count", RiJson::Num ( g_count ) ).Set ( "name", RiJson::Str ( g_name ) ); }
static bool   Count_Load ( const RiJson &d, int v ) { if ( v != 3 ) return false; g_count = d.GetInt ( "count", -5 ); g_name = d.GetString ( "name", "none" ); return true; }
static void   Count_Reset () { g_count = 0; g_name = "default"; }
// v1 stored {"n": x}; v2 renamed it to "count"; v3 added "name" (a default covers it, but v2->v3 is still a step)
static bool Count_1to2 ( RiJson &d ) { const RiJson *n = d.Get ( "n" ); if ( !n ) return false; RiJson v = *n; d.Remove ( "n" ); d.Set ( "count", v ); return true; }
static bool Count_2to3 ( RiJson & ) { return true; }
RI_REGISTER_JSON_BLOCK ( "TEST.count", 3, Count_Save, Count_Load, Count_Reset );
RI_REGISTER_JSON_MIGRATION ( "TEST.count", 1, Count_1to2 );
RI_REGISTER_JSON_MIGRATION ( "TEST.count", 2, Count_2to3 );

static bool g_otherLoaded = false;
static RiJson Other_Save () { return RiJson::Array ().Push ( RiJson::Bool ( true ) ); }
static bool   Other_Load ( const RiJson &d, int ) { g_otherLoaded = d.IsArray (); return true; }
static void   Other_Reset () { g_otherLoaded = false; }
RI_REGISTER_JSON_BLOCK ( "TEST.other", 1, Other_Save, Other_Load, Other_Reset );

static void TestWriter ()
{
    RiJson j = RiJson::Object ()
        .Set ( "i", RiJson::Num ( 42 ) ).Set ( "neg", RiJson::Num ( -7 ) ).Set ( "f", RiJson::Num ( 0.5 ) )
        .Set ( "s", RiJson::Str ( "a\"b\\c\nd\x01 \xc3\xa9" ) ).Set ( "t", RiJson::Bool ( true ) )
        .Set ( "arr", RiJson::Array ().Push ( RiJson::Num ( 1 ) ).Push ( RiJson () ) );
    std::string out = RiJsonWrite ( j );
    CHECK ( out == "{\"i\":42,\"neg\":-7,\"f\":0.5,\"s\":\"a\\\"b\\\\c\\nd\\u0001 \xc3\xa9\",\"t\":true,\"arr\":[1,null]}" );
    RiJson back; std::string err;
    CHECK ( RiJsonParse ( out, back, err ) );
    CHECK ( RiJsonWrite ( back ) == out );                       // write -> parse -> write is stable
    CHECK ( back.GetString ( "s", "" ) == "a\"b\\c\nd\x01 \xc3\xa9" );
    CHECK ( RiJsonWrite ( RiJson::Num ( 1e300 * 1e10 ) ) == "null" );   // infinity is not JSON
    RiJson p; CHECK ( RiJsonParse ( RiJsonWrite ( j, true ), p, err ) );  // pretty output parses too
    j.Set ( "i", RiJson::Num ( 1 ) );                             // Set replaces in place
    CHECK ( j.members [0].second.number == 1 && j.members.size () == 6 );
    CHECK ( j.Remove ( "neg" ) && !j.Has ( "neg" ) && !j.Remove ( "neg" ) );
}

static void TestBlocks ()
{
    CHECK ( RiRegistryProblemCount () == 0 );
    CHECK ( RiFindJsonBlock ( "TEST.count" ) && RiFindJsonBlock ( "TEST.other" ) );

    // round trip of the current state
    g_count = 9; g_name = "x";
    std::string a = RiJsonWrite ( RiJsonBlocksSnapshot () );
    g_count = 0; g_name = "";
    CHECK ( RiJsonBlocksLoad ( a ) );
    CHECK ( g_count == 9 && g_name == "x" && g_otherLoaded );
    CHECK ( RiJsonWrite ( RiJsonBlocksSnapshot () ) == a );
    CHECK ( RiJsonBlocksLastStats ().loaded == 2 && RiJsonBlocksLastStats ().failed == 0 );

    // a v1 save is migrated through v2 to v3; a missing key takes its default; unknown blocks survive
    CHECK ( RiJsonBlocksLoad ( "{\"format\":1,\"blocks\":{\"TEST.count\":{\"v\":1,\"data\":{\"n\":5}},\"FUTURE.x\":{\"v\":1,\"data\":[1,2]}}}" ) );
    CHECK ( g_count == 5 && g_name == "none" );
    CHECK ( !g_otherLoaded );                                     // absent block keeps defaults
    CHECK ( RiJsonBlocksLastStats ().migrated == 1 && RiJsonBlocksLastStats ().unknown == 1 );
    RiJson snap = RiJsonBlocksSnapshot ();
    const RiJson *fut = snap.Get ( "blocks" )->Get ( "FUTURE.x" );
    CHECK ( fut && RiJsonWrite ( *fut ) == "{\"v\":1,\"data\":[1,2]}" );

    // a failing migration resets only that block
    g_count = 77;
    CHECK ( RiJsonBlocksLoad ( "{\"format\":1,\"blocks\":{\"TEST.count\":{\"v\":1,\"data\":{\"wrong\":1}},\"TEST.other\":{\"v\":1,\"data\":[]}}}" ) );
    CHECK ( g_count == 0 && g_otherLoaded && RiJsonBlocksLastStats ().failed == 1 );

    // newer than this build: skipped, defaults kept
    g_count = 77;
    CHECK ( RiJsonBlocksLoad ( "{\"format\":1,\"blocks\":{\"TEST.count\":{\"v\":4,\"data\":{\"count\":1}}}}" ) );
    CHECK ( g_count == 0 && RiJsonBlocksLastStats ().tooNew == 1 );

    // garbage never crashes and leaves defaults
    CHECK ( !RiJsonBlocksLoad ( "not json" ) );
    CHECK ( !RiJsonBlocksLoad ( "[1,2]" ) );
    CHECK ( g_count == 0 );

    // invalid registrations are reported
    RiJsonBlock dup = { "TEST.count", 1, Count_Save, Count_Load, NULL };
    CHECK ( !RiRegisterJsonBlock ( dup ) );
    CHECK ( !RiRegisterJsonMigration ( "TEST.count", 1, Count_1to2 ) );
}

int main ()
{
    TestWriter ();
    TestBlocks ();
    printf ( "%d checks, %d failures\n", g_checks, g_failures );
    return g_failures;
}
