// ReImagined: smoke mode "cmdanalyser" for analyser.state / analyser.bypass (cmd_analyser.cpp,
// docs/reimagined/COMMANDS.md). Forced: the HUD_ConnectionAnalysis upgrade, a target computer with
// exactly a level-1 proxy and a level-1 firewall and no trace, and Proxy_Bypass bought from the shop.
// Connects, checks the systems as the analyser shows them, bypasses the proxy through the analyser's
// own button (the panel is closed again afterwards), checks the proxy is bypassed while the firewall
// is not, and the refusals (not_installed, not_connected, no_system, not_owned).

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/securitysystem.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

const char *TARGET = "Global Criminal Database";
int s_phase = 0;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ).substr ( 0, 900 ); }
RiJson Idx ( int i ) { return RiJson::Object ().Set ( "index", RiJson::Num ( i ) ); }

const RiJson *System ( const RiJson &state, const char *type )
{
    const RiJson *res = state.Get ( "result" );
    const RiJson *sys = res ? res->Get ( "systems" ) : NULL;
    for ( size_t i = 0; sys && i < sys->items.size (); ++i )
        if ( sys->items [i].GetString ( "type", "" ) == type ) return &sys->items [i];
    return NULL;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    Computer *c = game->GetWorld ()->GetComputer ( TARGET );
    FAILIF ( !c, "no %s", TARGET );

    if ( s_phase == 0 ) {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        if ( !p->gateway.HasHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS ) ) {
            RiJson ni = Run ( "analyser.state" );
            FAILIF ( !ni.GetBool ( "ok", false ) || ni.Get ( "result" )->GetBool ( "installed", true ), "analyser.state without the upgrade: %s", W ( ni ).c_str () );
            FAILIF ( Code ( Run ( "analyser.bypass", Idx ( 0 ) ) ) != "not_installed", "analyser.bypass without the upgrade not refused" );
            p->gateway.GiveHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS );
        }
        RiJson idle = Run ( "analyser.state" );
        FAILIF ( !idle.GetBool ( "ok", false ) || idle.Get ( "result" )->GetBool ( "connected", true ) || !idle.Get ( "result" )->Get ( "systems" )->items.empty (),
                 "analyser.state while idle: %s", W ( idle ).c_str () );
        FAILIF ( Code ( Run ( "analyser.bypass", Idx ( 0 ) ) ) != "not_connected", "analyser.bypass while idle not refused" );
        FAILIF ( Code ( Run ( "analyser.bypass" ) ) != "bad_args", "analyser.bypass without an index not refused" );

        // the target: a level-1 proxy and a level-1 firewall, no trace
        c->security.RemoveAllSystems ();
        c->security.AddSystem ( SECURITY_TYPE_PROXY, 1 );
        c->security.AddSystem ( SECURITY_TYPE_FIREWALL, 1 );
        c->SetTraceSpeed ( -1 );
        p->GiveLink ( c->ip );

        char why [] = "Smoke test: analyser";
        p->ChangeBalance ( 100000, why );
        RiJson b = Run ( "shop.buy", RiJson::Object ().Set ( "title", RiJson::Str ( "Proxy_Bypass" ) ) );
        FAILIF ( !b.GetBool ( "ok", false ), "shop.buy Proxy_Bypass: %s", W ( b ).c_str () );

        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( c->ip.str () ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );

        RiJson st = Run ( "analyser.state" );
        FAILIF ( !st.GetBool ( "ok", false ) || !st.Get ( "result" )->GetBool ( "connected", false )
                 || st.Get ( "result" )->GetString ( "ip", "" ) != c->ip.str () || st.Get ( "result" )->Get ( "systems" )->items.size () != 2,
                 "analyser.state connected: %s", W ( st ).c_str () );
        const RiJson *proxy = System ( st, "proxy" ), *fw = System ( st, "firewall" );
        FAILIF ( !proxy || !fw, "no proxy / firewall: %s", W ( st ).c_str () );
        FAILIF ( !proxy->GetBool ( "secure", false ) || proxy->GetBool ( "bypassed", true ) || proxy->GetString ( "bypasser", "" ) != "Proxy_Bypass"
                 || proxy->GetInt ( "bypasser_version", 0 ) < 1, "proxy before: %s", W ( st ).c_str () );
        FAILIF ( fw->GetString ( "bypasser", "" ) != "Firewall_Bypass" || fw->GetInt ( "bypasser_version", -1 ) != 0, "firewall before: %s", W ( st ).c_str () );
        int pi = proxy->GetInt ( "index", -1 ), fi = fw->GetInt ( "index", -1 );

        FAILIF ( Code ( Run ( "analyser.bypass", Idx ( 7 ) ) ) != "no_system", "analyser.bypass 7 not refused" );
        FAILIF ( Code ( Run ( "analyser.bypass", Idx ( fi ) ) ) != "not_owned", "analyser.bypass of the firewall without Firewall_Bypass not refused" );

        int before = game->GetInterface ()->GetLocalInterface ()->InScreen ();
        RiJson by = Run ( "analyser.bypass", Idx ( pi ) );
        FAILIF ( !by.GetBool ( "ok", false ) || !by.Get ( "result" )->GetBool ( "bypassed", false ) || by.Get ( "result" )->GetInt ( "pid", -1 ) < 0,
                 "analyser.bypass proxy: %s", W ( by ).c_str () );
        FAILIF ( game->GetInterface ()->GetLocalInterface ()->InScreen () != before, "the analyser panel was left open" );
        FAILIF ( !c->security.GetSystem ( pi ) || !c->security.GetSystem ( pi )->bypassed, "the proxy is not bypassed in the world" );
        FAILIF ( !c->security.GetSystem ( fi ) || c->security.GetSystem ( fi )->bypassed, "the firewall got bypassed too" );
        s_phase = 1;
        return 1000;
    }
    // a second later the bypass still holds and the analyser shows it
    RiJson st = Run ( "analyser.state" );
    const RiJson *proxy = System ( st, "proxy" ), *fw = System ( st, "firewall" );
    FAILIF ( !proxy || !proxy->GetBool ( "bypassed", false ) || proxy->GetBool ( "secure", true ), "proxy after: %s", W ( st ).c_str () );
    FAILIF ( !fw || !fw->GetBool ( "secure", false ), "firewall after: %s", W ( st ).c_str () );
    FAILIF ( st.Get ( "result" )->GetBool ( "screen_open", true ), "the analyser panel is open: %s", W ( st ).c_str () );
    Run ( "connection.disconnect" );
    RiSmokeLog ( "cmdanalyser: bypassed the proxy on %s through the analyser", TARGET );
    return 0;
}

const RiSmokeMode kMode = { "cmdanalyser", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
