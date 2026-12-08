// ReImagined: smoke mode "cmdlan" for the LAN view commands (cmd_lan.cpp, docs/reimagined/COMMANDS.md).
// Picks a LAN whose router links straight to a system that has a screen and no lock, subnet rule or
// guard (looked for, not assumed from one world), turns its security and trace off, buys HUD_LANView,
// LAN_Probe and LAN_Scan, and connects (no task manager on screen, as under the Godot front end). Then:
// lan.state on the router; lan.tool LAN_Probe on the router finds the router's links (link visibility,
// what the probe itself records); the chosen neighbour is made known as a better probe would make it;
// lan.select extends the connection, lan.connect moves there and shows its screen (LanMonitor's current
// system and the remote screen), lan.back drops it, lan.reset starts again at the router; lan.tool
// LAN_Scan starts and runs. Plus the refusals (not_connected, not_lan, no_lan_view, no_system, bad_args,
// wrong_tool, already_there, nothing_to_drop).

#include <stdio.h>
#include <string.h>
#include <string>

#include "vanbakel.h"

#include "app/serialise.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"
#include "world/computer/securitysystem.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = std::string ( "cmdlan: " ) + b_; return -1; } } while (0)

int s_phase = 0, s_wait = 0, s_router = -1, s_next = -1, s_link = -1;
std::string s_ip;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
RiJson Sys ( const char *name, int system ) { return Run ( name, RiJson::Object ().Set ( "system", RiJson::Num ( system ) ) ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }

// The gateway keeps its HUD upgrade bits protected; the no_lan_view check takes one away for a moment.
struct HudPeek : Gateway
{
    static unsigned char &Bits ( Gateway *g ) { return g->*( &HudPeek::hudupgrades ); }
};

LanComputer *Lan ()
{
    VLocation *vl = s_ip.empty () ? NULL : game->GetWorld ()->GetVLocation ( (char *) s_ip.c_str () );
    Computer *c = vl ? vl->GetComputer () : NULL;
    return c && c->GetOBJECTID () == OID_LANCOMPUTER ? (LanComputer *) c : NULL;
}

void Open ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
}

// A neighbour of the router the agent can move to once it knows it: plain system with a screen.
bool Plain ( LanComputer *lan, int index )
{
    if ( !lan->systems.ValidIndex ( index ) ) return false;
    LanComputerSystem *s = lan->systems.GetData ( index );
    return s && s->screenIndex >= 0 && s->TYPE != LANSYSTEM_LOCK && s->TYPE != LANSYSTEM_MAINSERVER && s->TYPE != LANSYSTEM_ROUTER &&
           s->validSubnets.Size () == 0;
}

bool Pick ( LanComputer *lan, int &router, int &next, int &link )
{
    router = next = link = -1;
    for ( int i = 0; i < lan->systems.Size () && router < 0; ++i )
        if ( lan->systems.ValidIndex ( i ) && lan->systems.GetData ( i ) && lan->systems.GetData ( i )->TYPE == LANSYSTEM_ROUTER ) router = i;
    if ( router < 0 ) return false;
    for ( int i = 0; i < lan->links.Size () && next < 0; ++i ) {
        LanComputerLink *l = lan->links.ValidIndex ( i ) ? lan->links.GetData ( i ) : NULL;
        if ( !l ) continue;
        int other = l->from == router ? l->to : l->to == router ? l->from : -1;
        if ( other >= 0 && Plain ( lan, other ) ) { next = other; link = i; }
    }
    return next >= 0;
}

bool FindLan ()
{
    DArray<VLocation *> *all = game->GetWorld ()->locations.ConvertToDArray ();
    bool found = false;
    for ( int i = 0; all && i < all->Size () && !found; ++i ) {
        if ( !all->ValidIndex ( i ) || !all->GetData ( i ) ) continue;
        Computer *c = all->GetData ( i )->GetComputer ();
        if ( !c || c->TYPE != COMPUTER_TYPE_LAN || c->GetOBJECTID () != OID_LANCOMPUTER ) continue;
        if ( all->GetData ( i )->GetOBJECTID () == OID_VLOCATIONSPECIAL ) continue;     // enters somewhere other than the router
        int r, n, l;
        if ( !Pick ( (LanComputer *) c, r, n, l ) ) continue;
        s_ip = c->ip.str (); s_router = r; s_next = n; s_link = l;
        found = true;
    }
    delete all;
    return found;
}

bool Buy ( Player *p, const char *title, std::string &error )
{
    if ( p->gateway.databank.GetData ( (char *) title ) ) return true;
    RiJson r = Run ( "shop.buy", RiJson::Object ().Set ( "title", RiJson::Str ( title ) ) );
    if ( !r.GetBool ( "ok", false ) ) { error = std::string ( "cmdlan: shop.buy " ) + title + ": " + W ( r ); return false; }
    return true;
}

