// ReImagined (F-MAIL): contact list and phone call screen. See phone_interface.h.

#include "stdafx.h"

#include <string>
#include <vector>

#include "eclipse.h"
#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "game/game.h"
#include "options/options.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "world/world.h"
#include "world/player.h"

#include "reimagined/cond/cond_game.h"
#include "reimagined/core/hudbuttons.h"
#include "reimagined/core/screenregistry.h"
#include "reimagined/corresp/corresp.h"
#include "reimagined/corresp/corresp_game.h"
#include "reimagined/corresp/corresp_ids.h"
#include "reimagined/corresp/phonecall.h"
#include "reimagined/corresp/phone_interface.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/localization/localization.h"

#include "mmgr.h"

#define ROW_H       18
#define MAX_ROWS    12
#define MAX_CHOICES 6

enum { MODE_LIST = 0, MODE_RINGING, MODE_CALL, MODE_NOTE };

static int         g_mode = MODE_LIST;
static std::string g_contact;               // ringing / in call / note about
static std::string g_note;
static std::string g_ringOnOpen;            // set by RiCorrespOpenPhone before the screen is created
static int         g_x0, g_y0, g_w, g_h;
static std::vector<std::string> g_rows;     // contact ids shown in the list

static void Rebuild ();

static std::string L1 ( const std::string &s ) { return RiUtf8ToLatin1 ( s ); }

static void Name ( char *out, size_t size, const char *what, int i ) { UplinkSnprintf ( out, size, "ri_corresp_%s %d", what, i ); }

static void RemoveDynamic ()
{
    char n [48];
    for ( int i = 0; i < MAX_ROWS; ++i ) {
        Name ( n, sizeof ( n ), "name", i ); EclRemoveButton ( n );
        Name ( n, sizeof ( n ), "mail", i ); EclRemoveButton ( n );
        Name ( n, sizeof ( n ), "call", i ); EclRemoveButton ( n );
    }
    for ( int i = 0; i < MAX_CHOICES; ++i ) { Name ( n, sizeof ( n ), "choice", i ); EclRemoveButton ( n ); }
    EclRemoveButton ( "ri_corresp_text" );
    EclRemoveButton ( "ri_corresp_hangup" );
    EclRemoveButton ( "ri_corresp_answer" );
}

static void SetCaption ( const char *name, const std::string &text )
{
    if ( EclGetButton ( (char *) name ) ) EclGetButton ( (char *) name )->SetCaption ( (char *) text.c_str () );
}

static int ButtonIndex ( Button *button )
{
    const char *space = strrchr ( button->name, ' ' );
    return space ? atoi ( space + 1 ) : -1;
}

static std::string ContactName ( const std::string &id )
{
    const RiContactDef *c = RiContactFind ( id );
    return c ? L1 ( c->name ) : id;
}

static void ShowNote ( const std::string &contact, const std::string &note )
{
    g_mode = MODE_NOTE;
    g_contact = contact;
    g_note = note;
    Rebuild ();
}

static void BeginCall ( const std::string &contact, bool incoming )
{
    RiCorrespEnsurePerson ( contact );
    int r = RiCallBegin ( contact, incoming );
    switch ( r ) {
        case RI_CALL_ANSWERED:
        case RI_CALL_NOTHING:
            SgPlaySound ( RsArchiveFileOpen ( "sounds/phonepickup.wav" ), "sounds/phonepickup.wav", false );
            g_mode = MODE_CALL;
            g_contact = contact;
            Rebuild ();
            break;
        case RI_CALL_CUSTODY:   ShowNote ( contact, UT ( "reimagined.corresp.note_custody", "No answer.\n\nThe line is being forwarded to a detention facility." ) ); break;
        case RI_CALL_NOSERVICE: ShowNote ( contact, UT ( "reimagined.corresp.note_noservice", "This number is not in service." ) ); break;
        default:                ShowNote ( contact, UT ( "reimagined.corresp.note_noanswer", "No answer." ) ); break;
    }
}

static void TitleClick ( Button * )
{
    RiCallHangUp ();
    game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_NONE );
}

static void MailClick ( Button *button )
{
    int i = ButtonIndex ( button );
    if ( i < 0 || i >= (int) g_rows.size () ) return;
    const RiContactDef *c = RiContactFind ( g_rows [i] );
    if ( !c ) return;
    RiCorrespEnsurePerson ( c->id );
    std::string address = c->address;
    game->GetInterface ()->GetLocalInterface ()->RunScreen ( SCREEN_SENDMAIL );
    game->GetInterface ()->GetLocalInterface ()->Update ();
    EclRegisterCaptionChange ( "sendmail_to", (char *) address.c_str (), 1 );
}

