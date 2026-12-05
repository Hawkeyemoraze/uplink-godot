// ReImagined (C6-b): tests for the in-game manual's topic data.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "reimagined/data/rijson.h"
#include "reimagined/tutorial/manualdata.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

static bool Merge ( const std::string &text, const std::string &name, RiManualData &d, std::vector<std::string> &w )
{
    RiJson root; std::string error;
    if ( !RiJsonParse ( text, root, error ) ) { printf ( "%s: %s\n", name.c_str (), error.c_str () ); return false; }
    RiManualMergeFile ( root, name, d, w );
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

    if ( failures ) { printf ( "%d failure(s)\n", failures ); return 1; }
    printf ( "ri_c6b_tests: all passed\n" );
    return 0;
}
