// ReImagined: unit tests for GW-3 theme style switches (theme.txt "Style" lines).

#include <stdio.h>
#include <string.h>

#include "reimagined/ui/themestyle.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

int main ()
{
    RiThemeStyleReset ();
    CHECK ( !RiThemeGlassButtons () && !RiThemeGlow () );
    CHECK ( RiThemeStyleGet ( "buttons" ) == NULL && RiThemeStyleInt ( "glow", 7 ) == 7 );
    CHECK ( RiThemeGlassOpacity () > 0.69f && RiThemeGlassOpacity () < 0.71f );

    CHECK ( !RiThemeStyleParseLine ( "ButtonNormalA 0.1 0.2 0.3" ) );
    CHECK ( !RiThemeStyleParseLine ( "Font mono x.ttf" ) && !RiThemeStyleParseLine ( NULL ) );

    // Glow alone does nothing without glass buttons.
    CHECK ( RiThemeStyleParseLine ( "Style glow 1" ) );
    CHECK ( !RiThemeGlow () );

    CHECK ( RiThemeStyleParseLine ( "  style Buttons GLASS" ) );
    CHECK ( RiThemeGlassButtons () && RiThemeGlow () );
    CHECK ( RiThemeStyleIs ( "buttons", "glass" ) && !RiThemeStyleIs ( "buttons", "classic" ) );

    CHECK ( RiThemeStyleParseLine ( "Style opacity 5" ) && RiThemeGlassOpacity () > 0.09f && RiThemeGlassOpacity () < 0.11f );
    CHECK ( RiThemeStyleParseLine ( "Style opacity 250" ) && RiThemeGlassOpacity () == 1.0f );
    CHECK ( RiThemeStyleParseLine ( "Style opacity lots" ) && RiThemeGlassOpacity () > 0.69f );
    CHECK ( RiThemeStyleParseLine ( "Style buttons classic" ) && !RiThemeGlassButtons () && !RiThemeGlow () );

    CHECK ( RiThemeStyleParseLine ( "Style lonely" ) && RiThemeStyleGet ( "lonely" ) == NULL );

    // Many keys do not overflow.
    char line [64];
    for ( int i = 0; i < 100; ++i ) {
        snprintf ( line, sizeof ( line ), "Style key%d %d", i, i );
        CHECK ( RiThemeStyleParseLine ( line ) );
    }
    CHECK ( RiThemeStyleInt ( "key3", -1 ) == 3 );

    RiThemeStyleReset ();
    CHECK ( RiThemeStyleGet ( "glow" ) == NULL && !RiThemeGlassButtons () );

    if ( g_failures ) { printf ( "%d failure(s)\n", g_failures ); return 1; }
    printf ( "ri_gw3_tests: all passed\n" );
    return 0;
}
