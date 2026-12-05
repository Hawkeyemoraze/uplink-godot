// ReImagined: unit tests for C5 one-off puzzle hacks (rules and shipped layouts).

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "reimagined/data/rijson.h"
#include "reimagined/puzzles/c5logic.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static RiJson Parse ( const char *text )
{
    RiJson root;
    std::string err;
    bool ok = RiJsonParse ( text, root, err );
    if ( !ok ) printf ( "parse error: %s\n", err.c_str () );
    CHECK ( ok );
    return root;
}

// ---- Filesystem Maze ---------------------------------------------------------------

static void TestMaze ()
{
    RiJson l = Parse ( "{ \"budget\": 8, \"nodes\": ["
                       " { \"path\": \"/a\", \"kind\": \"dir\" },"
                       " { \"path\": \"/a/key\", \"kind\": \"token\", \"grants\": \"k\", \"text\": \"KEY\" },"
                       " { \"path\": \"/b\", \"kind\": \"dir\", \"needs\": \"k\" },"
                       " { \"path\": \"/b/goal.dat\", \"kind\": \"goal\" },"
                       " { \"path\": \"/trap\", \"kind\": \"dir\", \"decoy\": true },"
                       " { \"path\": \"/a/jump\", \"kind\": \"link\", \"target\": \"/b\" } ] }" );
    RiRng rng ( 7 );
    RiC5Maze m;
    std::string err;
    CHECK ( m.Load ( l, rng, err ) );
    CHECK ( m.Cwd () == "/" );
    CHECK ( m.Children ( "/" ).size () == 3 );

    // Token gating
    CHECK ( m.Open ( "/b" ) == RiC5Maze::LOCKED );
    CHECK ( m.Moves () == 0 );                          // a locked door costs nothing
    CHECK ( m.Open ( "/a" ) == RiC5Maze::OK );
    CHECK ( m.Open ( "/a/jump" ) == RiC5Maze::LOCKED );   // links respect the target's lock
    std::string text;
    CHECK ( m.Read ( "/a/key", text ) == RiC5Maze::OK && text == "KEY" && m.HasToken ( "k" ) );
    CHECK ( m.Open ( "/a/jump" ) == RiC5Maze::LINKED && m.Cwd () == "/b" && m.Moves () == 3 );
    CHECK ( m.Take ( "/a/key" ) == RiC5Maze::NOTFOUND );    // not in this directory
    CHECK ( m.Take ( "/b/goal.dat" ) == RiC5Maze::OK && m.Solved () );

    // Decoy and budget
    RiRng rng2 ( 7 );
    RiC5Maze m2;
    CHECK ( m2.Load ( l, rng2, err ) );
    CHECK ( m2.Open ( "/trap" ) == RiC5Maze::DECOY );
    for ( int i = 0; i < 3; ++i ) { m2.Back (); m2.Open ( "/trap" ); }
    CHECK ( m2.Moves () == 7 );
    CHECK ( m2.Back () == RiC5Maze::OK );               // move 8 of 8
    CHECK ( m2.Open ( "/a" ) == RiC5Maze::BUDGET );
    m2.ResetAfterLockout ();
    CHECK ( m2.Moves () == 0 && m2.Cwd () == "/" );

    // Progress survives
    RiRng rng3 ( 7 );
    RiC5Maze m3;
    CHECK ( m3.Load ( l, rng3, err ) );
    m3.Open ( "/a" );
    m3.Read ( "/a/key", text );
    std::string saved = m3.SaveProgress ();
    RiRng rng4 ( 7 );
    RiC5Maze m4;
    CHECK ( m4.Load ( l, rng4, err ) );
    m4.LoadProgress ( saved );
    CHECK ( m4.Cwd () == "/a" && m4.HasToken ( "k" ) && m4.Moves () == 1 );

    // Solver avoids decoys and finds the goal
    std::vector<std::string> sol = m4.Solve ();
    CHECK ( !sol.empty () && sol.back () == "take:/b/goal.dat" );
    for ( size_t i = 0; i < sol.size (); ++i ) CHECK ( sol[i].find ( "trap" ) == std::string::npos );
    for ( size_t i = 0; i < sol.size (); ++i ) m4.Apply ( sol[i] );
    CHECK ( m4.Solved () );

    // Bad layouts
    RiC5Maze bad;
    RiRng r5 ( 1 );
    CHECK ( !bad.Load ( Parse ( "{ \"nodes\": [ { \"path\": \"/x/y\", \"kind\": \"goal\" } ] }" ), r5, err ) );   // no parent
    CHECK ( !bad.Load ( Parse ( "{ \"nodes\": [ { \"path\": \"/x\", \"kind\": \"dir\" } ] }" ), r5, err ) );        // no goal
}

