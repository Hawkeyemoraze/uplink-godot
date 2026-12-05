// ReImagined: unit tests for D3 hi-res map texture naming.

#include <stdio.h>
#include <string.h>

#include "reimagined/worldmap/worldmap_hd.h"

static int g_failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { ++g_failures; printf ( "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond ); } } while (0)

// Stand-in for redshirt: pretend only worldmaplarge_hd.tif is provided by a mod.
int RsArchiveFileLayer ( char *filename )
{
    return strcmp ( filename, "graphics/worldmaplarge_hd.tif" ) == 0 ? 2 : -1;
}

int main ()
{
    char out [64];
    CHECK ( RiMapHdName ( "worldmaplarge.tif", out, sizeof ( out ) ) && strcmp ( out, "worldmaplarge_hd.tif" ) == 0 );
    CHECK ( RiMapHdName ( "worldmapsmall_defcon.tif", out, sizeof ( out ) ) && strcmp ( out, "worldmapsmall_defcon_hd.tif" ) == 0 );
    CHECK ( !RiMapHdName ( "noextension", out, sizeof ( out ) ) );
    CHECK ( !RiMapHdName ( "worldmaplarge.tif", out, 10 ) );
    CHECK ( !RiMapHdName ( NULL, out, sizeof ( out ) ) );

    CHECK ( RiMapTextureName ( "worldmaplarge.tif", out, sizeof ( out ) ) && strcmp ( out, "worldmaplarge_hd.tif" ) == 0 );
    CHECK ( !RiMapTextureName ( "worldmapsmall.tif", out, sizeof ( out ) ) && strcmp ( out, "worldmapsmall.tif" ) == 0 );

    if ( g_failures == 0 ) printf ( "worldmap_hd tests passed\n" );
    return g_failures ? 1 : 0;
}
