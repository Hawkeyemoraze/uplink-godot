// ReImagined: smoke mode "cmdsecurity" for the security and gateway screen commands (cmd_security.cpp,
// docs/reimagined/COMMANDS.md). Forced, not luck: the screens are opened directly (admin level, trace off).
//   1. Uplink Internal Services System, security screen: security.view matches the computer's systems;
//      security.toggle switches the firewall on and off (the system records it); a running proxy blocks a change.
//   2. Same computer, gateway exchange: changegateway.list matches the gateway models; an unaffordable model is
//      no_money; Upgrade then Cancel orders nothing; Upgrade then Proceed schedules the exchange (the scheduler's
//      ChangeGatewayEvent for that model) and sends the "Gateway Upgrade" mail.
//   3. Uplink Public Access Server, local gateway map (the "gatewaymap" cheat opens it): nearestgateway.list
//      offers every city; nearestgateway.select moves the gateway there (gateway.location) and goes on.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/scheduler/changegatewayevent.h"

#include "reimagined/cheats/cheats.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }

void Open ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
}

int ScreenOfType ( Computer *c, int type )
{
    for ( int i = 0; i < c->screens.Size (); ++i ) {
        GenericScreen *g = dynamic_cast<GenericScreen *> ( c->GetComputerScreen ( i ) );
        if ( g && g->SCREEN_TYPE == type ) return i;
    }
    return -1;
}

bool ConnectTo ( Player *p, Computer *c, std::string &why )
{
    if ( p->IsConnected () ) Run ( "connection.disconnect" );
    p->GiveLink ( c->ip );
    RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( c->ip.str () ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
    if ( !r.GetBool ( "ok", false ) ) { why = W ( r ); return false; }
    return true;
}

int SystemOfType ( Computer *c, int type )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i )
        if ( c->security.GetSystem ( i ) && c->security.GetSystem ( i )->TYPE == type ) return i;
    return -1;
}

ChangeGatewayEvent *Pending ()
{
    LList<UplinkEvent *> &ev = game->GetWorld ()->scheduler.events;
    for ( int i = 0; i < ev.Size (); ++i )
        if ( ChangeGatewayEvent *e = dynamic_cast<ChangeGatewayEvent *> ( ev.GetData ( i ) ) ) return e;
    return NULL;
}