// ---- Memory Dump ---------------------------------------------------------------------

static void TestDump ()
{
    RiJson l = Parse ( "{ \"size\": 2048, \"key_words\": [ \"KESTREL\", \"OBSIDIAN\" ],"
                       " \"chain_start\": \"0x0040\","
                       " \"chain\": [ \"HDR table={next}\", \"TABLE key={next}\", \"KEYSLOT KEY={key}\" ],"
                       " \"decoys\": 4, \"decoy_format\": \"KEYSLOT KEY={fake}\" }" );
    for ( unsigned int seed = 1; seed < 40; ++seed ) {
        RiRng rng ( seed );
        RiC5Dump d;
        std::string err;
        CHECK ( d.Build ( l, rng, err ) );
        CHECK ( d.Size () == 2048 );
        CHECK ( d.Chain ().size () == 3 && d.Chain ()[0] == 0x40 );
        // Follow the chain the way a player does: read the offset after "=" at each step.
        int at = d.Chain ()[0];
        for ( int step = 0; step < 2; ++step ) {
            int p = d.Search ( "0x", at );
            CHECK ( p >= at && p < at + 40 );
            std::string hex ( d.Bytes ().begin () + p, d.Bytes ().begin () + p + 6 );
            int next = -1;
            CHECK ( RiC5Dump::ParseOffset ( hex, next ) );
            CHECK ( next == d.Chain ()[step + 1] );
            at = next;
        }
        std::string last ( d.Bytes ().begin () + at, d.Bytes ().begin () + at + 12 + (int) d.Key ().size () );
        CHECK ( last.find ( d.Key () ) != std::string::npos );
        CHECK ( d.CheckKey ( d.Key () ) );
        CHECK ( d.DecoyOffsets ().size () >= 2 );
        CHECK ( !d.PointerSpots ().empty () );
    }
    RiRng a ( 99 ), b ( 99 );
    RiC5Dump d1, d2;
    std::string err;
    d1.Build ( l, a, err );
    d2.Build ( l, b, err );
    CHECK ( d1.Bytes () == d2.Bytes () && d1.Key () == d2.Key () );        // same seed, same dump
    CHECK ( d1.CheckKey ( "  " + d1.Key () + " " ) );
    std::string lower = d1.Key ();
    for ( size_t i = 0; i < lower.size (); ++i ) lower[i] = (char) tolower ( lower[i] );
    CHECK ( d1.CheckKey ( lower ) );
    CHECK ( !d1.CheckKey ( "WRONG-00" ) );
    CHECK ( d1.Search ( "hex:48 44 52", 0 ) == 0x40 );          // "HDR"
    CHECK ( d1.Search ( "$484452", 0 ) == 0x40 );
    CHECK ( d1.Search ( "hdr table", 0 ) == 0x40 );
    int off = -1;
    CHECK ( RiC5Dump::ParseOffset ( "0x0C80", off ) && off == 0xC80 );
    CHECK ( RiC5Dump::ParseOffset ( "c80h", off ) && off == 0xC80 );
    CHECK ( RiC5Dump::ParseOffset ( "3200", off ) && off == 3200 );
    CHECK ( !RiC5Dump::ParseOffset ( "zz", off ) );
}

