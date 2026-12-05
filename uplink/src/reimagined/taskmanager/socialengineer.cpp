// ReImagined (C3): Social Engineer tool, see socialengineer.h

#ifdef WIN32
#include <windows.h>
#endif

#include <stdio.h>
#include <string.h>

#include "vanbakel.h"
#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"
#include "app/miscutils.h"

#include "game/game.h"

#include "world/world.h"

#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/c3/serules.h"
#include "reimagined/c3/segame.h"
#include "reimagined/taskmanager/socialengineer.h"

#include "mmgr.h"

RI_REGISTER_TOOL ( "Social_Engineer", SocialEngineer, RI_TOOL_NONE );

static void ButtonNames ( int pid, char *pretextname, char *channelname, int size )
{
    UplinkSnprintf ( pretextname, size, "iplookup_pretext %d", pid );
    UplinkSnprintf ( channelname, size, "iplookup_channel %d", pid );
}

SocialEngineer::SocialEngineer () : IPLookup ()
{
    pretext = 0;
    channel = RI_SE_EMAIL;
}

void SocialEngineer::PretextCaption ( int p, char *out, int outsize )
{
    const char *t;
    switch ( p ) {
        case 0:  t = UT ( "reimagined.c3.se_pretext0", "IT helpdesk" ); break;
        case 1:  t = UT ( "reimagined.c3.se_pretext1", "HR survey" ); break;
        case 2:  t = UT ( "reimagined.c3.se_pretext2", "Executive request" ); break;
        default: t = UT ( "reimagined.c3.se_pretext3", "Courier delivery" ); break;
    }
    UplinkSnprintf ( out, outsize, "%s", t );
}

void SocialEngineer::PretextClick ( Button *button )
{
    int pid;
    sscanf ( button->name, "iplookup_pretext %d", &pid );
    SocialEngineer *task = (SocialEngineer *) SvbGetTask ( pid );
    if ( !task ) return;
    task->pretext = ( task->pretext + 1 ) % RI_SE_PRETEXTS;
    char caption [64];
    PretextCaption ( task->pretext, caption, sizeof ( caption ) );
    EclRegisterCaptionChange ( button->name, caption, 0 );
}

void SocialEngineer::ChannelClick ( Button *button )
{
    int pid;
    sscanf ( button->name, "iplookup_channel %d", &pid );
    SocialEngineer *task = (SocialEngineer *) SvbGetTask ( pid );
    if ( !task ) return;
    task->channel = task->channel == RI_SE_EMAIL ? RI_SE_PHONE : RI_SE_EMAIL;
    EclRegisterCaptionChange ( button->name, task->channel == RI_SE_EMAIL ? UT ( "reimagined.c3.se_email", "Email" ) : UT ( "reimagined.c3.se_phone", "Phone call" ), 0 );
}

void SocialEngineer::CreateInterface ()
{
    bool wasvisible = IsInterfaceVisible ();
    IPLookup::CreateInterface ();
    if ( wasvisible ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64], name_pretext [64], name_channel [64], caption [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );
    ButtonNames ( pid, name_pretext, name_channel, sizeof ( name_pretext ) );

    EclRegisterCaptionChange ( name_display, UT ( "reimagined.c3.se_prompt", "Enter company" ), 0 );
    Button *button = EclGetButton ( name_display );
    if ( button ) button->SetTooltip ( UT ( "reimagined.c3.se_tip", "Type the company whose staff you want to trick" ) );

    PretextCaption ( pretext, caption, sizeof ( caption ) );
    EclRegisterButton ( 305, 428, 102, 14, caption, UT ( "reimagined.c3.se_pretext_tip", "Click to change the cover story" ), name_pretext );
    EclRegisterButton ( 408, 428, 102, 14, channel == RI_SE_EMAIL ? UT ( "reimagined.c3.se_email", "Email" ) : UT ( "reimagined.c3.se_phone", "Phone call" ),
                        UT ( "reimagined.c3.se_channel_tip", "Click to switch between a phishing email and a phone call" ), name_channel );
    EclRegisterButtonCallbacks ( name_pretext, DisplayDraw, PretextClick, button_click, button_highlight );
    EclRegisterButtonCallbacks ( name_channel, DisplayDraw, ChannelClick, button_click, button_highlight );
}

void SocialEngineer::RemoveInterface ()
{
    if ( IsInterfaceVisible () ) {
        int pid = SvbLookupPID ( this );
        char name_pretext [64], name_channel [64];
        ButtonNames ( pid, name_pretext, name_channel, sizeof ( name_pretext ) );
        EclRemoveButton ( name_pretext );
        EclRemoveButton ( name_channel );
    }
    IPLookup::RemoveInterface ();
}

void SocialEngineer::ShowInterface ()
{
    IPLookup::ShowInterface ();
    int pid = SvbLookupPID ( this );
    char name_pretext [64], name_channel [64];
    ButtonNames ( pid, name_pretext, name_channel, sizeof ( name_pretext ) );
    EclButtonBringToFront ( name_pretext );
    EclButtonBringToFront ( name_channel );
}

void SocialEngineer::Tick ( int n )
{
    if ( !IsInterfaceVisible () ) return;

    int pid = SvbLookupPID ( this );
    char name_display [64];
    UplinkSnprintf ( name_display, sizeof ( name_display ), "iplookup_display %d", pid );

    if ( status == IPLOOKUP_INPROGRESS ) {

        Button *button = EclGetButton ( name_display );
        UplinkAssert ( button );
        char *company = StripCarriageReturns ( button->caption );

        char *result;
        switch ( RiSeAttempt ( company, channel, pretext, version ) ) {
            case RI_SE_RESULT_WIN:       result = UT ( "reimagined.c3.se_r_win", "Login sent by mail" ); break;
            case RI_SE_RESULT_FAIL:      result = UT ( "reimagined.c3.se_r_fail", "They didn't buy it" ); break;
            case RI_SE_RESULT_ALERT:     result = UT ( "reimagined.c3.se_r_alert", "Company on alert" ); break;
            case RI_SE_RESULT_NOACCOUNT: result = UT ( "reimagined.c3.se_r_noaccount", "No usable login" ); break;
            default:                     result = UT ( "reimagined.c3.se_r_unknown", "Unknown company" ); break;
        }
        EclRegisterCaptionChange ( name_display, result );
        delete [] company;

        timeout = time ( NULL );
        status = IPLOOKUP_FINISHED;
    }
    else if ( status == IPLOOKUP_FINISHED ) {

        if ( time ( NULL ) > timeout + 5 ) {
            EclRegisterCaptionChange ( name_display, UT ( "reimagined.c3.se_prompt", "Enter company" ) );
            status = IPLOOKUP_IDLE;
        }
    }
}
