// ReImagined: unit tests for A5 notes and checklists.

#include <stdio.h>
#include <string.h>

#include "reimagined/core/saveext.h"
#include "reimagined/notes/notes.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

int main ()
{
    RiNotesResetAll ();
    CHECK ( RiNotesPageCount () == 0 && RiNotesFind ( "general" ) == NULL );

    RiNotePage *g = RiNotesGetPage ( RI_NOTES_GENERAL_KEY, "General" );
    CHECK ( g && RiNotesGetPage ( RI_NOTES_GENERAL_KEY, "other" ) == g && RiNotesPageCount () == 1 );

    CHECK ( RiNotesAddItem ( g, "  call Bob \t back  " ) );
    CHECK ( g->items [0].text == "call Bob   back" );
    CHECK ( !RiNotesAddItem ( g, "    " ) && !RiNotesAddItem ( g, "" ) && !RiNotesAddItem ( g, NULL ) );
    std::string longline ( 400, 'x' );
    CHECK ( RiNotesAddItem ( g, longline.c_str () ) && g->items [1].text.size () == RI_NOTES_TEXT_MAX );

    CHECK ( RiNotesAddPasted ( g, "alpha\r\nbeta\n\n  \ngamma" ) == 3 && g->items.size () == 5 );
    CHECK ( g->items [4].text == "gamma" );
    CHECK ( RiNotesAddPasted ( g, NULL ) == 0 && RiNotesAddPasted ( NULL, "x" ) == 0 );

    g->items [0].done = true;
    g->items [3].done = true;
    CHECK ( RiNotesOpenCount ( g ) == 3 );
    CHECK ( RiNotesClearDone ( g ) == 2 && g->items.size () == 3 && g->items [0].text.size () == RI_NOTES_TEXT_MAX );
    CHECK ( RiNotesRemoveItem ( g, 0 ) && !RiNotesRemoveItem ( g, 9 ) && g->items.size () == 2 );

    // a page fills up
    std::string many;
    for ( int i = 0; i < 100; ++i ) many += "line\n";
    int added = RiNotesAddPasted ( g, many.c_str () );
    CHECK ( added == RI_NOTES_ITEMS_MAX - 2 && g->items.size () == RI_NOTES_ITEMS_MAX );
    CHECK ( !RiNotesAddItem ( g, "one more" ) );
    while ( g->items.size () > 2 ) RiNotesRemoveItem ( g, 2 );

    // mission pages
    std::string key = RiNotesMissionKey ( "Acme", "Mr X", "Steal the file" );
    CHECK ( key == "m:Acme|Mr X|Steal the file" );
    RiNotePage *m = RiNotesGetPage ( key.c_str (), "Steal the file" );
    CHECK ( m && m != g && RiNotesAddItem ( m, "target 1.2.3.4", true ) );
    RiNotesSetFocus ( key.c_str () );
    CHECK ( RiNotesGetFocus () == key );

    // notebook size cap
    for ( int i = 2; i < RI_NOTES_PAGES_MAX; ++i ) { char k [16]; snprintf ( k, sizeof ( k ), "p%d", i ); CHECK ( RiNotesGetPage ( k, k ) ); }
    CHECK ( RiNotesPageCount () == RI_NOTES_PAGES_MAX && RiNotesGetPage ( "overflow", "x" ) == NULL );

    // save/load
    const char *file = "ri_a5_test.bin";
    FILE *f = fopen ( file, "wb" );
    CHECK ( f && RiSaveExtWriteChunk ( f ) );
    fclose ( f );
    RiNotesResetAll ();
    RiSaveExtResetAll ();
    CHECK ( RiNotesPageCount () == 0 );
    f = fopen ( file, "rb" );
    CHECK ( f && RiSaveExtReadChunk ( f ) );
    fclose ( f );
    CHECK ( RiNotesPageCount () == RI_NOTES_PAGES_MAX );
    RiNotePage *m2 = RiNotesFind ( key.c_str () );
    CHECK ( m2 && m2->items.size () == 1 && m2->items [0].done && m2->items [0].text == "target 1.2.3.4" );
    RiNotePage *g2 = RiNotesFind ( RI_NOTES_GENERAL_KEY );
    CHECK ( g2 && g2->items.size () == 2 );
    remove ( file );

    // an empty notebook writes nothing
    RiNotesResetAll ();
    RiNotesGetPage ( "x", "x" );
    f = fopen ( file, "wb" );
    CHECK ( f && RiSaveExtWriteChunk ( f ) );
    fclose ( f );
    RiSaveExtResetAll ();
    f = fopen ( file, "rb" );
    CHECK ( f && RiSaveExtReadChunk ( f ) && RiNotesPageCount () == 0 );
    fclose ( f );
    remove ( file );

    printf ( g_failures ? "%d FAILED\n" : "all A5 tests passed\n", g_failures );
    return g_failures ? 1 : 0;
}