// ---- Breach ----------------------------------------------------------------------------

static void TestBreach ()
{
    RiJson l = Parse ( "{ \"window\": 90, \"nodes\": ["
                       " { \"arm\": \"lightsout\" }, { \"arm\": \"code\", \"code\": \"NOVA-1\" }, { \"arm\": \"lightsout\" } ],"
                       " \"rules\": [ { \"a\": 0, \"b\": 1, \"min\": 15, \"max\": 30 }, { \"a\": 1, \"b\": 2, \"min\": -10, \"max\": 10 } ] }" );
    RiC5Breach b;
    std::string err;
    CHECK ( b.Load ( l, 1, err ) );
    CHECK ( b.NodeCount () == 3 && b.Window () == 90 );
    CHECK ( b.CheckCode ( 1, " nova-1 " ) && !b.CheckCode ( 1, "x" ) && !b.CheckCode ( 0, "NOVA-1" ) );

    // Window maths
    std::vector<int> t ( 3 );
    t[0] = 0; t[1] = 20; t[2] = 25;
    CHECK ( b.RulesHold ( t ) );
    t[1] = 10;
    int broken = -2;
    CHECK ( !b.RulesHold ( t, &broken ) && broken == 0 );
    t[1] = 20; t[2] = 40;
    CHECK ( !b.RulesHold ( t, &broken ) && broken == 1 );
    t[2] = 95;
    CHECK ( !b.RulesHold ( t ) );                                  // outside the window
    std::vector<int> s = b.FindSchedule ();
    CHECK ( s.size () == 3 && b.RulesHold ( s ) );

    // Firing needs arming; schedule order
    CHECK ( b.FireNode ( 0, 1000 ) == RiC5Breach::FIRE_NOTARMED );
    CHECK ( b.RunSchedule ( 1000 ) == RiC5Breach::FIRE_NOTARMED );
    b.Arm ( 0 ); b.Arm ( 1 ); b.Arm ( 2 );
    CHECK ( b.AllArmed () );
    b.SetOffset ( 0, 10 ); b.SetOffset ( 1, 30 ); b.SetOffset ( 2, 35 );
    CHECK ( b.RunSchedule ( 1000 ) == RiC5Breach::FIRE_COMPLETE && b.Solved () );
    CHECK ( b.FiredAt ( 0 ) == 0 && b.FiredAt ( 1 ) == 20 && b.FiredAt ( 2 ) == 25 );    // relative to the first fire
    CHECK ( b.Perfect () );
    std::string saved = b.SaveProgress ();
    RiC5Breach b2;
    b2.Load ( l, 1, err );
    b2.LoadProgress ( saved );
    CHECK ( b2.Solved () && b2.FiredAt ( 1 ) == 20 && b2.Offset ( 2 ) == 35 );

    // Bad schedule fails; reset disarms
    RiC5Breach b3;
    b3.Load ( l, 1, err );
    b3.Arm ( 0 ); b3.Arm ( 1 ); b3.Arm ( 2 );
    b3.SetOffset ( 1, 5 );
    CHECK ( b3.RunSchedule ( 50 ) == RiC5Breach::FIRE_FAILED && !b3.Solved () );
    b3.Reset ();
    CHECK ( !b3.Armed ( 0 ) && b3.WindowStart () == -1 );

    // Manual firing and expiry
    RiC5Breach b4;
    b4.Load ( l, 1, err );
    b4.Arm ( 0 ); b4.Arm ( 1 ); b4.Arm ( 2 );
    CHECK ( b4.FireNode ( 0, 100 ) == RiC5Breach::FIRE_OK && b4.WindowStart () == 100 );
    CHECK ( b4.FireNode ( 0, 101 ) == RiC5Breach::FIRE_DONE );
    CHECK ( !b4.Expired ( 150 ) && b4.Expired ( 191 ) );
    CHECK ( b4.FireNode ( 1, 120 ) == RiC5Breach::FIRE_OK );
    CHECK ( b4.FireNode ( 2, 126 ) == RiC5Breach::FIRE_COMPLETE );

    RiC5Breach bad;
    CHECK ( !bad.Load ( Parse ( "{ \"nodes\": [ { \"arm\": \"code\" }, { } ] }" ), 1, err ) );   // code node without a code
    CHECK ( !bad.Load ( Parse ( "{ \"nodes\": [ { } ] }" ), 1, err ) );                         // one node
}

