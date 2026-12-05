// ReImagined (C7): the status-bar tool shape shared by Ransomware, Botnet_Controller and
// Update_Implant. One bar under the top toolbar per tool (rows below the C1 tools); the bar
// may carry extra click areas to its right (see Botnet_Controller).

#ifndef _included_c7bar_h
#define _included_c7bar_h

#include <stdio.h>
#include <string>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/miscutils.h"
#include "app/opengl_interface.h"

#include "interface/taskmanager/uplinktask.h"

#include "reimagined/localization/localization.h"
#include "reimagined/c7/c7game.h"

class C7Bar : public UplinkTask
{
protected:
    std::string status;
    int         row;

    void BarName ( char *out, size_t size ) { UplinkSnprintf ( out, size, "ri_c7_tool %d", SvbLookupPID ( this ) ); }

    void SetStatus ( const std::string &text )
    {
        if ( text == status ) return;
        status = text;
        char name [48];
        BarName ( name, sizeof ( name ) );
        Button *b = EclGetButton ( name );
        if ( b ) b->SetCaption ( (char *) status.c_str () );
    }

    static void BarClick ( Button *button )
    {
        int pid = -1;
        if ( sscanf ( button->name, "ri_c7_tool %d", &pid ) != 1 ) return;
        C7Bar *bar = static_cast<C7Bar *> ( (UplinkTask *) SvbGetTask ( pid ) );
        if ( bar ) bar->Clicked ();
    }

    static const char *ErrorText ( int r )
    {
        switch ( r ) {
            case RI_C7_NOTCONNECTED: return UT ( "reimagined.c7.err_notconnected", "connect to a system first" );
            case RI_C7_NOACCESS:     return UT ( "reimagined.c7.err_noaccess", "needs admin access" );
            case RI_C7_BADTARGET:    return UT ( "reimagined.c7.err_badtarget", "not a valid target" );
            case RI_C7_LIMIT:        return UT ( "reimagined.c7.err_limit", "limit reached for this version" );
            case RI_C7_COOLDOWN:     return UT ( "reimagined.c7.err_cooldown", "target hardened after an earlier attack" );
            case RI_C7_EXISTS:       return UT ( "reimagined.c7.err_exists", "already done here" );
            case RI_C7_SPENT:        return UT ( "reimagined.c7.err_spent", "recovering" );
            case RI_C7_TOOSMALL:     return UT ( "reimagined.c7.err_toosmall", "not enough nodes" );
            default:                 return "";
        }
    }

    void Close () { SvbRemoveTask ( SvbLookupPID ( this ) ); }

    std::string Line ( const char *label, const char *text )
    {
        return std::string ( label ) + ": " + text;
    }

public:
    C7Bar ( int r ) : UplinkTask (), row ( r ) {}

    virtual const char *Tooltip () = 0;
    virtual void Clicked () = 0;

    void Initialise () {}
    void SetTarget ( UplinkObject *, char *, int ) {}
    void MoveTo ( int, int, int ) {}

    void CreateInterface ()
    {
        if ( IsInterfaceVisible () ) return;
        char name [48];
        BarName ( name, sizeof ( name ) );
        EclRegisterButton ( 330, 20 + row * 17, 230, 15, (char *) status.c_str (), (char *) Tooltip (), name );
        EclRegisterButtonCallbacks ( name, textbutton_draw, BarClick, button_click, button_highlight );
    }

    void RemoveInterface ()
    {
        char name [48];
        BarName ( name, sizeof ( name ) );
        EclRemoveButton ( name );
    }

    void ShowInterface ()
    {
        if ( !IsInterfaceVisible () ) CreateInterface ();
        char name [48];
        BarName ( name, sizeof ( name ) );
        EclButtonBringToFront ( name );
    }

    bool IsInterfaceVisible ()
    {
        char name [48];
        BarName ( name, sizeof ( name ) );
        return EclGetButton ( name ) != NULL;
    }
};

#endif
