// ReImagined (C3): see devicerules.h

#include <stdio.h>
#include <string.h>

#include "reimagined/taskmanager/devicerules.h"

int RiDeviceTrackText ( int personstatus, float version, const char *cell, const char *lastseen,
                        char *text, int textsize )
{
    if ( textsize <= 0 ) return RI_TRACK_NODATA;
    text [0] = 0;
    if ( personstatus != 0 ) return RI_TRACK_OFFLINE;
    if ( !cell || !*cell ) return RI_TRACK_NODATA;

    if ( version >= 2.0f && lastseen && *lastseen ) {
        char when [32];
        size_t n = strcspn ( lastseen, "," );
        if ( n >= sizeof ( when ) ) n = sizeof ( when ) - 1;
        memcpy ( when, lastseen, n );
        when [n] = 0;
        snprintf ( text, (size_t) textsize, "%s, %s", cell, when );
    }
    else
        snprintf ( text, (size_t) textsize, "%s", cell );
    return RI_TRACK_OK;
}