// ---- Switchboard -----------------------------------------------------------------------

static void TestSwitch ()
{
    RiJson l = Parse ( "{ \"trunks\": [ \"T1\", \"T2\", \"T9\" ], \"junctions\": [ \"J1\", \"J2\", \"J9\" ],"
                       " \"ports\": [ \"P1\", \"S\", \"E\" ],"
                       " \"patches\": [ [\"T1\",\"J1\"], [\"J1\",\"P1\"], [\"J1\",\"J2\"], [\"J2\",\"S\"], [\"T2\",\"J2\"],"
                       "                [\"T9\",\"J9\"], [\"J9\",\"E\"], [\"J9\",\"J2\"] ],"
                       " \"active\": [ [\"T1\",\"J1\"], [\"J1\",\"P1\"], [\"T9\",\"J9\"], [\"J9\",\"E\"] ],"
                       " \"emergency\": [ { \"trunk\": \"T9\", \"port\": \"E\" } ],"
                       " \"goal\": { \"trunks\": [ \"T1\" ], \"port\": \"S\" } }" );
    RiC5Switch s;
    std::string err;
    CHECK ( s.Load ( l, err ) );
    CHECK ( s.EmergencyIntact () && !s.GoalMet () );
    CHECK ( s.Reach ( s.NodeIndex ( "T1" ) ).count ( s.NodeIndex ( "P1" ) ) );

    // Emergency rule: any patch touching the live emergency route is refused.
    CHECK ( s.TogglePatch ( 7 ) == RiC5Switch::EMERGENCY );        // J9-J2
    CHECK ( s.TogglePatch ( 6 ) == RiC5Switch::EMERGENCY );        // J9-E
    CHECK ( s.EmergencyIntact () );

    // Goal: T1 -> S only; T2 must not reach S.
    CHECK ( s.TogglePatch ( 1 ) == RiC5Switch::TOGGLED );          // unplug J1-P1
    CHECK ( s.TogglePatch ( 2 ) == RiC5Switch::TOGGLED );          // J1-J2
    CHECK ( s.TogglePatch ( 3 ) == RiC5Switch::TOGGLED );          // J2-S
    CHECK ( s.GoalMet () );
    CHECK ( s.TogglePatch ( 4 ) == RiC5Switch::TOGGLED );          // T2-J2 merges T2 into the sink
    CHECK ( !s.GoalMet () );
    s.TogglePatch ( 4 );
    CHECK ( s.Commit () && s.Solved () );

    std::string saved = s.SaveProgress ();
    RiC5Switch s2;
    s2.Load ( l, err );
    s2.LoadProgress ( saved );
    CHECK ( s2.GoalMet () && s2.Solved () );

    // Solver from the start
    RiC5Switch s3;
    s3.Load ( l, err );
    std::vector<int> sol = s3.Solve ();
    CHECK ( sol.size () == 3 );
    for ( size_t i = 0; i < sol.size (); ++i ) CHECK ( s3.TogglePatch ( sol[i] ) == RiC5Switch::TOGGLED );
    CHECK ( s3.GoalMet () );
}

// ---- Forensics -------------------------------------------------------------------------

