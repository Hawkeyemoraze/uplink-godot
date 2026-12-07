/*

  ReImagined (C8): one-use zero-day exploits (programs "0day_<Layer>", version = level).

    0day_Proxy / 0day_Firewall / 0day_Monitor
        Run while connected: bypasses one such system of the computer you are on,
        if its level is at most the exploit's, until you disconnect.
    0day_Login
        Click onto a password or user-id screen: fills in the login (no code is kept).
    0day_Lock
        Click onto a Security v2 lock (VDPIN, pattern): opens it.

  Quiet: no log, no trace start. The program deletes itself from memory when it
  works; when it can't (wrong target, level too low) it stays. Bypasses are kept
  in the "C8.zeroday" block so a save/load never leaves a system bypassed.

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
#include <vector>

#include "eclipse.h"
#include "gucci.h"
#include "vanbakel.h"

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
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/recordbank.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/useridscreen.h"

#include "reimagined/c8/c8_game.h"
#include "reimagined/c8/stuffing.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"
#include "reimagined/core/toolregistry.h"
#include "reimagined/localization/localization.h"
#include "reimagined/security/puzzlescreen.h"
#include "reimagined/security/puzzlescreen_interface.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/security/securityv2_ids.h"
#include "reimagined/stats/lifestats.h"

#include "mmgr.h"

// ---- active bypasses ------------------------------------------------------------------------

struct ExploitBypass
{
    std::string ip;
    int index;
};

static std::vector<ExploitBypass> g_bypasses;

static void EndBypass ( const ExploitBypass &b )
{
    VLocation *vl = game && game->GetWorld () ? game->GetWorld ()->GetVLocation ( (char *) b.ip.c_str () ) : NULL;
    Computer *comp = vl ? vl->GetComputer () : NULL;
    SecuritySystem *s = comp ? comp->security.GetSystem ( b.index ) : NULL;
    if ( s ) s->EndBypass ();
}

static void ZeroDay_Tick ()
{
    if ( g_bypasses.empty () || !RiC8GameUp () ) return;
    Player *player = game->GetWorld ()->GetPlayer ();
    for ( size_t i = 0; i < g_bypasses.size (); ) {
        if ( !player->IsConnected () || g_bypasses [i].ip != player->remotehost.str () ) {
            EndBypass ( g_bypasses [i] );
            g_bypasses.erase ( g_bypasses.begin () + i );
        }
        else ++i;
    }
}
RI_REGISTER_TICK ( ZeroDay_Tick );

static bool ConsumeProgram ( const char *title, float version )
{
    DataBank &db = game->GetWorld ()->GetPlayer ()->gateway.databank;
    for ( int i = 0; i < db.GetDataSize (); ++i ) {
        Data *d = db.GetDataFile ( i );
        if ( d && d->TYPE == DATATYPE_PROGRAM && strcmp ( d->title, title ) == 0 && d->version == version ) {
            db.RemoveDataFile ( i );
            return true;
        }
    }
    return false;
}

// Bypasses the strongest system of this type the exploit can beat. Returns a message key.
const char *RiZeroDayBypass ( int kind, int level, bool *ok )
{
    *ok = false;
    Player *player = game->GetWorld ()->GetPlayer ();
    if ( !player->IsConnected () ) return UT ( "reimagined.c8.z_connect", "Connect to a system first" );
    VLocation *vl = player->GetRemoteHost ();
    Computer *comp = vl ? vl->GetComputer () : NULL;
    if ( !comp ) return UT ( "reimagined.c8.z_connect", "Connect to a system first" );

    int type = kind == RI_EXPLOIT_PROXY ? SECURITY_TYPE_PROXY : kind == RI_EXPLOIT_FIREWALL ? SECURITY_TYPE_FIREWALL : SECURITY_TYPE_MONITOR;
    int best = -1, tooStrong = 0;
    for ( int i = 0; i < comp->security.NumSystems (); ++i ) {
        SecuritySystem *s = comp->security.GetSystem ( i );
        if ( !s || s->TYPE != type || !s->enabled || s->bypassed ) continue;
        if ( s->level > level ) { tooStrong = s->level; continue; }
        if ( best < 0 || s->level > comp->security.GetSystem ( best )->level ) best = i;
    }
    if ( best < 0 ) return tooStrong ? UT ( "reimagined.c8.z_weak", "That system is too strong for this exploit" )
                                     : UT ( "reimagined.c8.z_none", "Nothing here for this exploit" );
    comp->security.GetSystem ( best )->Bypass ();
    ExploitBypass b;
    b.ip = comp->ip;
    b.index = best;
    g_bypasses.push_back ( b );
    *ok = true;
    return UT ( "reimagined.c8.z_done", "Exploit worked" );
}

// ---- the program --------------------------------------------------------------------------

class ZeroDay : public UplinkTask
{
public:
    ZeroDay ( int newkind ) : kind ( newkind ), started ( false ), finishedAt ( 0 ) {}

    int Level () const { int v = (int) ( version + 0.01f ); return v < 1 ? 1 : v; }
    bool Clicked () const { return kind == RI_EXPLOIT_LOGIN || kind == RI_EXPLOIT_LOCK; }

    void Names ( char *title, char *bar, size_t size )
    {
        int pid = SvbLookupPID ( this );
        snprintf ( title, size, "ri_c8_zd_title %d", pid );
        snprintf ( bar,   size, "ri_c8_zd_bar %d", pid );
    }

    void Say ( const char *text, bool done )
    {
        char t [64], b [64];
        Names ( t, b, sizeof ( t ) );
        if ( EclGetButton ( b ) ) EclRegisterCaptionChange ( b, (char *) text, 0 );
        if ( done ) finishedAt = time ( NULL );
    }

    void Used ()
    {
        ConsumeProgram ( RiExploitProgram ( kind ), version );
        RiStatAdd ( "c8.exploits_used" );
        Say ( UT ( "reimagined.c8.z_done", "Exploit worked" ), true );
    }

    void Initialise () {}

    void SetTarget ( UplinkObject *uo, char *uos, int )
    {
        if ( !Clicked () || finishedAt || !uo ) return;
        if ( kind == RI_EXPLOIT_LOGIN && uos && ( uo->GetOBJECTID () == OID_PASSWORDSCREEN || uo->GetOBJECTID () == OID_USERIDSCREEN ) ) {
            Computer *comp = ( (ComputerScreen *) uo )->GetComputer ();
            int need = RiC8MaxSecurityLevel ( comp );
            if ( need < 1 ) need = 1;
            if ( need > Level () ) { Say ( UT ( "reimagined.c8.z_weak", "That system is too strong for this exploit" ), false ); return; }
            std::string pw;
            if ( uo->GetOBJECTID () == OID_PASSWORDSCREEN ) pw = ( (PasswordScreen *) uo )->password;
            else {
                Button *name = EclGetButton ( "useridscreen_name" );
                if ( name && ( !name->caption || !name->caption [0] ) ) name->SetCaption ( (char *) "admin" );
                Record *rec = comp->recordbank.GetRecordFromName ( name && name->caption ? name->caption : (char *) "admin" );
                char *p = rec ? rec->GetField ( RECORDBANK_PASSWORD ) : NULL;
                if ( !p ) { Say ( UT ( "reimagined.c8.z_none", "Nothing here for this exploit" ), false ); return; }
                pw = p;
            }
            EclRegisterCaptionChange ( uos, (char *) pw.c_str () );
            Used ();
        }
        else if ( kind == RI_EXPLOIT_LOCK && uo->GetOBJECTID () == OID_RI_SECURITYPUZZLESCREEN ) {
            SecurityPuzzleScreenInterface *si = SecurityPuzzleScreenInterface::Current ();
            SecurityPuzzleScreen *ps = (SecurityPuzzleScreen *) uo;
            if ( !si || si->GetComputerScreen () != uo || !si->IsPlaying () ) return;
            if ( ps->difficulty > Level () ) { Say ( UT ( "reimagined.c8.z_weak", "That system is too strong for this exploit" ), false ); return; }
            RiPuzzle *puzzle = si->GetPuzzle ();
            for ( int guard = 0; guard < 10000 && si->IsPlaying () && !puzzle->Solved (); ++guard ) puzzle->ToolStep ();
            Used ();
        }
    }

    void Tick ( int )
    {
        if ( !IsInterfaceVisible () ) return;
        if ( finishedAt ) {
            if ( time ( NULL ) > finishedAt + 2 ) SvbRemoveTask ( this );
            return;
        }
        if ( !started && !Clicked () ) {
            started = true;
            bool ok = false;
            const char *msg = RiZeroDayBypass ( kind, Level (), &ok );
            if ( ok ) Used ();
            else Say ( msg, true );
        }
    }

    static void ClickBar ( Button *button )
    {
        int pid;
        char bname [64];
        if ( sscanf ( button->name, "%63s %d", bname, &pid ) == 2 ) game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( pid );
    }

    void CreateInterface ()
    {
        if ( IsInterfaceVisible () ) return;
        char t [64], b [64];
        Names ( t, b, sizeof ( t ) );
        EclRegisterButton ( 265, 470, 20, 15, "", UT ( "reimagined.c8.z_tip", "Zero-day exploit" ), t );
        button_assignbitmap ( t, "software/dec.tif" );
        EclRegisterButton ( 285, 470, 200, 15,
                            (char *) ( Clicked () ? UT ( "reimagined.c8.z_select", "Click the target screen" ) : UT ( "reimagined.c8.z_running", "Running exploit..." ) ),
                            UT ( "reimagined.c8.z_bar_tip", "One use only" ), b );
        EclRegisterButtonCallbacks ( b, textbutton_draw, ClickBar, button_click, button_highlight );
    }

    void RemoveInterface ()
    {
        if ( !IsInterfaceVisible () ) return;
        char t [64], b [64];
        Names ( t, b, sizeof ( t ) );
        EclRemoveButton ( t );
        EclRemoveButton ( b );
    }

    void ShowInterface ()
    {
        if ( !IsInterfaceVisible () ) CreateInterface ();
        char t [64], b [64];
        Names ( t, b, sizeof ( t ) );
        EclButtonBringToFront ( t );
        EclButtonBringToFront ( b );
    }

    bool IsInterfaceVisible ()
    {
        char t [64], b [64];
        Names ( t, b, sizeof ( t ) );
        return EclGetButton ( b ) != NULL;
    }

private:
    int kind;
    bool started;
    time_t finishedAt;
};

RI_REGISTER_TOOL_EXPR ( "0day_Proxy",    new ZeroDay ( RI_EXPLOIT_PROXY ),    RI_TOOL_NONE );
RI_REGISTER_TOOL_EXPR ( "0day_Firewall", new ZeroDay ( RI_EXPLOIT_FIREWALL ), RI_TOOL_NONE );
RI_REGISTER_TOOL_EXPR ( "0day_Monitor",  new ZeroDay ( RI_EXPLOIT_MONITOR ),  RI_TOOL_NONE );
RI_REGISTER_TOOL_EXPR ( "0day_Login",    new ZeroDay ( RI_EXPLOIT_LOGIN ),    RI_TOOL_NONE );
RI_REGISTER_TOOL_EXPR ( "0day_Lock",     new ZeroDay ( RI_EXPLOIT_LOCK ),     RI_TOOL_NONE );

int RiZeroDayActiveBypasses () { return (int) g_bypasses.size (); }

// ---- save block "C8.zeroday" v1: end the bypasses after a load ------------------------------

static void Z_Save ( FILE *f )
{
    RiWriteInt ( f, (int) g_bypasses.size () );
    for ( size_t i = 0; i < g_bypasses.size (); ++i ) { RiWriteStr ( f, g_bypasses [i].ip ); RiWriteInt ( f, g_bypasses [i].index ); }
}

static bool Z_Load ( FILE *f, int )
{
    int32_t n;
    if ( !RiReadCount ( f, n, 1000 ) ) return false;
    for ( int i = 0; i < n; ++i ) {
        ExploitBypass b;
        int32_t index;
        if ( !RiReadStr ( f, b.ip, 64 ) || !RiReadInt ( f, index ) ) return false;
        b.index = index;
        g_bypasses.push_back ( b );
    }
    return true;
}

static void Z_Reset ()             { g_bypasses.clear (); }
static bool Z_ShouldSave ()        { return !g_bypasses.empty (); }

static RiSaveExtRegistrar g_zReg ( "C8.zeroday", 1, Z_Save, Z_Load, Z_Reset, Z_ShouldSave );
