// ReImagined (C6-b): tests for the in-game manual's topic data.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "reimagined/data/rijson.h"
#include "reimagined/cond/cond.h"
#include "reimagined/tutorial/manualdata.h"
#include "reimagined/tutorial/tutorialrules.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

static bool Stub ( const RiJson &, const RiCondContext * ) { return false; }

static bool Merge ( const std::string &text, const std::string &name, RiManualData &d, std::vector<std::string> &w )
{
    RiJson root; std::string error;
    if ( !RiJsonParse ( text, root, error ) ) { printf ( "%s: %s\n", name.c_str (), error.c_str () ); return false; }
    RiManualMergeFile ( root, name, d, w );
    return true;
}

static bool Merge2 ( const std::string &text, RiTutData &d, std::vector<std::string> &w )
{
    RiJson root; std::string error;
    if ( !RiJsonParse ( text, root, error ) ) { printf ( "%s\n", error.c_str () ); return false; }
    RiTutMerge ( root, "test", d, w );
    return true;
}

static bool MergeFile ( const std::string &path, RiManualData &d, std::vector<std::string> &w )
{
    std::string text;
    return RiReadWholeFile ( path.c_str (), text ) && Merge ( text, path, d, w );
}

int main ()
{
    const std::string content = RI_CONTENT_DIR;
    RiManualData d;
    std::vector<std::string> w;
    const char *software [] = { "base", "c1defense", "c5", "daemon", "securityv2", NULL };
    for ( int i = 0; software [i]; ++i ) CHECK ( MergeFile ( content + "/data/software/" + software [i] + ".json", d, w ) );
    CHECK ( MergeFile ( content + "/data/manual/base.json", d, w ) );
    CHECK ( w.empty () );

    // every shipped software row is documented (base.json, c1defense, c5, daemon, securityv2)
    int missing = 0, rows = 0;
    for ( int i = 0; software [i]; ++i ) {
        std::string text, error;
        RiJson root;
        RiReadWholeFile ( ( content + "/data/software/" + software [i] + ".json" ).c_str (), text );
        CHECK ( RiJsonParse ( text, root, error ) );
        const RiJson *rows_ = root.Get ( "software" );
        for ( size_t k = 0; rows_ && k < rows_->items.size (); ++k ) {
            ++rows;
            std::string name = rows_->items [k].GetString ( "name", "" );
            const RiManualTopic *t = d.Find ( "sw." + name );
            if ( !t || t->lines.empty () ) { printf ( "no manual entry for %s\n", name.c_str () ); ++missing; }
        }
    }
    CHECK ( rows >= 38 && missing == 0 );

    // categories and ordering
    std::vector<std::string> cats = RiManualCategories ( d );
    CHECK ( cats.size () == 4 && cats [0] == "software" && cats [1] == "hardware" && cats [2] == "screen" && cats [3] == "system" );
    std::vector<int> sw = RiManualTopicsIn ( d, "software" );
    CHECK ( sw.size () >= 38 );
    for ( size_t i = 1; i < sw.size (); ++i ) CHECK ( d.topics [sw [i - 1]].title.size () > 0 );
    CHECK ( d.Find ( "sw.Password_Breaker" ) && d.Find ( "sw.Password_Breaker" )->title == "Password Breaker" );
    CHECK ( RiManualTitleFromName ( "HUD_IRC-Client" ) == "HUD IRC-Client" );

    // merge: replace by id, add, remove, a mod category, bad input
    std::vector<std::string> w2;
    CHECK ( Merge ( "{ \"topics\": [ { \"id\": \"sys.trace\", \"title\": \"Tracing\" }, { \"id\": \"mod.one\", \"category\": \"mod\", \"title\": \"A\", \"lines\": [ \"x\" ] },"
                    " { \"id\": \"screen.map\", \"remove\": true }, { \"id\": \"two words\" }, { \"id\": \"bad\", \"lines\": 3 } ],"
                    "  \"software\": [ { \"name\": \"Mod_Tool\", \"manual\": [ \"does a thing\" ] }, { \"manual\": [ \"nameless\" ] } ] }", "mod", d, w2 ) );
    CHECK ( d.Find ( "sys.trace" )->title == "Tracing" && !d.Find ( "sys.trace" )->lines.empty () );        // fields not given are kept
    CHECK ( d.Find ( "mod.one" ) && d.Find ( "sw.Mod_Tool" ) && !d.Find ( "screen.map" ) );
    CHECK ( w2.size () == 3 );
    cats = RiManualCategories ( d );
    CHECK ( cats.back () == "mod" );

    // wrapping
    std::vector<std::string> out;
    std::vector<std::string> in;
    in.push_back ( "one two three four five six seven" ); in.push_back ( "" ); in.push_back ( "supercalifragilisticexpialidocious" );
    RiManualWrap ( in, 12, out );
    CHECK ( out.size () == 8 && out [0] == "one two" && out [1] == "three four" && out [2] == "five six" && out [3] == "seven" && out [4].empty () && out [5].size () == 12 );
    for ( size_t i = 0; i < out.size (); ++i ) CHECK ( out [i].size () <= 12 );

    // ---- tutorial rules ----
    // the engine registers these three (tutorial_game.cpp); the parser only needs to know the keys
    RiCondRegister ( "local_screen", Stub ); RiCondRegister ( "since_step", Stub ); RiCondRegister ( "route_length", Stub );
    RiTutData td;
    std::vector<std::string> tw;
    {
        std::string text, error;
        RiJson root;
        CHECK ( RiReadWholeFile ( ( content + "/data/tutorial/base.json" ).c_str (), text ) && RiJsonParse ( text, root, error ) );
        RiTutMerge ( root, "base.json", td, tw );
    }
    {
        std::string text, error;
        RiJson root;
        CHECK ( RiReadWholeFile ( ( content + "/data/tutorial/range.json" ).c_str (), text ) && RiJsonParse ( text, root, error ) );
        RiTutMerge ( root, "range.json", td, tw );
        size_t withServers = 0, gives = 0;
        for ( size_t c = 0; c < td.chapters.size (); ++c ) { withServers += td.chapters [c].servers.empty () ? 0 : 1; gives += td.chapters [c].give.size (); }
        CHECK ( withServers == 5 && gives == 2 );
    }
    {
        std::string text, error;
        RiJson root;
        CHECK ( RiReadWholeFile ( ( content + "/data/tutorial/advanced.json" ).c_str (), text ) && RiJsonParse ( text, root, error ) );
        RiCondRegister ( "never", Stub );
        RiTutMerge ( root, "advanced.json", td, tw );
    }
    CHECK ( tw.empty () && td.chapters.size () >= 15 );
    std::vector<int> order = RiTutOrder ( td );
    for ( size_t i = 1; i < order.size (); ++i ) CHECK ( td.chapters [order [i - 1]].order <= td.chapters [order [i]].order );
    int before = RiCondWarningCount ();
    for ( size_t c = 0; c < td.chapters.size (); ++c )
        for ( size_t k = 0; k < td.chapters [c].steps.size (); ++k ) {
            const RiTutStep &st = td.chapters [c].steps [k];
            RiCond *cond = RiCondParse ( st.until, "tutorial test" );
            CHECK ( cond && !RiCondIsConstFalse ( cond ) );                      // parses, and is not "false" from bad data
            RiCondFree ( cond );
            CHECK ( st.highlight.empty () || RiTutMatch ( st.highlight, st.highlight ) );
        }
    CHECK ( RiCondWarningCount () == before );

    CHECK ( RiTutMatch ( "worldmap_*", "worldmap_3" ) && !RiTutMatch ( "worldmap_*", "hud_map" ) && RiTutMatch ( "hud_map", "hud_map" ) && !RiTutMatch ( "hud_map", "hud_map2" ) && !RiTutMatch ( "", "x" ) );

    // runner: start, advance, finish, all done
    RiTutProgress pr;
    CHECK ( !RiTutStart ( td, pr, "nothing" ) && RiTutCurrent ( td, pr ) == NULL && RiTutAdvance ( td, pr ) == RI_TUT_NONE );
    CHECK ( RiTutStart ( td, pr, "help" ) && RiTutCurrent ( td, pr ) && RiTutCurrent ( td, pr )->id == "manual" );
    CHECK ( RiTutAdvance ( td, pr ) == RI_TUT_STEP && RiTutCurrent ( td, pr )->id == "read" );
    std::string saved = RiTutProgressToText ( pr );
    RiTutProgress back;
    CHECK ( RiTutProgressFromText ( saved, back ) && back.chapter == "help" && back.step == 1 );          // position survives a save
    CHECK ( RiTutAdvance ( td, pr ) == RI_TUT_STEP && RiTutAdvance ( td, pr ) == RI_TUT_CHAPTER_DONE && pr.done.count ( "help" ) && pr.chapter.empty () );
    RiTutEvent last = RI_TUT_NONE;
    for ( size_t c = 0; c < td.chapters.size (); ++c ) {
        if ( pr.done.count ( td.chapters [c].id ) ) continue;
        CHECK ( RiTutStart ( td, pr, td.chapters [c].id.c_str () ) );
        for ( int i = 0; i < 20 && !pr.chapter.empty (); ++i ) last = RiTutAdvance ( td, pr );
    }
    CHECK ( last == RI_TUT_ALL_DONE && RiTutChaptersDone ( td, pr ) == (int) td.chapters.size () );
    pr.dontAsk = true; pr.asked = true;
    CHECK ( RiTutProgressFromText ( RiTutProgressToText ( pr ), back ) && back.dontAsk && back.asked && back.done.size () == pr.done.size () );
    CHECK ( !RiTutProgressFromText ( "junk 1\n", back ) );

    // merge problems are reported, good chapters survive, a mod can replace or remove a chapter
    RiTutData bad;
    std::vector<std::string> bw;
    CHECK ( Merge2 ( "{ \"chapters\": [ { \"id\": \"a\", \"steps\": [ { \"id\": \"s\", \"text\": \"t\", \"until\": { \"flag\": \"x\" } } ] },"
                     " { \"id\": \"b\", \"steps\": [ { \"id\": \"s\", \"text\": \"t\" } ] }, { \"id\": \"c\", \"steps\": [] }, { \"id\": \"d d\" },"
                     " { \"id\": \"e\", \"steps\": [ { \"id\": \"s\", \"text\": \"t\", \"until\": true }, { \"id\": \"s\", \"text\": \"u\", \"until\": true } ] } ] }", bad, bw ) );
    CHECK ( bad.chapters.size () == 1 && bad.Find ( "a" ) && bw.size () == 4 );
    CHECK ( Merge2 ( "{ \"chapters\": [ { \"id\": \"a\", \"title\": \"New\", \"steps\": [ { \"id\": \"z\", \"text\": \"t\", \"until\": true } ] } ] }", bad, bw ) && bad.Find ( "a" )->title == "New" && bad.Find ( "a" )->steps [0].id == "z" );
    CHECK ( Merge2 ( "{ \"chapters\": [ { \"id\": \"a\", \"remove\": true } ] }", bad, bw ) && bad.chapters.empty () );

    if ( failures ) { printf ( "%d failure(s)\n", failures ); return 1; }
    printf ( "ri_c6b_tests: all passed\n" );
    return 0;
}