static void TestForensics ()
{
    RiJson l = Parse ( "{ \"answer\": \"{who}\", \"suspects\": [ \"{who}\", \"Bob\" ], \"variants\": { \"{who}\": [ \"Alice\" ] },"
                       " \"events\": ["
                       " { \"time\": \"10:00\", \"zone\": 1,  \"text\": \"a\" },"           // 09:00 UTC
                       " { \"time\": \"04:30\", \"zone\": -5, \"text\": \"b\" },"           // 09:30
                       " { \"time\": \"18:10\", \"zone\": 9,  \"text\": \"c\" },"           // 09:10
                       " { \"time\": \"09:20\", \"zone\": 0,  \"text\": \"d\", \"forged\": true },"
                       " { \"time\": \"09:45\", \"zone\": 0,  \"text\": \"e by {who}\" } ] }" );
    RiRng rng ( 3 );
    RiC5Forensics f;
    std::string err;
    CHECK ( f.Load ( l, rng, err ) );
    CHECK ( f.Answer () == "Alice" && f.Suspects ()[0] == "Alice" );
    CHECK ( f.EventAt ( 4 ).text == "e by Alice" );
    CHECK ( f.EventAt ( 1 ).utc == 9 * 60 + 30 && f.EventAt ( 2 ).utc == 9 * 60 + 10 );
    CHECK ( f.Check () != RiC5Forensics::CORRECT );                // shuffled, nothing tagged
    CHECK ( f.Submit ( "Nobody" ) == RiC5Forensics::NOSUSPECT );

    f.SolveTimeline ();
    f.Tag ( 0 );                                                    // retag a true line
    CHECK ( f.Check () == RiC5Forensics::WRONGFORGED );
    f.Tag ( 3 );
    CHECK ( f.Check () == RiC5Forensics::CORRECT );
    // Moving the forged line around does not matter; moving a true one does.
    int pos = -1;
    for ( int i = 0; i < f.EventCount (); ++i ) if ( f.Order ()[i] == 3 ) pos = i;
    f.MoveUp ( pos );
    CHECK ( f.Check () == RiC5Forensics::CORRECT );
    // Now a, d(forged), c, b, e: swapping c and b breaks the order.
    f.MoveDown ( 2 );
    CHECK ( f.Check () == RiC5Forensics::WRONGORDER );
    f.MoveUp ( 3 );
    CHECK ( f.Check () == RiC5Forensics::CORRECT );

    std::string saved = f.SaveProgress ();
    CHECK ( f.Submit ( "Bob" ) == RiC5Forensics::CORRECT && f.Solved () && !f.NamedCorrectly () );

    RiRng rng2 ( 3 );
    RiC5Forensics f2;
    f2.Load ( l, rng2, err );
    f2.LoadProgress ( saved );
    CHECK ( f2.Check () == RiC5Forensics::CORRECT && !f2.Solved () );
    CHECK ( f2.Submit ( "Alice" ) == RiC5Forensics::CORRECT && f2.NamedCorrectly () );

    // Story variables override the variants.
    RiC5Kv vars;
    vars["{who}"] = "Carol";
    RiC5SetLoadVariables ( &vars );
    RiRng rng3 ( 3 );
    RiC5Forensics f3;
    CHECK ( f3.Load ( l, rng3, err ) && f3.Answer () == "Carol" );
    RiC5SetLoadVariables ( NULL );

    RiRng rng4 ( 3 );
    RiC5Forensics bad;
    CHECK ( !bad.Load ( Parse ( "{ \"answer\": \"A\", \"suspects\": [ \"A\", \"B\" ], \"events\": ["
                                " { \"time\": \"1:00\" }, { \"time\": \"2:00\" }, { \"time\": \"3:00\" }, { \"time\": \"4:00\" } ] }" ), rng4, err ) );   // no forged line
}

// ---- Progress strings and definitions ----------------------------------------------------

