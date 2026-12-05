// ReImagined (C3): Route Tap tool, see routetap.h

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
#include "world/player.h"
#include "world/vlocation.h"

#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/c3/taprules.h"
#include "reimagined/c3/tapgame.h"
#include "reimagined/taskmanager/routetap.h"

#include "mmgr.h"

RI_REGISTER_TOOL ( "Route_Tap", RouteTap, RI_TOOL_NONE );

RouteTap::RouteTap () : IPLookup ()
{
}

void RouteTap::CreateInterface ()
{
    bool wasvisible = IsInterfaceVisible ();
    IPLookup::CreateInterface ();
    if ( wasvisible ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );
    EclRegisterCaptionChange ( name_display, UT ( "reimagined.c3.rtap_prompt", "Enter hop IP" ), 0 );
    Button *button = EclGetButton ( name_display );
    if ( button ) button->SetTooltip ( UT ( "reimagined.c3.rtap_tip", "Type the IP of a bounce server in your route to tap it" ) );
}

void RouteTap::Tick ( int n )
{
    if ( !IsInterfaceVisible () ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );

    if ( status == IPLOOKUP_INPROGRESS ) {

        Button *button = EclGetButton ( name_display );
        UplinkAssert ( button );
        char *ip = StripCarriageReturns ( button->caption );

        char *result;
        switch ( RiTapInstallOnRoute ( ip, version ) ) {
            case RI_TAPINSTALL_OK:     result = UT ( "reimagined.c3.rtap_ok", "Tap installed" ); break;
            case RI_TAPINSTALL_LIMIT:  result = UT ( "reimagined.c3.rtap_limit", "Too many taps" ); break;
            case RI_TAPINSTALL_EXISTS: result = UT ( "reimagined.c3.rtap_exists", "Already tapped" ); break;
            default:                   result = UT ( "reimagined.c3.rtap_notroute", "Not a bounce server" ); break;
        }
        EclRegisterCaptionChange ( name_display, result );
        delete [] ip;

        timeout = time ( NULL );
        status = IPLOOKUP_FINISHED;
    }
    else if ( status == IPLOOKUP_FINISHED ) {

        if ( time ( NULL ) > timeout + 5 ) {
            EclRegisterCaptionChange ( name_display, UT ( "reimagined.c3.rtap_prompt", "Enter hop IP" ) );
            status = IPLOOKUP_IDLE;
        }
    }
}