static void CallClick ( Button *button )
{
    int i = ButtonIndex ( button );
    if ( i < 0 || i >= (int) g_rows.size () ) return;
    std::string contact = g_rows [i];
    BeginCall ( contact, !RiCorrespPendingCall ( contact ).empty () );
}

static void AnswerClick ( Button * ) { BeginCall ( g_contact, true ); }

static void ChoiceClick ( Button *button )
{
    RiCallChoose ( ButtonIndex ( button ) );
    if ( !RiCallActive () ) { g_mode = MODE_LIST; g_contact.clear (); }
    Rebuild ();
}

static void HangUpClick ( Button * )
{
    RiCallHangUp ();
    g_mode = MODE_LIST;
    g_contact.clear ();
    Rebuild ();
}

static void TextBox ( const std::string &text, int y, int h )
{
    EclRegisterButton ( g_x0, y, g_w, h, (char *) text.c_str (), "", "ri_corresp_text" );
    EclRegisterButtonCallbacks ( "ri_corresp_text", text_draw, NULL, NULL, NULL );
}

static void Rebuild ()
{
    RemoveDynamic ();
    if ( !EclGetButton ( "ri_corresp_title" ) ) return;

    char n [48];
    int y = g_y0 + 22;

    if ( g_mode == MODE_LIST ) {
        SetCaption ( "ri_corresp_title", UT ( "reimagined.corresp.contacts_title", "CONTACTS" ) );
        g_rows.clear ();
        for ( int i = 0; i < RiContactCount () && (int) g_rows.size () < MAX_ROWS; ++i )
            if ( RiCorrespKnown ( RiContactAt ( i )->id ) ) g_rows.push_back ( RiContactAt ( i )->id );

        if ( g_rows.empty () ) { TextBox ( UT ( "reimagined.corresp.no_contacts", "You have no contacts yet." ), y, 40 ); return; }

        for ( int i = 0; i < (int) g_rows.size (); ++i, y += ROW_H ) {
            const RiContactDef *c = RiContactFind ( g_rows [i] );
            std::string label = L1 ( c->name );
            if ( !RiCorrespPendingCall ( c->id ).empty () ) label += UT ( "reimagined.corresp.wants_call", "  (tried to call you)" );
            Name ( n, sizeof ( n ), "name", i );
            EclRegisterButton ( g_x0, y, g_w - 96, 15, (char *) label.c_str (), (char *) c->address.c_str (), n );
            EclRegisterButtonCallbacks ( n, textbutton_draw, NULL, NULL, button_highlight );
            Name ( n, sizeof ( n ), "mail", i );
            EclRegisterButton ( g_x0 + g_w - 92, y, 44, 15, UT ( "reimagined.corresp.mail", "Mail" ), UT ( "reimagined.corresp.mail_tip", "Write an email to this contact" ), n );
            EclRegisterButtonCallback ( n, MailClick );
            Name ( n, sizeof ( n ), "call", i );
            EclRegisterButton ( g_x0 + g_w - 44, y, 44, 15, UT ( "reimagined.corresp.call", "Call" ), UT ( "reimagined.corresp.call_tip", "Phone this contact" ), n );
            EclRegisterButtonCallback ( n, CallClick );
        }
        return;
    }

    SetCaption ( "ri_corresp_title", ContactName ( g_contact ) );

    if ( g_mode == MODE_RINGING ) {
        char text [256];
        UtFormat ( text, sizeof ( text ), UT ( "reimagined.corresp.ringing", "Incoming call from {1}." ), ContactName ( g_contact ).c_str () );
        TextBox ( text, y, 40 );
        EclRegisterButton ( g_x0, y + 46, 80, 15, UT ( "reimagined.corresp.answer", "Answer" ), UT ( "reimagined.corresp.answer_tip", "Take the call" ), "ri_corresp_answer" );
        EclRegisterButtonCallback ( "ri_corresp_answer", AnswerClick );
        EclRegisterButton ( g_x0 + 86, y + 46, 80, 15, UT ( "reimagined.corresp.ignore", "Not now" ), UT ( "reimagined.corresp.ignore_tip", "Let it ring. You can call back from your contacts." ), "ri_corresp_hangup" );
        EclRegisterButtonCallback ( "ri_corresp_hangup", HangUpClick );
        return;
    }

    if ( g_mode == MODE_NOTE ) {
        TextBox ( g_note, y, 60 );
        EclRegisterButton ( g_x0, y + 66, 80, 15, UT ( "reimagined.corresp.back", "Back" ), UT ( "reimagined.corresp.back_tip", "Back to your contacts" ), "ri_corresp_hangup" );
        EclRegisterButtonCallback ( "ri_corresp_hangup", HangUpClick );
        return;
    }

    // MODE_CALL
    RiCallView v = RiCallCurrent ();
    if ( !v.active ) { g_mode = MODE_LIST; Rebuild (); return; }
    int texth = g_h - 22 - 30 - MAX_CHOICES * ROW_H;
    if ( texth < 60 ) texth = 60;
    if ( texth > 170 ) texth = 170;
    TextBox ( L1 ( v.text ), y, texth );
    y += texth + 6;
    for ( int i = 0; i < (int) v.choices.size () && i < MAX_CHOICES; ++i, y += ROW_H ) {
        Name ( n, sizeof ( n ), "choice", i );
        std::string label = "> " + L1 ( v.choices [i] );
        EclRegisterButton ( g_x0, y, g_w, 15, (char *) label.c_str (), UT ( "reimagined.corresp.choice_tip", "Say this" ), n );
        EclRegisterButtonCallback ( n, ChoiceClick );
    }
    EclRegisterButton ( g_x0, y + 4, 80, 15, UT ( "reimagined.corresp.hang_up", "Hang up" ), UT ( "reimagined.corresp.hang_up_tip", "End the call" ), "ri_corresp_hangup" );
    EclRegisterButtonCallback ( "ri_corresp_hangup", HangUpClick );
}

