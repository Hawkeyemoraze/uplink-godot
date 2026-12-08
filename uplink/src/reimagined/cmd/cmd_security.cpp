// ReImagined: the security systems screen and the Uplink gateway screens as commands (docs/reimagined/COMMANDS.md).
//   security.view           the security screen shown: each system (proxy, firewall, encryption, monitor), its level, on / bypassed
//   security.toggle         press a system's status button (enable / disable), as clicking it does
//   nearestgateway.list     the local-gateway picker (Uplink registration): the cities it offers, which is yours
//   nearestgateway.select   click a city: your gateway moves there and the screen goes on
//   gateway.location        where your gateway is on the map (any time): x, y, the city there, the nearest city
//   changegateway.list      the gateway exchange screen: every model, its price after part exchange, the one shown, a
//                           pending exchange
//   changegateway.select    show one model (a row click)
//   changegateway.upgrade   press Upgrade: the screen asks to confirm
//   changegateway.confirm   press Proceed (pay, the new gateway is ready in about a day) or Cancel
// Smoke mode "cmdsecurity".
//
// Every action presses the screen's own button (or calls what that button calls), so a command and a click
// do the same thing: the proxy check, the trace a running monitor starts, the payment, the scheduled exchange
// and its mail.

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <string>

#include "eclipse.h"

#include "app/opengl_interface.h"
#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/changegatewayscreen_interface.h"
#include "interface/remoteinterface/nearestgatewayscreen_interface.h"
#include "interface/remoteinterface/securityscreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/scheduler/changegatewayevent.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/location/locbonus.h"

#include "mmgr.h"

namespace {

bool SameText ( const char *a, const char *b )      // case-blind
{
    for ( ; *a && *b; ++a, ++b ) if ( tolower ( (unsigned char) *a ) != tolower ( (unsigned char) *b ) ) return false;
    return *a == *b;
}

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

// The screen keeps the model it shows protected; read it, never write it.
struct ChangePeek : ChangeGatewayScreenInterface
{
    static int Selected ( ChangeGatewayScreenInterface *s ) { return s->*( &ChangePeek::currentselect ); }
    static int Offset ()                                     { return baseOffset; }
};

// The remote screen shown, its computer, checked to be of 'type'.
struct Shown
{
    RemoteInterfaceScreen *ui;
    Computer *comp;
};

bool Locate ( int type, const char *what, Shown &s, RiCmdReply &reply )
{
    s.ui = NULL; s.comp = NULL;
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    s.ui = Remote () ? Remote ()->GetInterfaceScreen () : NULL;
    if ( !s.ui || !s.ui->IsVisible () ) return reply.Fail ( "not_ready", "no remote screen is shown" );
    if ( s.ui->ScreenID () != type ) return reply.Fail ( "wrong_screen", std::string ( "open " ) + what + " first" );
    ComputerScreen *cs = s.ui->GetComputerScreen ();
    s.comp = cs ? cs->GetComputer () : NULL;
    if ( !s.comp ) return reply.Fail ( "not_ready", "the screen has no computer" );
    return true;
}

std::string Caption ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    return b && b->caption ? b->caption : "";
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

// Reads and closes the message box a screen's handler showed (as clicking it away does).
void TakeMessage ( std::string &title, std::string &text )
{
    title.clear (); text.clear ();
    if ( !isvisible_msgbox () ) return;
    title = Caption ( "msgbox_title" );
    text = Caption ( "msgbox_text" );
    remove_msgbox ();
}

// ---- security.view / security.toggle ----

const char *TypeName ( int type )
{
    switch ( type ) {
        case SECURITY_TYPE_PROXY:      return "proxy";
        case SECURITY_TYPE_FIREWALL:   return "firewall";
        case SECURITY_TYPE_ENCRYPTION: return "encryption";
        case SECURITY_TYPE_MONITOR:    return "monitor";
    }
    return "none";
}

void SecurityView ( Computer *comp, RiJson &out )
{
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < comp->security.NumSystems (); ++i ) {
        SecuritySystem *ss = comp->security.GetSystem ( i );
        if ( !ss ) continue;
        char status [64];
        snprintf ( status, sizeof ( status ), "securityscreen_systemstatus %d", i );
        list.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "name", RiJson::Str ( ss->GetName () ? ss->GetName () : "" ) )
                        .Set ( "type", RiJson::Str ( TypeName ( ss->TYPE ) ) ).Set ( "level", RiJson::Num ( ss->level ) )
                        .Set ( "enabled", RiJson::Bool ( ss->enabled ) ).Set ( "bypassed", RiJson::Bool ( ss->bypassed ) )
                        .Set ( "running", RiJson::Bool ( ss->enabled && !ss->bypassed ) )
                        .Set ( "button", RiJson::Bool ( EclGetButton ( status ) != NULL ) ) );
    }
    out.Set ( "computer", RiJson::Str ( comp->name.str () ) ).Set ( "systems", list )
       .Set ( "proxy_running", RiJson::Bool ( comp->security.IsRunning_Proxy () ) )           // the screen refuses every change
       .Set ( "monitor_running", RiJson::Bool ( comp->security.IsRunning_Monitor () ) );      // a change starts a trace
}

