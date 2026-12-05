// ReImagined: unit tests for GW-2 theme fonts (theme.txt "Font" lines).

#include <stdio.h>
#include <string.h>

#include "reimagined/ui/themefonts.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

int main ()
{
    RiThemeFontsReset ();
    for ( int i = 0; i < RI_FONT_SLOT_COUNT; ++i ) {
        CHECK ( RiThemeFontFile ( i ) == NULL );
        CHECK ( RiThemeFontSize ( i ) == RiThemeFontDefaultSize ( i ) );
    }
    CHECK ( RiThemeFontSize ( RI_FONT_SLOT_SMALL ) == 9 && RiThemeFontSize ( RI_FONT_SLOT_LARGE ) == 16 );

    // Colour lines are not ours.
    CHECK ( !RiThemeFontsParseLine ( "Background 0.0 0.0 0.0" ) );
    CHECK ( !RiThemeFontsParseLine ( "" ) && !RiThemeFontsParseLine ( NULL ) );
    CHECK ( !RiThemeFontsParseLine ( "Fonts are nice 1 2 3" ) );

    // Valid lines.
    CHECK ( RiThemeFontsParseLine ( "Font mono fonts/JetBrainsMono-Regular.ttf 12" ) );
    CHECK ( RiThemeFontFile ( RI_FONT_SLOT_MONO ) && strcmp ( RiThemeFontFile ( RI_FONT_SLOT_MONO ), "fonts/JetBrainsMono-Regular.ttf" ) == 0 );
    CHECK ( RiThemeFontSize ( RI_FONT_SLOT_MONO ) == 12 );
    CHECK ( RiThemeFontsParseLine ( "  font LARGE fonts/Michroma.ttf" ) );
    CHECK ( RiThemeFontFile ( RI_FONT_SLOT_LARGE ) && RiThemeFontSize ( RI_FONT_SLOT_LARGE ) == 16 );

    // Font lines that are rejected but still consumed.
    CHECK ( RiThemeFontsParseLine ( "Font huge x.ttf 12" ) );
    CHECK ( RiThemeFontsParseLine ( "Font small" ) && RiThemeFontFile ( RI_FONT_SLOT_SMALL ) == NULL );
    CHECK ( RiThemeFontsParseLine ( "Font small ../../evil.ttf" ) && RiThemeFontFile ( RI_FONT_SLOT_SMALL ) == NULL );
    CHECK ( RiThemeFontsParseLine ( "Font small /etc/x.ttf" ) && RiThemeFontFile ( RI_FONT_SLOT_SMALL ) == NULL );
    CHECK ( RiThemeFontsParseLine ( "Font small C:x.ttf" ) && RiThemeFontFile ( RI_FONT_SLOT_SMALL ) == NULL );
    CHECK ( RiThemeFontsParseLine ( "Font normal a.ttf 500" ) && RiThemeFontSize ( RI_FONT_SLOT_NORMAL ) == 11 );

    CHECK ( strcmp ( RiThemeFontSlotName ( RI_FONT_SLOT_DISPLAY ), "display" ) == 0 );
    CHECK ( RiThemeFontFile ( -1 ) == NULL && RiThemeFontFile ( RI_FONT_SLOT_COUNT ) == NULL );

    RiThemeFontsReset ();
    CHECK ( RiThemeFontFile ( RI_FONT_SLOT_MONO ) == NULL && RiThemeFontSize ( RI_FONT_SLOT_MONO ) == 11 );

    if ( g_failures ) { printf ( "%d failure(s)\n", g_failures ); return 1; }
    printf ( "ri_gw2_tests: all passed\n" );
    return 0;
}