RiPhoneInterface::RiPhoneInterface () {}
RiPhoneInterface::~RiPhoneInterface () {}

void RiPhoneInterface::Create ()
{
    if ( IsVisible () ) return;

    int screenw = app->GetOptions ()->GetOptionValue ( "graphics_screenwidth" );
    int screenh = app->GetOptions ()->GetOptionValue ( "graphics_screenheight" );
    int paneltop = (int) ( 100.0 * ( ( screenw * PANELSIZE ) / 188.0 ) + 30 );
    int panelwidth = (int) ( screenw * PANELSIZE );

    g_h = screenh - paneltop - 70;
    g_x0 = screenw - panelwidth;
    g_y0 = paneltop + 3;
    g_w = panelwidth - 7;

    LocalInterfaceScreen::CreateHeight ( g_h );

    EclRegisterButton ( g_x0, g_y0, g_w, 15, "", UT ( "reimagined.corresp.title_tip", "Close" ), "ri_corresp_title" );
    EclRegisterButtonCallback ( "ri_corresp_title", TitleClick );

    if ( !g_ringOnOpen.empty () ) {
        g_mode = MODE_RINGING;
        g_contact = g_ringOnOpen;
        g_ringOnOpen.clear ();
        SgPlaySound ( RsArchiveFileOpen ( "sounds/ringout.wav" ), "sounds/ringout.wav", false );
    }
    else if ( RiCallActive () ) g_mode = MODE_CALL;
    else g_mode = MODE_LIST;
    Rebuild ();
}

void RiPhoneInterface::Remove ()
{
    if ( !IsVisible () ) return;
    RemoveDynamic ();
    EclRemoveButton ( "ri_corresp_title" );
    LocalInterfaceScreen::Remove ();
}

void RiPhoneInterface::Update () {}

bool RiPhoneInterface::IsVisible ()
{
    return EclGetButton ( "ri_corresp_title" ) != NULL;
}

int RiPhoneInterface::ScreenID ()
{
    return SCREEN_RI_CORRESP_PHONE;
}

RI_REGISTER_LOCAL_SCREEN ( SCREEN_RI_CORRESP_PHONE, RiPhoneInterface );

void RiCorrespOpenPhone ( const std::string &ringingContact )
{
    if ( !game || !game->GetInterface () ) return;
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    RiCallHangUp ();
    g_ringOnOpen = ringingContact;
    if ( li->InScreen () == SCREEN_RI_CORRESP_PHONE ) li->RunScreen ( SCREEN_NONE );
    li->RunScreen ( SCREEN_RI_CORRESP_PHONE );
}

// Toolbar button: shown once the agent knows at least one contact.
static bool Phone_Visible ()
{
    for ( int i = 0; i < RiContactCount (); ++i ) if ( RiCorrespKnown ( RiContactAt ( i )->id ) ) return true;
    return false;
}

static const RiHudButton kPhoneButton = {
    "ri_corresp_contacts", "Phone", "Your contacts: mail them or call them",
    NULL, NULL, NULL, SCREEN_RI_CORRESP_PHONE, NULL, Phone_Visible, 60
};
RI_REGISTER_HUD_BUTTON ( kPhoneButton );

struct PhoneScreenName { PhoneScreenName () { RiCondRegisterScreenName ( "ri_corresp_phone", SCREEN_RI_CORRESP_PHONE ); } };
static PhoneScreenName g_phoneScreenName;