bool Cmd_SecurityView ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_SECURITYSCREEN, "a security screen", s, reply ) ) return false;
    SecurityView ( s.comp, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "security.view", Cmd_SecurityView, "", RI_CMD_NEEDS_GAME,
                      "The security screen shown: computer, systems [{index, name, type, level, enabled, bypassed, running}], proxy_running, monitor_running" );

bool Cmd_SecurityToggle ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_SECURITYSCREEN, "a security screen", s, reply ) ) return false;
    int index = args.GetInt ( "index", -1 );
    SecuritySystem *ss = index >= 0 && index < s.comp->security.NumSystems () ? s.comp->security.GetSystem ( index ) : NULL;
    if ( !ss ) return reply.Fail ( "no_system", "no security system with that index (see security.view)" );
    char status [64];
    snprintf ( status, sizeof ( status ), "securityscreen_systemstatus %d", index );
    if ( !EclGetButton ( status ) ) return reply.Fail ( "not_ready", "the screen has no button for that system" );
    bool before = ss->enabled;
    if ( args.Has ( "enabled" ) && args.GetBool ( "enabled", before ) == before ) {        // already so: nothing to press
        SecurityView ( s.comp, reply.result );
        reply.result.Set ( "changed", RiJson::Bool ( false ) );
        return true;
    }
    Player *p = game->GetWorld ()->GetPlayer ();
    bool tracing = p->GetConnection ()->TraceInProgress ();
    Click ( status );                                           // StatusClick: proxy check, the change, the monitor's trace
    std::string title, text;
    TakeMessage ( title, text );
    // a running proxy answers with an "Error" box (its text types in over time: go by the title too)
    if ( title == "Error" || text.find ( "Denied" ) != std::string::npos )
        return reply.Fail ( "blocked", text.empty () ? "Denied access by Proxy" : text );
    SecuritySystem *now = s.comp->security.GetSystem ( index );
    SecurityView ( s.comp, reply.result );
    reply.result.Set ( "changed", RiJson::Bool ( now && now->enabled != before ) )
                .Set ( "trace_started", RiJson::Bool ( !tracing && p->GetConnection ()->TraceInProgress () ) );
    return true;
}
RI_REGISTER_COMMAND ( "security.toggle", Cmd_SecurityToggle, "index:int,enabled:bool?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press a security system's status button on the security screen (enabled = only if it is not so already) -> as security.view, changed, trace_started" );

// ---- the local-gateway picker ----

int NumCities ()
{
    return game->GetWorldMapType () == Game::defconworldmap ? NUM_PHYSICALGATEWAYLOCATIONS_DEFCON : NUM_PHYSICALGATEWAYLOCATIONS;
}

