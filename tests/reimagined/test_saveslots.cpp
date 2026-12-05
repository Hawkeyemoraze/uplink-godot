// ReImagined: unit tests for A3 slot/backup file logic and lifetime stats.

#include <stdio.h>
#include <string.h>
#include <filesystem>
#include <fstream>

#include "reimagined/saveslots/slotfiles.h"
#include "reimagined/stats/lifestats.h"

namespace fs = std::filesystem;
static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

static void Write ( const fs::path &p, const char *text ) { std::ofstream f ( p, std::ios::binary ); f << text; }
static std::string Read ( const fs::path &p ) { std::ifstream f ( p, std::ios::binary ); return std::string ( std::istreambuf_iterator<char> ( f ), {} ); }

int main ()
{
    fs::path root = fs::temp_directory_path () / "ri_a3_test";
    fs::remove_all ( root );
    fs::create_directories ( root );
    std::string ud = root.string () + "/";
    const char *h = "Neo";

    std::string n;
    CHECK ( RiSlotSanitizeName ( "  My slot-1!?  ", n ) && n == "My slot-1" );
    CHECK ( !RiSlotSanitizeName ( "   ", n ) );
    CHECK ( !RiSlotSanitizeName ( "../..", n ) || n == "" || n.find ( '.' ) == std::string::npos );
    CHECK ( RiSlotHandleOk ( "Neo" ) && !RiSlotHandleOk ( "a/b" ) && !RiSlotHandleOk ( ".." ) && !RiSlotHandleOk ( "" ) );

    // no live save yet
    CHECK ( !RiSlotSave ( ud.c_str (), h, "one" ) );

    Write ( root / "Neo.usr", "v1" );
    CHECK ( RiSlotSave ( ud.c_str (), h, "one" ) );
    CHECK ( RiSlotExists ( ud.c_str (), h, RI_SLOTS_NAMED, "one" ) );
    Write ( root / "Neo.usr", "v2" );
    CHECK ( RiSlotSave ( ud.c_str (), h, "one" ) );                         // overwrite keeps old in trash
    CHECK ( Read ( root / "slots/Neo/one.usr" ) == "v2" );
    int trashed = 0;
    for ( auto &e : fs::directory_iterator ( root / "trash" ) ) { (void) e; ++trashed; }
    CHECK ( trashed == 1 );

    // restore a slot: live save becomes the slot, previous live save kept
    Write ( root / "Neo.usr", "v3" );
    Write ( root / "Neo.tmp", "stale" );
    CHECK ( RiSlotRestore ( ud.c_str (), h, RI_SLOTS_NAMED, "one" ) );
    CHECK ( Read ( root / "Neo.usr" ) == "v2" );
    CHECK ( !fs::exists ( root / "Neo.tmp" ) );
    auto backups = RiSlotList ( ud.c_str (), h, RI_SLOTS_BACKUPS );
    CHECK ( backups.size () == 1 && Read ( root / "backups/Neo" / ( backups [0].name + ".usr" ) ) == "v3" );
    CHECK ( !RiSlotRestore ( ud.c_str (), h, RI_SLOTS_NAMED, "missing" ) );

    // trash a slot
    CHECK ( RiSlotTrash ( ud.c_str (), h, "one" ) );
    CHECK ( !RiSlotExists ( ud.c_str (), h, RI_SLOTS_NAMED, "one" ) );
    CHECK ( !RiSlotTrash ( ud.c_str (), h, "one" ) );

    // automatic backups: interval + pruning (keep 3), restore-undo files never pruned
    fs::remove_all ( root / "backups" );
    std::time_t t = 1000000;
    CHECK ( RiBackupMaybe ( ud.c_str (), h, 600, 3, t ) );
    CHECK ( !RiBackupMaybe ( ud.c_str (), h, 600, 3, t + 100 ) );
    for ( int i = 1; i <= 5; ++i ) {
        Write ( root / "Neo.usr", ( "b" + std::to_string ( i ) ).c_str () );
        CHECK ( RiBackupMaybe ( ud.c_str (), h, 600, 3, t + 700 * i ) );
    }
    CHECK ( RiSlotList ( ud.c_str (), h, RI_SLOTS_BACKUPS ).size () == 3 );

    // hardcore marker
    CHECK ( !RiHardcoreMarkRead ( ud.c_str (), h ) );
    RiHardcoreMarkWrite ( ud.c_str (), h, true );
    CHECK ( RiHardcoreMarkRead ( ud.c_str (), h ) );
    RiHardcoreMarkWrite ( ud.c_str (), h, false );
    CHECK ( !RiHardcoreMarkRead ( ud.c_str (), h ) );

    // lifetime stats round trip
    std::string sf = ud + "stats.txt";
    RiStatsSetFile ( sf.c_str () );
    RiStatAdd ( "a3.saves", 2 ); RiStatAdd ( "a3.saves" ); RiStatMax ( "x.best", 5 ); RiStatMax ( "x.best", 3 );
    RiStatsFlush ();
    RiStatsSetFile ( sf.c_str () );
    CHECK ( RiStatGet ( "a3.saves" ) == 3 && RiStatGet ( "x.best" ) == 5 && RiStatGet ( "nope" ) == 0 );

    fs::remove_all ( root );
    printf ( g_failures ? "%d FAILED\n" : "all A3 tests passed\n", g_failures );
    return g_failures ? 1 : 0;
}
