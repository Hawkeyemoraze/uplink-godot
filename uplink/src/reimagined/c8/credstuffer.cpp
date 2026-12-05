/*

  ReImagined (C8): Cred_Stuffer, sprays leaked logins at a login screen.

  Click the program, then click a password or user-id screen (like Password
  Breaker). A few seconds later it either fills in a working login (and gives
  the code, so A4 remembers it) or fails: a suspicious "repeated failed
  logins" log, and a 24-hour lockout for that machine. A monitored system
  starts a trace when the run starts. Odds: stuffing.cpp / c8rules.cpp.

  */

#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>
#include <GL/glu.h>

#include <stdio.h>
#include <string.h>

#include <string>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"
#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"
#include "app/serialise.h"

#include "game/game.h"

#include "interface/interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"

#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/c8/c8_game.h"
#include "reimagined/c8/stuffing.h"
#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"

#include "mmgr.h"

#define ST_OFF          0
#define ST_RUNNING      1
#define ST_DONE         2

#define BAR_WIDTH       150

class CredStuffer : public UplinkTask
{
public:
    CredStuffer () : status ( ST_OFF ), comp ( NULL ), ticks ( 1 ), progress ( 0 ), doneAt ( 0 ) {}

    void Names ( char *title, char *border, char *bar, char *close, size_t size )
    {
        int pid = SvbLookupPID ( this );
        snprintf ( title,  size, "ri_c8_stuff_title %d", pid );
        snprintf ( border, size, "ri_c8_stuff_border %d", pid );
        snprintf ( bar,    size, "ri_c8_stuff_bar %d", pid );
        snprintf ( close,  size, "ri_c8_stuff_close %d", pid );
    }

    int Version () const
    {
        int v = (int) ( version + 0.01f );
        return v < 1 ? 1 : v > RI_TUMBLER_VERSIONS ? RI_TUMBLER_VERSIONS : v;
    }

    void SetCaption ( const char *text )
    {
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        if ( EclGetButton ( p ) ) EclRegisterCaptionChange ( p, (char *) text, 0 );
    }

    void MoveTo ( int x, int y, int time_ms )
    {
        UplinkTask::MoveTo ( x, y, time_ms );
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        EclRegisterMovement ( t, x, y, time_ms );
        EclRegisterMovement ( b, x + 20, y, time_ms );
        EclRegisterMovement ( p, x + 20, y + 1, time_ms );
        EclRegisterMovement ( c, x + 20 + BAR_WIDTH, y + 1, time_ms );
    }

    void SetTarget ( UplinkObject *uo, char *uos, int )
    {
        if ( status != ST_OFF || !uo || !uos ) return;

        Computer *target = NULL;
        int difficulty = 1;
        user.clear ();
        password.clear ();

        if ( uo->GetOBJECTID () == OID_PASSWORDSCREEN ) {
            PasswordScreen *ps = (PasswordScreen *) uo;
            target = ps->GetComputer ();
            difficulty = ps->difficulty;
            password = ps->password;
        }
        else if ( uo->GetOBJECTID () == OID_USERIDSCREEN ) {
            UserIDScreen *uid = (UserIDScreen *) uo;
            target = uid->GetComputer ();
            difficulty = uid->difficulty;
            Button *name = EclGetButton ( "useridscreen_name" );
            if ( name && name->caption && name->caption [0] ) user = name->caption;
            else {
                user = "admin";
                if ( name ) name->SetCaption ( (char *) "admin" );
            }
            Record *rec = target ? target->recordbank.GetRecordFromName ( (char *) user.c_str () ) : NULL;
            char *pw = rec ? rec->GetField ( RECORDBANK_PASSWORD ) : NULL;
            if ( !pw ) { SetCaption ( UT ( "reimagined.c8.stuff_nouser", "No such user" ) ); return; }
            password = pw;
        }
        else return;

        if ( !target ) return;
        if ( RiC8StuffLockedOut ( target->ip ) ) {
            SetCaption ( UT ( "reimagined.c8.stuff_locked", "Locked out, try tomorrow" ) );
            return;
        }

        comp = target;
        targetbutton = uos;
        ticks = RiStuffTicks ( RiC8GetTuning (), difficulty, Version () );
        progress = 0;
        status = ST_RUNNING;

        Button *button = EclGetButton ( uos );
        if ( button ) MoveTo ( button->x, button->y + button->height + 2, 600 );
        SetCaption ( UT ( "reimagined.c8.stuff_running", "Trying leaked logins..." ) );

        if ( comp->security.IsRunning_Monitor () ) game->GetWorld ()->GetPlayer ()->GetConnection ()->BeginTrace ();
    }

    void Initialise () {}