const PhysicalGatewayLocation *City ( int i )
{
    if ( i < 0 || i >= NumCities () ) return NULL;
    return game->GetWorldMapType () == Game::defconworldmap ? &( PHYSICALGATEWAYLOCATIONS_DEFCON [i] ) : &( PHYSICALGATEWAYLOCATIONS [i] );
}

// Your gateway's place on the map: x, y, the city exactly there ("" none), the nearest city.
void LocationInto ( RiJson &out )
{
    VLocation *vl = game->GetWorld ()->GetPlayer ()->GetLocalHost ();
    int x = vl ? vl->x : 0, y = vl ? vl->y : 0;
    std::string exact, nearest;
    double best = 1e18;
    for ( int i = 0; i < NumCities (); ++i ) {
        const PhysicalGatewayLocation *c = City ( i );
        if ( !c || !c->city ) continue;
        double d = (double) ( c->x - x ) * ( c->x - x ) + (double) ( c->y - y ) * ( c->y - y );
        if ( c->x == x && c->y == y && exact.empty () ) exact = c->city;
        if ( d < best ) { best = d; nearest = c->city; }
    }
    out.Set ( "x", RiJson::Num ( x ) ).Set ( "y", RiJson::Num ( y ) ).Set ( "city", RiJson::Str ( exact ) ).Set ( "nearest", RiJson::Str ( nearest ) );
}

bool Cmd_GatewayLocation ( const RiJson &, RiCmdReply &reply )
{
    LocationInto ( reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "gateway.location", Cmd_GatewayLocation, "", RI_CMD_NEEDS_GAME,
                      "Where your gateway is on the map: x, y, city (the gateway city exactly there, or empty), nearest (city)" );

bool Cmd_NearestList ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_NEARESTGATEWAY, "the local gateway selection screen", s, reply ) ) return false;
    VLocation *vl = game->GetWorld ()->GetPlayer ()->GetLocalHost ();
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < NumCities (); ++i ) {
        const PhysicalGatewayLocation *c = City ( i );
        char bname [64];
        snprintf ( bname, sizeof ( bname ), "nearestgateway_location %d", i );
        if ( !c || !EclGetButton ( bname ) ) continue;            // what the map offers
        list.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "city", RiJson::Str ( c->city ? c->city : "" ) )
                        .Set ( "country", RiJson::Str ( c->country ? c->country : "" ) ).Set ( "x", RiJson::Num ( c->x ) ).Set ( "y", RiJson::Num ( c->y ) )
                        .Set ( "current", RiJson::Bool ( vl && vl->x == c->x && vl->y == c->y ) )
                        .Set ( "bonus", RiJson::Str ( c->city ? RiLocBonusText ( c->city ) : std::string () ) ) );
    }
    RiJson where = RiJson::Object ();
    LocationInto ( where );
    reply.result.Set ( "computer", RiJson::Str ( s.comp->name.str () ) ).Set ( "cities", list ).Set ( "location", where );
    return true;
}
RI_REGISTER_COMMAND ( "nearestgateway.list", Cmd_NearestList, "", RI_CMD_NEEDS_GAME,
                      "The local gateway selection screen: cities [{index, city, country, x, y, current, bonus}], location (as gateway.location)" );

bool Cmd_NearestSelect ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_NEARESTGATEWAY, "the local gateway selection screen", s, reply ) ) return false;
    int index = args.GetInt ( "index", -1 );
    std::string want = args.GetString ( "city", "" );
    if ( index < 0 && want.empty () ) return reply.Fail ( "bad_args", "give index or city (see nearestgateway.list)" );
    if ( index < 0 )
        for ( int i = 0; i < NumCities () && index < 0; ++i ) {
            const PhysicalGatewayLocation *c = City ( i );
            if ( c && c->city && SameText ( c->city, want.c_str () ) ) index = i;
        }
    const PhysicalGatewayLocation *c = City ( index );
    char bname [64];
    snprintf ( bname, sizeof ( bname ), "nearestgateway_location %d", index );
    if ( !c || !EclGetButton ( bname ) ) return reply.Fail ( "no_city", "the map has no such city (see nearestgateway.list)" );
    std::string city = c->city ? c->city : "";
    Click ( bname );                                            // ClickLocation: your gateway moves, the next page opens
    RiJson where = RiJson::Object ();
    LocationInto ( where );
    RemoteInterfaceScreen *after = Remote () ? Remote ()->GetInterfaceScreen () : NULL;
    reply.result.Set ( "selected", RiJson::Str ( city ) ).Set ( "location", where )
                .Set ( "next_type", RiJson::Num ( after ? after->ScreenID () : -1 ) );
    return true;
}
RI_REGISTER_COMMAND ( "nearestgateway.select", Cmd_NearestSelect, "index:int?,city:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Click a city on the local gateway selection screen: your gateway moves there and the screen goes on -> selected, location, next_type" );

