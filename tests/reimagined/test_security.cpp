// ReImagined: unit tests for B2 Security v2 (puzzle rules and data definitions).

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "reimagined/data/rijson.h"
#include "reimagined/security/puzzlelogic.h"
#include "reimagined/security/securitydefs.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static void Apply ( const char *text, std::vector<std::string> &warnings )
{
    RiJson root;
    std::string err;
    bool ok = RiJsonParse ( text, root, err );
    if ( !ok ) printf ( "parse error: %s\n", err.c_str () );
    CHECK ( ok );
    RiSecDefsApplyFile ( root, "test.json", warnings );
}

static void TestLightsOut ()
{
    RiLightsOut g;
    g.Init ( 1 );
    CHECK ( g.Size () == RI_LIGHTSOUT_MIN );
    g.Init ( 99 );
    CHECK ( g.Size () == RI_LIGHTSOUT_MAX );

    g.Init ( 3 );
    CHECK ( g.Solved () );
    g.Press ( 1, 1 );                       // centre: plus shape
    CHECK ( g.LitCount () == 5 && g.Lit ( 1, 0 ) && g.Lit ( 0, 1 ) && !g.Lit ( 0, 0 ) );
    g.Press ( 0, 0 );                       // corner: 3 cells
    CHECK ( g.LitCount () == 4 && !g.Lit ( 1, 0 ) && g.Lit ( 0, 0 ) );
    g.Press ( 0, 0 );
    g.Press ( 1, 1 );
    CHECK ( g.Solved () );
    g.Press ( -1, 0 );                      // out of range: ignored
    CHECK ( g.Solved () );

    // Every scrambled grid of every size solves, and the solver's answer is never
    // longer than the scramble that made it.
    RiRng rng ( 12345 );
    for ( int size = RI_LIGHTSOUT_MIN; size <= RI_LIGHTSOUT_MAX; ++size ) {
        for ( int round = 0; round < 25; ++round ) {
            int presses = 1 + rng.Range ( size * size );
            g.Init ( size );
            g.Scramble ( presses, rng );
            CHECK ( !g.Solved () );
            std::vector<int> sol;
            CHECK ( g.Solve ( sol ) );
            CHECK ( (int) sol.size () <= presses );
            for ( size_t i = 0; i < sol.size (); ++i ) g.Press ( sol[i] % size, sol[i] / size );
            CHECK ( g.Solved () );
        }
    }

    // Single-step solving (what the cracker does) converges.
    g.Init ( 5 );
    g.Scramble ( 9, rng );
    int steps = 0;
    while ( !g.Solved () && steps < 30 ) {
        std::vector<int> sol;
        g.Solve ( sol );
        g.Press ( sol[0] % 5, sol[0] / 5 );
        ++steps;
    }
    CHECK ( g.Solved () && steps <= 9 );

    // An unsolvable 5x5 pattern (5x5 lights-out has a 2-dimensional null space).
    g.Init ( 5 );
    g.SetLit ( 0, 0, true );
    std::vector<int> none;
    CHECK ( !g.Solve ( none ) );
}

static void TestSequences ()
{
    CHECK ( RiIsSequenceRule ( "fibonacci" ) && !RiIsSequenceRule ( "nonsense" ) );
    RiRng rng ( 777 );
    RiSequence s;
    CHECK ( !RiMakeSequence ( "nonsense", 1, rng, s ) );

    const std::vector<std::string> &rules = RiSequenceRuleNames ();
    CHECK ( rules.size () == 8 );
    for ( size_t r = 0; r < rules.size (); ++r ) {
        for ( int d = 1; d <= 5; ++d ) {
            for ( int round = 0; round < 40; ++round ) {
                CHECK ( RiMakeSequence ( rules[r], d, rng, s ) );
                CHECK ( s.rule == rules[r] );
                CHECK ( s.correct >= 0 && s.correct < RI_SEQUENCE_CHOICES );
                CHECK ( s.choices[s.correct] == s.answer );
                for ( int i = 0; i < RI_SEQUENCE_CHOICES; ++i )
                    for ( int k = i + 1; k < RI_SEQUENCE_CHOICES; ++k )
                        CHECK ( s.choices[i] != s.choices[k] );
                for ( int i = 0; i < RI_SEQUENCE_SHOWN; ++i ) CHECK ( s.shown[i] > -100000 && s.shown[i] < 1000000 );
            }
        }
    }

    // Spot checks of the rules themselves.
    for ( int round = 0; round < 20; ++round ) {
        RiMakeSequence ( "arithmetic", 2, rng, s );
        long step = s.shown[1] - s.shown[0];
        CHECK ( s.shown[4] - s.shown[3] == step && s.answer - s.shown[4] == step );
        RiMakeSequence ( "fibonacci", 3, rng, s );
        CHECK ( s.shown[2] == s.shown[1] + s.shown[0] && s.answer == s.shown[4] + s.shown[3] );
        RiMakeSequence ( "double_plus", 3, rng, s );
        long add = s.shown[1] - 2 * s.shown[0];
        CHECK ( s.answer == 2 * s.shown[4] + add );
    }
}