bool HasMail ( Player *p, const char *subject )
{
    for ( int i = 0; i < p->messages.Size (); ++i ) {
        Message *m = p->messages.ValidIndex ( i ) ? p->messages.GetData ( i ) : NULL;
        if ( m && m->GetSubject () && strcmp ( m->GetSubject (), subject ) == 0 ) return true;
    }
    return false;
}

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    Computer *uis = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
    FAILIF ( !uis, "no %s", NAME_UPLINKINTERNALSERVICES );
    RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
    std::string why;

    if ( stage == 0 ) {                                         // the security screen
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "security.view" ) ) != "not_connected", "security.view while idle: %s", W ( Run ( "security.view" ) ).c_str () );
        FAILIF ( !ConnectTo ( p, uis, why ), "connect: %s", why.c_str () );
        FAILIF ( Code ( Run ( "security.view" ) ) != "wrong_screen", "security.view on the login screen not refused" );
        Open ( uis );
        int scr = ScreenOfType ( uis, SCREEN_SECURITYSCREEN );
        FAILIF ( scr < 0, "no security screen" );
        ri->security_level = 1;
        ri->RunScreen ( scr, uis );
        RiJson v = Run ( "security.view" );
        const RiJson *sys = Res ( v ).Get ( "systems" );
        FAILIF ( !sys || (int) sys->items.size () != uis->security.NumSystems (), "security.view systems: %s", W ( v ).c_str () );
        int fw = SystemOfType ( uis, SECURITY_TYPE_FIREWALL ), px = SystemOfType ( uis, SECURITY_TYPE_PROXY );
        FAILIF ( fw < 0 || px < 0, "the computer has no firewall / proxy" );
        FAILIF ( sys->items [fw].GetString ( "type", "" ) != "firewall" || sys->items [fw].GetBool ( "enabled", true ), "firewall row: %s", W ( v ).c_str () );
        FAILIF ( Code ( Run ( "security.toggle", RiJson::Object ().Set ( "index", RiJson::Num ( 99 ) ) ) ) != "no_system", "a bad index not refused" );
        RiJson on = Run ( "security.toggle", RiJson::Object ().Set ( "index", RiJson::Num ( fw ) ) );
        FAILIF ( !Res ( on ).GetBool ( "changed", false ) || !uis->security.GetSystem ( fw )->enabled, "toggle on: %s", W ( on ).c_str () );
        RiJson same = Run ( "security.toggle", RiJson::Object ().Set ( "index", RiJson::Num ( fw ) ).Set ( "enabled", RiJson::Bool ( true ) ) );
        FAILIF ( !same.GetBool ( "ok", false ) || Res ( same ).GetBool ( "changed", true ) || !uis->security.GetSystem ( fw )->enabled, "enabled:true when on: %s", W ( same ).c_str () );
        RiJson off = Run ( "security.toggle", RiJson::Object ().Set ( "index", RiJson::Num ( fw ) ).Set ( "enabled", RiJson::Bool ( false ) ) );
        FAILIF ( !Res ( off ).GetBool ( "changed", false ) || uis->security.GetSystem ( fw )->enabled, "toggle off: %s", W ( off ).c_str () );
        // the proxy, once running, refuses every change (itself included)
        RiJson pon = Run ( "security.toggle", RiJson::Object ().Set ( "index", RiJson::Num ( px ) ) );
        FAILIF ( !uis->security.GetSystem ( px )->enabled || !Res ( pon ).GetBool ( "proxy_running", false ), "proxy on: %s", W ( pon ).c_str () );
        RiJson b = Run ( "security.toggle", RiJson::Object ().Set ( "index", RiJson::Num ( fw ) ) );
        FAILIF ( Code ( b ) != "blocked" || uis->security.GetSystem ( fw )->enabled, "toggle with the proxy running: %s", W ( b ).c_str () );
        FAILIF ( Code ( Run ( "changegateway.list" ) ) != "wrong_screen", "changegateway.list on the security screen not refused" );
        Open ( uis );
        RiSmokeLog ( "cmdsecurity: security screen: %d systems, firewall toggled, proxy blocks", uis->security.NumSystems () );
        return 300;
    }

    if ( stage == 1 ) {                                         // the gateway exchange
        int scr = ScreenOfType ( uis, SCREEN_CHANGEGATEWAY );
        FAILIF ( scr < 0, "no gateway exchange screen" );
        FAILIF ( Pending (), "an exchange is already scheduled" );
        ri->RunScreen ( scr, uis );
        RiJson l = Run ( "changegateway.list" );
        const RiJson *gws = Res ( l ).Get ( "gateways" );
        FAILIF ( !gws || (int) gws->items.size () != game->GetWorld ()->gatewaydefs.Size (), "changegateway.list: %s", W ( l ).c_str () );
        int cur = -1, cheapest = -1, dearest = -1;
        for ( size_t i = 0; i < gws->items.size (); ++i ) {
            const RiJson &g = gws->items [i];
            int idx = g.GetInt ( "index", -1 ), price = g.GetInt ( "price", 0 );
            if ( g.GetBool ( "current", false ) ) { cur = idx; continue; }
            if ( cheapest < 0 || price < gws->items [cheapest].GetInt ( "price", 0 ) ) cheapest = (int) i;
            if ( dearest < 0 || price > gws->items [dearest].GetInt ( "price", 0 ) ) dearest = (int) i;
        }
        FAILIF ( cur < 0 || Res ( l ).GetString ( "current", "" ) != p->gateway.curgatewaydef->name.str (), "no current gateway: %s", W ( l ).c_str () );
        FAILIF ( Res ( l ).GetInt ( "selected", -1 ) != cur, "the screen does not show your gateway first: %s", W ( l ).c_str () );
        FAILIF ( cheapest < 0, "only one gateway model" );
        FAILIF ( Code ( Run ( "changegateway.select", RiJson::Object ().Set ( "index", RiJson::Num ( 9999 ) ) ) ) != "no_gateway", "a bad index not refused" );
        FAILIF ( Code ( Run ( "changegateway.confirm", RiJson::Object ().Set ( "proceed", RiJson::Bool ( true ) ) ) ) != "not_confirming", "confirm before Upgrade not refused" );
        int dIdx = gws->items [dearest].GetInt ( "index", -1 ), cIdx = gws->items [cheapest].GetInt ( "index", -1 );
        if ( gws->items [dearest].GetInt ( "price", 0 ) > p->GetBalance () ) {
            RiJson s = Run ( "changegateway.select", RiJson::Object ().Set ( "index", RiJson::Num ( dIdx ) ) );
            FAILIF ( Res ( s ).GetInt ( "selected", -1 ) != dIdx, "select %d: %s", dIdx, W ( s ).c_str () );
            FAILIF ( Code ( Run ( "changegateway.upgrade" ) ) != "no_money", "an unaffordable upgrade not refused" );
        }
        RiJson s = Run ( "changegateway.select", RiJson::Object ().Set ( "index", RiJson::Num ( cIdx ) ) );
        FAILIF ( Res ( s ).GetInt ( "selected", -1 ) != cIdx, "select %d: %s", cIdx, W ( s ).c_str () );
        int price = gws->items [cheapest].GetInt ( "price", 0 );
        if ( p->GetBalance () < price + 1000 ) p->ChangeBalance ( price + 1000 - p->GetBalance (), "RI smoke cmdsecurity" );
        RiJson u = Run ( "changegateway.upgrade" );
        FAILIF ( !Res ( u ).GetBool ( "confirming", false ) || Res ( u ).GetInt ( "price", -1 ) != price, "upgrade: %s", W ( u ).c_str () );
        FAILIF ( Code ( Run ( "changegateway.upgrade" ) ) != "confirming", "a second Upgrade not refused" );
        RiJson c = Run ( "changegateway.confirm", RiJson::Object ().Set ( "proceed", RiJson::Bool ( false ) ) );
        FAILIF ( !c.GetBool ( "ok", false ) || Res ( c ).GetBool ( "confirming", true ) || Res ( c ).GetBool ( "ordered", true ) || Pending (), "cancel: %s", W ( c ).c_str () );
        FAILIF ( !Run ( "changegateway.select", RiJson::Object ().Set ( "index", RiJson::Num ( cIdx ) ) ).GetBool ( "ok", false ), "select after cancel" );
        FAILIF ( !Run ( "changegateway.upgrade" ).GetBool ( "ok", false ), "upgrade again" );
        RiJson go = Run ( "changegateway.confirm", RiJson::Object ().Set ( "proceed", RiJson::Bool ( true ) ) );
        ChangeGatewayEvent *e = Pending ();
        GatewayDef *want = game->GetWorld ()->gatewaydefs.GetData ( cIdx );
        FAILIF ( !Res ( go ).GetBool ( "ordered", false ) || !e || !e->newgatewaydef || !( e->newgatewaydef->name == want->name ),   // the event holds a copy of the model
                 "proceed: %s", W ( Res ( go ).Get ( "pending" ) ? *Res ( go ).Get ( "pending" ) : RiJson::Object () ).c_str () );
        FAILIF ( !HasMail ( p, "Gateway Upgrade" ), "no Gateway Upgrade mail" );
        const RiJson *pend = Res ( go ).Get ( "pending" );
        FAILIF ( !pend || pend->GetString ( "name", "" ) != want->name.str (), "pending: %s", W ( go ).c_str () );
        RiSmokeLog ( "cmdsecurity: exchange to %s ordered (%d credits)", want->name.c_str (), price );
        Run ( "connection.disconnect" );
        return 300;
    }

    if ( stage == 2 ) {                                         // the local gateway map
        Computer *pas = NULL;
        VLocation *vl = game->GetWorld ()->GetVLocation ( IP_UPLINKPUBLICACCESSSERVER );
        pas = vl ? vl->GetComputer () : NULL;
        FAILIF ( !pas, "no Uplink Public Access Server" );
        FAILIF ( !ConnectTo ( p, pas, why ), "connect: %s", why.c_str () );
        FAILIF ( Code ( Run ( "nearestgateway.list" ) ) != "wrong_screen", "nearestgateway.list off the map not refused" );
        std::string said;
        FAILIF ( !RiCheatRunById ( "gatewaymap", said ), "no gatewaymap cheat" );
        RiJson l = Run ( "nearestgateway.list" );
        const RiJson *cities = Res ( l ).Get ( "cities" );
        FAILIF ( !cities || cities->items.size () < 2, "nearestgateway.list (%s): %s", said.c_str (), W ( l ).c_str () );
        FAILIF ( Code ( Run ( "nearestgateway.select" ) ) != "bad_args", "select without a city not refused" );
        FAILIF ( Code ( Run ( "nearestgateway.select", RiJson::Object ().Set ( "city", RiJson::Str ( "Atlantis" ) ) ) ) != "no_city", "an unknown city not refused" );
        // a city that is not where the gateway is now
        const RiJson *pick = NULL;
        for ( size_t i = 0; i < cities->items.size () && !pick; ++i ) if ( !cities->items [i].GetBool ( "current", false ) ) pick = &cities->items [i];
        FAILIF ( !pick, "every city is current" );
        std::string city = pick->GetString ( "city", "" );
        int x = pick->GetInt ( "x", -1 ), y = pick->GetInt ( "y", -1 );
        RiJson sel = Run ( "nearestgateway.select", RiJson::Object ().Set ( "city", RiJson::Str ( city ) ) );
        VLocation *home = p->GetLocalHost ();
        FAILIF ( !sel.GetBool ( "ok", false ) || !home || home->x != x || home->y != y, "select %s: %s", city.c_str (), W ( sel ).c_str () );
        RiJson loc = Run ( "gateway.location" );
        FAILIF ( Res ( loc ).GetString ( "city", "" ) != city, "gateway.location: %s", W ( loc ).c_str () );
        FAILIF ( Res ( sel ).GetInt ( "next_type", -1 ) == SCREEN_NEARESTGATEWAY, "the screen did not go on: %s", W ( sel ).c_str () );
        RiSmokeLog ( "cmdsecurity: gateway moved to %s (%d, %d)", city.c_str (), x, y );
        Run ( "connection.disconnect" );
        return 0;
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdsecurity", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