static void TestKvAndDefs ()
{
    RiC5Kv kv;
    kv["a"] = "1,2";
    kv["b"] = "x;y=z";
    RiC5Kv back = RiC5KvRead ( RiC5KvWrite ( kv ) );
    CHECK ( back["a"] == "1,2" && back["b"] == "xyz" );
    CHECK ( RiC5JoinInts ( RiC5SplitInts ( "3,-1,40" ) ) == "3,-1,40" );

    RiC5DefsClear ();
    std::vector<std::string> warnings;
    RiC5DefsApplyFile ( Parse ( "{ \"puzzles\": ["
        " { \"id\": \"Bad Id\", \"kind\": \"fsmaze\", \"layout\": {} },"
        " { \"id\": \"nokind\", \"kind\": \"chess\", \"layout\": {} },"
        " { \"id\": \"unsolvable\", \"kind\": \"fsmaze\", \"layout\": { \"nodes\": ["
        "     { \"path\": \"/a\", \"kind\": \"dir\", \"needs\": \"never\" }, { \"path\": \"/a/g\", \"kind\": \"goal\" } ] } },"
        " { \"id\": \"ok\", \"kind\": \"fsmaze\", \"title\": \"T\", \"layout\": { \"nodes\": [ { \"path\": \"/g\", \"kind\": \"goal\" } ] } } ] }" ),
        "test.json", warnings );
    CHECK ( warnings.size () == 3 );
    CHECK ( RiC5DefCount () == 1 && RiC5DefFind ( "ok" ) && RiC5DefFind ( "ok" )->title == "T" );
    RiC5DefsApplyFile ( Parse ( "{ \"puzzles\": [ { \"id\": \"ok\", \"remove\": true } ] }" ), "mod.json", warnings );
    CHECK ( RiC5DefCount () == 0 );
}

// ---- Shipped layouts ----------------------------------------------------------------------

static void TestShippedLayouts ()
{
#ifdef RI_CONTENT_DIR
    const char *files [] = { "classic.json", "echoes.json", "sinkhole.json" };
    RiC5DefsClear ();
    for ( size_t i = 0; i < sizeof ( files ) / sizeof ( files[0] ); ++i ) {
        std::string path = std::string ( RI_CONTENT_DIR ) + "/data/puzzles/" + files[i];
        std::string text, err;
        CHECK ( RiReadWholeFile ( path.c_str (), text ) );
        RiJson root;
        CHECK ( RiJsonParse ( text, root, err ) );
        std::vector<std::string> warnings;
        RiC5DefsApplyFile ( root, files[i], warnings );
        for ( size_t w = 0; w < warnings.size (); ++w ) printf ( "WARNING %s\n", warnings[w].c_str () );
        CHECK ( warnings.empty () );
    }
    const char *ids [] = { "classic_arc_maze", "classic_darwin_dump", "echoes_ledger_maze", "echoes_inquiry",
                           "echoes_lastcell", "sinkhole_switch", "sinkhole_carrier" };
    CHECK ( RiC5DefCount () == 7 );
    for ( size_t i = 0; i < sizeof ( ids ) / sizeof ( ids[0] ); ++i ) {
        const RiC5PuzzleDef *def = RiC5DefFind ( ids[i] );
        CHECK ( def != NULL );
        if ( !def ) continue;
        CHECK ( !def->help.empty () && !def->hint.empty () );
        // Every seed gives a valid, solvable puzzle.
        for ( unsigned int seed = 1; seed <= 60; ++seed ) {
            std::string err;
            bool ok = RiC5ValidateDef ( *def, seed * 2654435761u, err );
            if ( !ok ) printf ( "%s seed %u: %s\n", ids[i], seed, err.c_str () );
            CHECK ( ok );
        }
    }
    // The switchboard plan needs exactly the five changes Wren's hint describes.
    const RiC5PuzzleDef *sw = RiC5DefFind ( "sinkhole_switch" );
    if ( sw ) {
        RiC5Switch s;
        std::string err;
        CHECK ( s.Load ( *sw->layout, err ) );
        CHECK ( s.Solve ().size () == 5 );
    }
#endif
}

int main ()
{
    TestMaze ();
    TestDump ();
    TestBreach ();
    TestSwitch ();
    TestForensics ();
    TestKvAndDefs ();
    TestShippedLayouts ();
    if ( g_failures ) { printf ( "%d check(s) failed\n", g_failures ); return 1; }
    printf ( "ri_c5_tests: all passed\n" );
    return 0;
}
