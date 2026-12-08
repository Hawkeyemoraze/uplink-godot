// ReImagined (B8): DNS Lookup tool, see dnslookup.h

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
#include "world/vlocation.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"

#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/taskmanager/dnsrules.h"
#include "reimagined/taskmanager/dnslookup.h"

#include "mmgr.h"

RI_REGISTER_TOOL ( "DNS_Lookup", DNSLookup, RI_TOOL_NONE );

// Searches one root server's host records. Returns the address or NULL.
static char *Resolve ( const char *rootname, const char *query )
{
    Computer *root = game->GetWorld ()->GetComputer ( (char *) rootname );
    if ( !root ) return NULL;

    for ( int i = 0; i < root->recordbank.records.Size (); ++i ) {
        Record *rec = root->recordbank.records.GetData ( i );
        if ( !rec ) continue;
        char *address = rec->GetField ( (char *) "Address" );
        if ( address && RiDnsMatches ( query, rec->GetField ( (char *) RECORDBANK_NAME ), rec->GetField ( (char *) "System" ) ) )
            return address;
    }
    return NULL;
}

std::string RiDnsResolve ( const char *text, float version )
{
    char query [256];
    RiDnsNormalise ( text, query, sizeof ( query ) );
    char *address = Resolve ( RI_DNS_ROOT_A, query );
    if ( !address && RiDnsRootCount ( version ) >= 2 ) address = Resolve ( RI_DNS_ROOT_B, query );
    return address ? address : "";
}

DNSLookup::DNSLookup () : IPLookup ()
{
}

void DNSLookup::CreateInterface ()
{
    bool wasvisible = IsInterfaceVisible ();
    IPLookup::CreateInterface ();
    if ( wasvisible ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );
    EclRegisterCaptionChange ( name_display, UT ( "reimagined.b8.dns_prompt", "Enter host name" ), 0 );
    Button *button = EclGetButton ( name_display );
    if ( button ) button->SetTooltip ( UT ( "reimagined.b8.dns_tip", "Type a host name, e.g. www.acme-systems.net" ) );
}

void DNSLookup::Tick ( int n )
{
    if ( !IsInterfaceVisible () ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );

    if ( status == IPLOOKUP_INPROGRESS ) {

        Button *button = EclGetButton ( name_display );
        UplinkAssert ( button );
        char *text = StripCarriageReturns ( button->caption );
        std::string address = RiDnsResolve ( text, version );
        delete [] text;

        VLocation *vl = address.empty () ? NULL : game->GetWorld ()->GetVLocation ( (char *) address.c_str () );
        if ( vl ) {
            EclRegisterCaptionChange ( name_display, const_cast<char *> ( vl->computer.c_str () ) );		// ReImagined: const_cast: the library only reads it
            game->GetWorld ()->GetPlayer ()->GiveLink ( (char *) address.c_str () );
        }
        else
            EclRegisterCaptionChange ( name_display, UT ( "reimagined.b8.dns_notfound", "Host not found" ) );

        timeout = time ( NULL );
        status = IPLOOKUP_FINISHED;
    }
    else if ( status == IPLOOKUP_FINISHED ) {

        if ( time ( NULL ) > timeout + 5 ) {
            EclRegisterCaptionChange ( name_display, UT ( "reimagined.b8.dns_prompt", "Enter host name" ) );
            status = IPLOOKUP_IDLE;
        }
    }
}