    void Tick ( int n )
    {
        if ( !IsInterfaceVisible () ) return;

        if ( status == ST_DONE ) {
            if ( time ( NULL ) > doneAt + 3 ) { SvbRemoveTask ( this ); return; }
            return;
        }
        if ( status != ST_RUNNING ) return;

        if ( !EclGetButton ( (char *) targetbutton.c_str () ) ) { SvbRemoveTask ( this ); return; }    // the player left the screen

        progress += n;
        float done = (float) progress / (float) ticks;
        if ( done > 1.0f ) done = 1.0f;
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        Button *bar = EclGetButton ( p );
        if ( bar ) { bar->width = (int) ( BAR_WIDTH * done ); EclDirtyButton ( p ); }
        if ( progress < ticks ) return;

        if ( RiC8StuffAttempt ( comp, Version () ) ) {
            EclRegisterCaptionChange ( (char *) targetbutton.c_str (), (char *) password.c_str () );
            char code [128];
            if ( !user.empty () ) Computer::GenerateAccessCode ( (char *) user.c_str (), (char *) password.c_str (), code, sizeof ( code ) );
            else                  Computer::GenerateAccessCode ( (char *) password.c_str (), code, sizeof ( code ) );
            game->GetWorld ()->GetPlayer ()->GiveCode ( comp->ip, code );
            SgPlaySound ( RsArchiveFileOpen ( "sounds/done.wav" ), "sounds/done.wav" );
            SetCaption ( UT ( "reimagined.c8.stuff_in", "Login found" ) );
        }
        else {
            SetCaption ( UT ( "reimagined.c8.stuff_fail", "No match (attempts logged)" ) );
        }
        if ( bar ) { bar->width = BAR_WIDTH; EclDirtyButton ( p ); }
        status = ST_DONE;
        doneAt = time ( NULL );
    }

    static void BarDraw ( Button *button, bool highlighted, bool )
    {
        glBegin ( GL_QUADS );
            glColor4f ( 0.6f, 0.2f, 0.1f, highlighted ? 0.9f : 0.7f );
            glVertex2i ( button->x, button->y );
            glVertex2i ( button->x + button->width, button->y );
            glColor4f ( 0.3f, 0.1f, 0.05f, 0.7f );
            glVertex2i ( button->x + button->width, button->y + button->height );
            glVertex2i ( button->x, button->y + button->height );
        glEnd ();
        glColor4f ( 1.0f, 1.0f, 1.0f, 1.0f );
        GciDrawText ( button->x + 5, button->y + button->height / 2 + 3, button->caption, HELVETICA_10 );
    }

    static void BorderDraw ( Button *button, bool highlighted, bool clicked )
    {
        glColor4f ( 0.1f, 0.05f, 0.05f, ALPHA );
        glBegin ( GL_QUADS );
            glVertex2i ( button->x, button->y );
            glVertex2i ( button->x + button->width, button->y );
            glVertex2i ( button->x + button->width, button->y + button->height );
            glVertex2i ( button->x, button->y + button->height );
        glEnd ();
        glColor4f ( 0.8f, 0.4f, 0.3f, 1.0f );
        border_draw ( button );
        (void) highlighted; (void) clicked;
    }

    static void TargetClick ( Button *button )
    {
        int pid;
        char bname [64];
        if ( sscanf ( button->name, "%63s %d", bname, &pid ) == 2 ) game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( pid );
    }

    static void CloseClick ( Button *button )
    {
        int pid;
        char bname [64];
        if ( sscanf ( button->name, "%63s %d", bname, &pid ) == 2 ) SvbRemoveTask ( pid );
    }

    void CreateInterface ()
    {
        if ( IsInterfaceVisible () ) return;
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        EclRegisterButton ( 265, 450, 20, 15, "", UT ( "reimagined.c8.stuff_tip", "Credential Stuffer" ), t );
        button_assignbitmap ( t, "software/dec.tif" );
        EclRegisterButton ( 285, 450, BAR_WIDTH, 15, "", "", b );
        EclRegisterButtonCallbacks ( b, BorderDraw, TargetClick, button_click, button_highlight );
        EclRegisterButton ( 285, 451, BAR_WIDTH, 13, UT ( "reimagined.c8.stuff_select", "Click a login screen" ),
                            UT ( "reimagined.c8.stuff_bar_tip", "Uses the user databases in your memory and the logins you know" ), p );
        EclRegisterButtonCallbacks ( p, BarDraw, TargetClick, button_click, button_highlight );
        EclRegisterButton ( 285 + BAR_WIDTH, 451, 13, 13, "", UT ( "reimagined.c8.stuff_close_tip", "Close the stuffer" ), c );
        button_assignbitmaps ( c, "close.tif", "close_h.tif", "close_c.tif" );
        EclRegisterButtonCallback ( c, CloseClick );
        EclGetButton ( p )->width = BAR_WIDTH;
    }

    void RemoveInterface ()
    {
        if ( !IsInterfaceVisible () ) return;
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        EclRemoveButton ( t ); EclRemoveButton ( b ); EclRemoveButton ( p ); EclRemoveButton ( c );
    }

    void ShowInterface ()
    {
        if ( !IsInterfaceVisible () ) CreateInterface ();
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        EclButtonBringToFront ( t ); EclButtonBringToFront ( b ); EclButtonBringToFront ( p ); EclButtonBringToFront ( c );
    }

    bool IsInterfaceVisible ()
    {
        char t [64], b [64], p [64], c [64];
        Names ( t, b, p, c, sizeof ( t ) );
        return EclGetButton ( b ) != NULL;
    }

private:
    int status;
    Computer *comp;
    std::string targetbutton, user, password;
    int ticks, progress;
    time_t doneAt;
};

RI_REGISTER_TOOL ( "Cred_Stuffer", CredStuffer, RI_TOOL_NONE );