const RiJson *Find ( const RiJson &state, const char *list, int index )
{
    const RiJson *l = Res ( state ).Get ( list );
    for ( size_t i = 0; l && i < l->items.size (); ++i ) if ( l->items [i].GetInt ( "index", -1 ) == index ) return &l->items [i];
    return NULL;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );

    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "lan.state" ) ) != "not_connected", "lan.state while idle: %s", W ( Run ( "lan.state" ) ).c_str () );
        FAILIF ( !FindLan (), "no LAN whose router links to a plain system with a screen" );
        LanComputer *lan = Lan ();
        Open ( lan );
        lan->isrunning = true;
        RiSecurityV2Install ( lan, false );
        p->GiveLink ( lan->ip );
        char why [] = "Smoke test: LAN";
        p->ChangeBalance ( 200000, why );
        if ( !Buy ( p, "HUD_LANView", error ) || !Buy ( p, "LAN_Probe", error ) || !Buy ( p, "LAN_Scan", error ) ) return -1;
        FAILIF ( !p->gateway.HasHUDUpgrade ( HUDUPGRADE_LANVIEW ), "HUD_LANView bought but not installed" );
        // a computer that is not a LAN
        Computer *plain = game->GetWorld ()->GetComputer ( "Uplink Test Machine" );
        if ( plain ) {
            p->GiveLink ( plain->ip );
            RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( plain->ip.str () ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
            FAILIF ( !r.GetBool ( "ok", false ), "connect to %s: %s", plain->name.c_str (), W ( r ).c_str () );
            FAILIF ( Code ( Run ( "lan.state" ) ) != "not_lan", "lan.state on a computer that is not a LAN not refused" );
            Run ( "connection.disconnect" );
        }
        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( s_ip ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect to the LAN: %s", W ( r ).c_str () );
        SvbRemoveInterface ();                  // as under the Godot front end: no task manager on screen
        RiJson st = Run ( "lan.state" );
        FAILIF ( !st.GetBool ( "ok", false ), "lan.state: %s", W ( st ).c_str () );
        FAILIF ( Res ( st ).GetInt ( "current", -2 ) != s_router || Res ( st ).GetInt ( "selected", -2 ) != s_router, "not entered at the router %d: %s", s_router, W ( st ).c_str () );
        const RiJson *router = Find ( st, "systems", s_router );
        FAILIF ( !router || router->GetString ( "type", "" ) != "router" || !router->GetBool ( "in_connection", false ), "the router is not shown: %s", W ( st ).c_str () );
        FAILIF ( Find ( st, "systems", s_next ) != NULL && lan->systems.GetData ( s_next )->visible == LANSYSTEMVISIBLE_NONE, "a hidden system is listed" );
        // refusals
        unsigned char &bits = HudPeek::Bits ( &p->gateway );
        unsigned char hud = bits;
        bits = (unsigned char) ( hud & ~HUDUPGRADE_LANVIEW );
        bool off = !p->gateway.HasHUDUpgrade ( HUDUPGRADE_LANVIEW );
        std::string noView = Code ( Sys ( "lan.select", s_router ) );
        bits = hud;
        FAILIF ( off && noView != "no_lan_view", "lan.select without HUD_LANView: %s", noView.c_str () );
        FAILIF ( Code ( Sys ( "lan.select", 99999 ) ) != "no_system", "lan.select of no system not refused" );
        FAILIF ( Code ( Run ( "lan.select" ) ) != "bad_args", "lan.select without a system not refused" );
        FAILIF ( Code ( Run ( "lan.connect" ) ) != "already_there", "lan.connect to the router you are on not refused" );
        FAILIF ( Code ( Run ( "lan.back" ) ) != "nothing_to_drop", "lan.back at the router not refused" );
        FAILIF ( Code ( Run ( "lan.reset" ) ) != "nothing_to_drop", "lan.reset at the router not refused" );
        FAILIF ( Code ( Run ( "lan.tool", RiJson::Object ().Set ( "title", RiJson::Str ( "LAN_Probe" ) ) ) ) != "bad_args", "LAN_Probe without a system not refused" );
        FAILIF ( Code ( Run ( "lan.tool", RiJson::Object ().Set ( "title", RiJson::Str ( "File_Copier" ) ).Set ( "system", RiJson::Num ( s_router ) ) ) ) != "wrong_tool", "File_Copier as a LAN tool not refused" );
        // probe the router: it finds the router's links
        RiJson t = Run ( "lan.tool", RiJson::Object ().Set ( "title", RiJson::Str ( "LAN_Probe" ) ).Set ( "system", RiJson::Num ( s_router ) ) );
        FAILIF ( !t.GetBool ( "ok", false ), "lan.tool LAN_Probe: %s", W ( t ).c_str () );
        FAILIF ( !Res ( Run ( "lan.state" ) ).GetBool ( "view_open", false ), "the LAN view is not open after lan.tool" );
        s_wait = 0;
        s_phase = 1;
        return 500;
    }
    case 1: {
        LanComputer *lan = Lan ();
        FAILIF ( !lan, "the LAN is gone" );
        Open ( lan );
        LanComputerLink *l = lan->links.ValidIndex ( s_link ) ? lan->links.GetData ( s_link ) : NULL;
        FAILIF ( !l, "the link is gone" );
        if ( l->visible == LANLINKVISIBLE_NONE ) { FAILIF ( ++s_wait > 120, "LAN_Probe never found the router's link %d", s_link ); return 500; }
        RiJson st = Run ( "lan.state" );
        FAILIF ( !Find ( st, "links", s_link ), "lan.state does not list the probed link: %s", W ( st ).c_str () );
        // what a probe of a high enough version leaves; then probe the neighbour itself
        l->IncreaseVisibility ( LANLINKVISIBLE_AWARE );
        lan->systems.GetData ( s_next )->IncreaseVisibility ( LANSYSTEMVISIBLE_AWARE );
        RiJson t = Run ( "lan.tool", RiJson::Object ().Set ( "title", RiJson::Str ( "LAN_Probe" ) ).Set ( "system", RiJson::Num ( s_next ) ) );
        FAILIF ( !t.GetBool ( "ok", false ), "lan.tool LAN_Probe on %d: %s", s_next, W ( t ).c_str () );
        RiSmokeLog ( "cmdlan: router link found after %d waits; probing system %d", s_wait, s_next );
        s_wait = 0;
        s_phase = 2;
        return 500;
    }
    case 2: {
        LanComputer *lan = Lan ();
        FAILIF ( !lan, "the LAN is gone" );
        Open ( lan );
        if ( lan->systems.GetData ( s_next )->visible < LANSYSTEMVISIBLE_TYPE ) {
            FAILIF ( ++s_wait > 120, "LAN_Probe never found the type of system %d: %s", s_next, W ( Run ( "tools.list" ) ).c_str () );
            return 500;
        }
        RiSmokeLog ( "cmdlan: system %d known after %d waits", s_next, s_wait );
        RiJson st = Run ( "lan.state" );
        const RiJson *known = Find ( st, "systems", s_next );
        FAILIF ( !known || known->GetString ( "type", "unknown" ) == "unknown", "lan.state does not show the probed system's type: %s", W ( st ).c_str () );
        RiJson sel = Sys ( "lan.select", s_next );
        FAILIF ( !sel.GetBool ( "ok", false ) || !Res ( sel ).GetBool ( "selected_now", false ), "lan.select %d: %s", s_next, W ( sel ).c_str () );
        FAILIF ( LanMonitor::currentSelected != s_next || !LanMonitor::IsInConnection ( s_next ), "the selection did not extend the connection" );
        FAILIF ( !Res ( sel ).GetBool ( "can_connect", false ), "Connect not offered: %s", W ( sel ).c_str () );
        RiJson con = Run ( "lan.connect" );
        FAILIF ( !con.GetBool ( "ok", false ), "lan.connect: %s", W ( con ).c_str () );
        FAILIF ( LanMonitor::currentSystem != s_next, "LanMonitor is on %d, not %d", LanMonitor::currentSystem, s_next );
        int want = lan->systems.GetData ( s_next )->screenIndex;
        RemoteInterfaceScreen *ui = game->GetInterface ()->GetRemoteInterface ()->GetInterfaceScreen ();
        FAILIF ( !ui || ui->GetComputerScreen () != lan->GetComputerScreen ( want ), "the system's screen %d is not shown: %s", want, W ( con ).c_str () );
        FAILIF ( Res ( con ).GetInt ( "current", -1 ) != s_next, "lan.connect reports current %d", Res ( con ).GetInt ( "current", -1 ) );
        FAILIF ( Code ( Run ( "lan.connect" ) ) != "already_there", "lan.connect again not refused" );
        RiJson back = Run ( "lan.back" );
        FAILIF ( !back.GetBool ( "ok", false ) || LanMonitor::connection.Size () != 1 || LanMonitor::currentSelected != s_router, "lan.back: %s", W ( back ).c_str () );
        Sys ( "lan.select", s_next );
        FAILIF ( LanMonitor::connection.Size () != 2, "lan.select did not extend the connection again" );
        RiJson reset = Run ( "lan.reset" );
        FAILIF ( !reset.GetBool ( "ok", false ) || LanMonitor::currentSystem != s_router || LanMonitor::connection.Size () != 1, "lan.reset: %s", W ( reset ).c_str () );
        RiJson scan = Run ( "lan.tool", RiJson::Object ().Set ( "title", RiJson::Str ( "LAN_Scan" ) ) );
        FAILIF ( !scan.GetBool ( "ok", false ), "lan.tool LAN_Scan: %s", W ( scan ).c_str () );
        FAILIF ( !SvbGetTaskWrapper ( Res ( scan ).GetInt ( "pid", -1 ) ), "LAN_Scan is not running" );
        RiSmokeLog ( "cmdlan: %s: probed the router, moved to system %d and back, reset, scan running", lan->name.c_str (), s_next );
        Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "lan.state" ) ) != "not_connected", "lan.state after disconnecting not refused" );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdlan", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