static void TestDefs ()
{
    std::vector<std::string> w;
    RiSecDefsClear ();
    Apply ( R"({
        "format": 1,
        "systems": [
            { "id": "vdpin", "kind": "lightsout", "name": "Vault Door PIN lattice",
              "help": [ "line one", "line two" ], "software": [ "VDPIN_Breaker" ],
              "params": { "size": [ 4, 5, 6 ], "scramble": 7, "rules": [ "a", "b" ] },
              "trace": { "on_open": true, "lockout_seconds": 30 },
              "placements": [ { "computer_types": [ "bank" ], "chance": 50, "difficulty": [ 2, 4 ] } ] },
            { "id": "second", "kind": "progression", "software": "Sequence_Analyser",
              "placements": [ { "computer_types": [ "internal_services", "mainframe" ], "mode": "after_login",
                                "exclude_companies": [ "Uplink" ], "difficulty": 9 } ] },
            { "id": "BAD ID", "kind": "x" },
            { "id": "nokind" },
            { "id": "badplace", "kind": "x", "placements": [ { "computer_types": [ "toaster" ] } ] },
            { "id": "badmode", "kind": "x", "placements": [ { "computer_types": [ "bank" ], "mode": "sideways" } ] },
        ]
    })", w );
    CHECK ( RiSecDefCount () == 2 );
    CHECK ( w.size () == 4 );

    const RiSecSystemDef *v = RiSecDefFind ( "vdpin" );
    CHECK ( v && v->kind == "lightsout" && v->title == "Vault Door PIN lattice" && v->help.size () == 2 );
    CHECK ( v->Param ( "size", 1, 0 ) == 4 && v->Param ( "size", 3, 0 ) == 6 && v->Param ( "size", 5, 0 ) == 6 );
    CHECK ( v->Param ( "scramble", 4, 0 ) == 7 && v->Param ( "missing", 2, 42 ) == 42 );
    CHECK ( v->List ( "rules" ) && v->List ( "rules" )->size () == 2 && !v->List ( "size" ) );
    CHECK ( v->traceonopen && v->traceontool && v->lockoutseconds == 30 );
    CHECK ( v->AcceptsSoftware ( "VDPIN_Breaker" ) && !v->AcceptsSoftware ( "Decypher" ) && !v->AcceptsSoftware ( NULL ) );
    CHECK ( v->placements.size () == 1 && v->placements[0].computertypes == 8 && v->placements[0].chance == 50 );
    CHECK ( v->placements[0].difficultymin == 2 && v->placements[0].difficultymax == 4 );
    CHECK ( v->placements[0].mode == RI_SECV2_MODE_HIGHSECURITY );

    const RiSecSystemDef *s = RiSecDefFind ( "second" );
    CHECK ( s && s->name == "second" && s->software.size () == 1 );
    CHECK ( s->placements[0].computertypes == ( 2 | 4 ) && s->placements[0].mode == RI_SECV2_MODE_AFTERLOGIN );
    CHECK ( s->placements[0].difficultymin == 5 && s->placements[0].difficultymax == 5 );
    CHECK ( s->placements[0].excludecompanies.size () == 1 );

    // A later file (a mod) patches, replaces and removes by id.
    w.clear ();
    Apply ( R"({ "systems": [
        { "id": "vdpin", "params": { "size": 8 }, "trace": { "on_tool": false } },
        { "id": "second", "remove": true },
        { "id": "fresh", "kind": "lightsout", "name": "Fresh" },
        { "id": "fresh", "replace": true, "kind": "progression" }
    ] })", w );
    CHECK ( w.empty () );
    CHECK ( RiSecDefCount () == 2 && !RiSecDefFind ( "second" ) );
    v = RiSecDefFind ( "vdpin" );
    CHECK ( v->Param ( "size", 1, 0 ) == 8 && v->Param ( "scramble", 1, 0 ) == 7 );     // untouched fields kept
    CHECK ( !v->traceontool && v->traceonopen && v->placements.size () == 1 );
    const RiSecSystemDef *f = RiSecDefFind ( "fresh" );
    CHECK ( f && f->kind == "progression" && f->name == "fresh" );                      // replace dropped the old name

    CHECK ( RiSecComputerTypeFromName ( "any" ) == 127 && RiSecComputerTypeFromName ( "nope" ) == 0 );
}

static void TestBaseData ()
{
    // The shipped data file must load without warnings.
    std::string text;
    bool read = RiReadWholeFile ( RI_CONTENT_DIR "/data/security/base.json", text );
    CHECK ( read );
    if ( !read ) return;
    std::vector<std::string> w;
    RiSecDefsClear ();
    Apply ( text.c_str (), w );
    CHECK ( w.empty () );
    CHECK ( RiSecDefFind ( "vdpin" ) && RiSecDefFind ( "patternlock" ) );
    const RiSecSystemDef *p = RiSecDefFind ( "patternlock" );
    const std::vector<std::string> *rules = p ? p->List ( "rules" ) : NULL;
    CHECK ( rules && !rules->empty () );
    if ( rules ) for ( size_t i = 0; i < rules->size (); ++i ) CHECK ( RiIsSequenceRule ( (*rules)[i] ) );
}

int main ()
{
    TestLightsOut ();
    TestSequences ();
    TestDefs ();
    TestBaseData ();
    if ( g_failures == 0 ) printf ( "ri_b2_tests: all passed\n" );
    return g_failures == 0 ? 0 : 1;
}
