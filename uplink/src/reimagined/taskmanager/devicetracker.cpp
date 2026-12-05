// ReImagined (C3): Device Tracker tool, see devicetracker.h

#ifdef WIN32
#include <windows.h>
#endif

#include <string.h>

#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"

#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/taskmanager/devicerules.h"
#include "reimagined/taskmanager/devicetracker.h"

#include "mmgr.h"

RI_REGISTER_TOOL ( "Device_Tracker", DeviceTracker, RI_TOOL_NONE );

DeviceTracker::DeviceTracker () : IPLookup ()
{
}

void DeviceTracker::CreateInterface ()
{
    bool wasvisible = IsInterfaceVisible ();
    IPLookup::CreateInterface ();
    if ( wasvisible ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );
    EclRegisterCaptionChange ( name_display, UT ( "reimagined.c3.track_prompt", "Enter person" ), 0 );
    Button *button = EclGetButton ( name_display );
    if ( button ) button->SetTooltip ( UT ( "reimagined.c3.track_tip", "Type a name while connected to Meridian Telecom Call Records" ) );
}

void DeviceTracker::Tick ( int n )
{
    if ( !IsInterfaceVisible () ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );

    if ( status == IPLOOKUP_INPROGRESS ) {

        Button *button = EclGetButton ( name_display );
        UplinkAssert ( button );
        char *name = StripCarriageReturns ( button->caption );

        char *result = NULL;
        char text [128];
        Computer *server = game->GetWorld ()->GetComputer ( (char *) RI_DEVICE_SERVER );
        char *target = game->GetWorld ()->GetPlayer ()->GetConnection ()->GetTarget ();

        if ( !server || !target || strcmp ( target, server->ip ) != 0 )
            result = UT ( "reimagined.c3.track_noaccess", "No carrier link" );
        else {
            Record *rec = server->recordbank.GetRecordFromName ( name );
            Person *person = game->GetWorld ()->GetPerson ( name );
            if ( !rec || !person )
                result = UT ( "reimagined.c3.track_unknown", "No such subscriber" );
            else {
                int r = RiDeviceTrackText ( person->GetStatus (), version, rec->GetField ( (char *) "Last cell" ),
                                            rec->GetField ( (char *) "Last seen" ), text, sizeof ( text ) );
                if ( r == RI_TRACK_OK )           result = text;
                else if ( r == RI_TRACK_OFFLINE ) result = UT ( "reimagined.c3.track_offline", "Device offline" );
                else                              result = UT ( "reimagined.c3.track_nodata", "No location data" );
            }
        }
        EclRegisterCaptionChange ( name_display, result );
        delete [] name;

        timeout = time ( NULL );
        status = IPLOOKUP_FINISHED;
    }
    else if ( status == IPLOOKUP_FINISHED ) {

        if ( time ( NULL ) > timeout + 5 ) {
            EclRegisterCaptionChange ( name_display, UT ( "reimagined.c3.track_prompt", "Enter person" ) );
            status = IPLOOKUP_IDLE;
        }
    }
}