// ---- the gateway exchange ----

ChangeGatewayScreenInterface *Exchange ( const Shown &s ) { return (ChangeGatewayScreenInterface *) s.ui; }

// The Proceed / Cancel page replaces the list (no stats boxes then).
bool Confirming () { return EclGetButton ( (char *) "changegateway_buy" ) && !EclGetButton ( (char *) "changegateway_stats1" ); }

ChangeGatewayEvent *PendingExchange ()
{
    LList<UplinkEvent *> &ev = game->GetWorld ()->scheduler.events;
    for ( int i = 0; i < ev.Size (); ++i )
        if ( ChangeGatewayEvent *e = dynamic_cast<ChangeGatewayEvent *> ( ev.GetData ( i ) ) ) return e;
    return NULL;
}

void ExchangeView ( const Shown &s, RiJson &out )
{
    ChangeGatewayScreenInterface *x = Exchange ( s );
    Player *p = game->GetWorld ()->GetPlayer ();
    GatewayDef *cur = p->gateway.curgatewaydef;
    DArray<GatewayDef *> &defs = game->GetWorld ()->gatewaydefs;
    int balance = p->GetBalance ();
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < defs.Size (); ++i ) {
        GatewayDef *gd = defs.ValidIndex ( i ) ? defs.GetData ( i ) : NULL;
        if ( !gd ) continue;
        int price = x->GetGatewayPrice ( i );
        list.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "name", RiJson::Str ( gd->name.str () ) )
                        .Set ( "cost", RiJson::Num ( gd->cost ) ).Set ( "price", RiJson::Num ( price ) )
                        .Set ( "affordable", RiJson::Bool ( balance >= price ) )
                        .Set ( "current", RiJson::Bool ( cur && cur->name.str () == gd->name.str () ) )
                        .Set ( "maxcpus", RiJson::Num ( gd->maxcpus ) ).Set ( "maxmemory", RiJson::Num ( gd->maxmemory * 8 ) )   // Gq, as the screen shows it
                        .Set ( "maxsecurity", RiJson::Num ( gd->maxsecurity ) ).Set ( "bandwidth", RiJson::Num ( gd->bandwidth ) )
                        .Set ( "description", RiJson::Str ( gd->description.str () ) ) );
    }
    int sel = ChangePeek::Selected ( x );
    out.Set ( "computer", RiJson::Str ( s.comp->name.str () ) ).Set ( "gateways", list ).Set ( "selected", RiJson::Num ( sel ) )
       .Set ( "current", RiJson::Str ( cur ? cur->name.str () : "" ) ).Set ( "balance", RiJson::Num ( balance ) )
       .Set ( "confirming", RiJson::Bool ( Confirming () ) );
    if ( defs.ValidIndex ( sel ) && defs.GetData ( sel ) ) out.Set ( "price", RiJson::Num ( x->GetGatewayPrice ( sel ) ) );
    ChangeGatewayEvent *pe = PendingExchange ();
    if ( pe && pe->newgatewaydef )
        out.Set ( "pending", RiJson::Object ().Set ( "name", RiJson::Str ( pe->newgatewaydef->name.str () ) )
                                              .Set ( "date", RiJson::Str ( pe->rundate.GetLongString () ) ) );
}

bool Cmd_ExchangeList ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_CHANGEGATEWAY, "the gateway exchange screen", s, reply ) ) return false;
    ExchangeView ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "changegateway.list", Cmd_ExchangeList, "", RI_CMD_NEEDS_GAME,
                      "The gateway exchange screen: gateways [{index, name, cost, price, affordable, current, maxcpus, maxmemory, maxsecurity, bandwidth, description}], selected, price, current, balance, confirming, pending {name, date}" );

bool Cmd_ExchangeSelect ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_CHANGEGATEWAY, "the gateway exchange screen", s, reply ) ) return false;
    if ( Confirming () ) return reply.Fail ( "confirming", "the screen is asking to confirm (changegateway.confirm)" );
    int index = args.GetInt ( "index", -1 );
    DArray<GatewayDef *> &defs = game->GetWorld ()->gatewaydefs;
    if ( !defs.ValidIndex ( index ) || !defs.GetData ( index ) ) return reply.Fail ( "no_gateway", "no gateway with that index (see changegateway.list)" );
    char bname [64];
    snprintf ( bname, sizeof ( bname ), "changegateway_title %d", index - ChangePeek::Offset () );
    if ( index - ChangePeek::Offset () < 0 || !Click ( bname ) )   // its row, when the list shows it
        Exchange ( s )->ShowGateway ( index );                      // otherwise what the row's click calls
    ExchangeView ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "changegateway.select", Cmd_ExchangeSelect, "index:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Show a gateway on the exchange screen (a row click) -> as changegateway.list" );

bool Cmd_ExchangeUpgrade ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_CHANGEGATEWAY, "the gateway exchange screen", s, reply ) ) return false;
    if ( Confirming () ) return reply.Fail ( "confirming", "the screen is already asking to confirm (changegateway.confirm)" );
    ChangeGatewayScreenInterface *x = Exchange ( s );
    int sel = ChangePeek::Selected ( x );
    DArray<GatewayDef *> &defs = game->GetWorld ()->gatewaydefs;
    if ( !defs.ValidIndex ( sel ) || !defs.GetData ( sel ) ) return reply.Fail ( "no_gateway", "no gateway is shown" );
    if ( game->GetWorld ()->GetPlayer ()->GetBalance () < x->GetGatewayPrice ( sel ) )   // the screen's Upgrade does nothing then
        return reply.Fail ( "no_money", "you cannot afford this exchange" );
    Click ( "changegateway_buy" );                              // BuyClick: the Proceed / Cancel page
    if ( !Confirming () ) return reply.Fail ( "refused", "the screen did not ask to confirm" );
    ExchangeView ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "changegateway.upgrade", Cmd_ExchangeUpgrade, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press Upgrade on the exchange screen for the gateway shown; it asks to confirm -> as changegateway.list (confirming true, price)" );

bool Cmd_ExchangeConfirm ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( SCREEN_CHANGEGATEWAY, "the gateway exchange screen", s, reply ) ) return false;
    if ( !Confirming () ) return reply.Fail ( "not_confirming", "press Upgrade first (changegateway.upgrade)" );
    bool proceed = args.GetBool ( "proceed", false );
    ChangeGatewayEvent *before = PendingExchange ();
    Click ( proceed ? "changegateway_buy" : "changegateway_close" );   // BuyConfirmClick (pay, schedule, mail) / BuyCancelClick
    ExchangeView ( s, reply.result );
    ChangeGatewayEvent *after = PendingExchange ();
    reply.result.Set ( "ordered", RiJson::Bool ( proceed && after != NULL && ( after != before || before == NULL ) ) );
    return true;
}
RI_REGISTER_COMMAND ( "changegateway.confirm", Cmd_ExchangeConfirm, "proceed:bool", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "On the exchange screen's confirm page: proceed true = Proceed (pay; the new gateway is ready in about a day), false = Cancel -> as changegateway.list, ordered" );

}   // namespace
