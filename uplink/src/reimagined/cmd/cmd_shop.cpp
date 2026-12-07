// ReImagined: shop commands for the sim/UI command layer (docs/reimagined/COMMANDS.md).
//   shop.software.list                      what Uplink sells, versions, cost, owned
//   shop.software.buy  {title, version?}    buy a program or HUD upgrade (event shop.bought)
//   shop.hardware.list {type?}              gateway parts, whether each fits, pending installs
//   shop.hardware.buy  {title}              pay and book the engineer (event shop.bought)
// The rules live in reimagined/shop/shop.cpp, shared with the text bot's shop/buy.
// Smoke mode "shopcmds".

#include <stdio.h>
#include <string>

#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "game/data/data.h"
#include "world/computer/gateway.h"
#include "world/computer/databank.h"

#include "reimagined/bot/bot.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/shop/shop.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

RiJson ResultJson ( const char *kind, const RiShopResult &r )
{
    return RiJson::Object ().Set ( "kind", RiJson::Str ( kind ) ).Set ( "title", RiJson::Str ( r.title ) )
        .Set ( "version", RiJson::Num ( r.version ) ).Set ( "type", RiJson::Num ( r.swhwType ) )
        .Set ( "cost", RiJson::Num ( r.cost ) ).Set ( "balance", RiJson::Num ( r.balance ) )
        .Set ( "message", RiJson::Str ( r.message ) );
}

bool Cmd_SoftwareList ( const RiJson &, RiCmdReply &reply )
{
    reply.result = RiShopSoftwareList ();
    return true;
}

bool Cmd_SoftwareBuy ( const RiJson &args, RiCmdReply &reply )
{
    RiShopResult r = RiShopBuySoftware ( args.GetString ( "title", "" ), args.GetInt ( "version", 1 ) );
    if ( !r.ok ) return reply.Fail ( r.code.c_str (), r.message );
    reply.result = ResultJson ( "software", r );
    RiEventEmit ( "shop.bought", reply.result );
    return true;
}

bool Cmd_HardwareList ( const RiJson &args, RiCmdReply &reply )
{
    reply.result = RiShopHardwareList ( args.GetInt ( "type", -1 ) );
    return true;
}

bool Cmd_HardwareBuy ( const RiJson &args, RiCmdReply &reply )
{
    RiShopResult r = RiShopBuyHardware ( args.GetString ( "title", "" ) );
    if ( !r.ok ) return reply.Fail ( r.code.c_str (), r.message );
    reply.result = ResultJson ( "hardware", r );
    RiEventEmit ( "shop.bought", reply.result );
    return true;
}

RI_REGISTER_COMMAND ( "shop.software.list", Cmd_SoftwareList, "", RI_CMD_NEEDS_GAME, "Uplink software for sale: versions, cost, size, owned" );
RI_REGISTER_COMMAND ( "shop.software.buy", Cmd_SoftwareBuy, "title:string,version:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION, "Buy a program or HUD upgrade (version: 1-based, default 1)" );
RI_REGISTER_COMMAND ( "shop.hardware.list", Cmd_HardwareList, "type:int?", RI_CMD_NEEDS_GAME, "Gateway hardware for sale, whether each part fits, pending installs" );
RI_REGISTER_COMMAND ( "shop.hardware.buy", Cmd_HardwareBuy, "title:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION, "Buy a gateway part; the engineer installs it later" );

// ---- smoke mode "shopcmds" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

const RiJson *FindItem ( const RiJson &list, const char *title )
{
    const RiJson *items = list.Get ( "items" );
    for ( size_t i = 0; items && i < items->items.size (); ++i )
        if ( items->items [i].GetString ( "title", "" ) == title ) return &items->items [i];
    return NULL;
}

bool HasBought ( const RiJson &events, const char *title, int cost )
{
    const RiJson *list = events.Get ( "events" );
    for ( size_t i = 0; list && i < list->items.size (); ++i ) {
        const RiJson &e = list->items [i];
        const RiJson *d = e.Get ( "data" );
        if ( e.GetString ( "type", "" ) == "shop.bought" && d && d->GetString ( "title", "" ) == title && d->GetInt ( "cost", -1 ) == cost ) return true;
    }
    return false;
}

long long s_cursor = 0;

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = game && game->IsRunning () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    if ( stage != 0 ) return 0;
    s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;

    // Software: list, refuse without money, buy with money, owned afterwards.
    RiJson sw = RiCmdRun ( "shop.software.list", RiJson::Object () );
    FAILIF ( !sw.GetBool ( "ok", false ), "software.list: %s", RiJsonWrite ( sw ).c_str () );
    const RiJson *list = sw.Get ( "result" );
    const char *title = "Password_Breaker";
    const RiJson *item = FindItem ( *list, title );
    FAILIF ( !item, "no %s in software.list: %s", title, RiJsonWrite ( sw ).c_str () );
    const RiJson *versions = item->Get ( "versions" );
    FAILIF ( !versions || versions->items.empty (), "no versions: %s", RiJsonWrite ( *item ).c_str () );
    int cost = versions->items [0].GetInt ( "cost", -1 );
    FAILIF ( cost <= 0, "bad cost: %s", RiJsonWrite ( *item ).c_str () );

    // remove the starting copy so the purchase is a real one
    if ( Data *d = p->gateway.databank.GetData ( (char *) title ) ) {
        for ( int i = 0; i < p->gateway.databank.GetSize (); ++i )
            if ( p->gateway.databank.GetData ( i ) == d ) { p->gateway.databank.RemoveData ( i ); break; }
    }
    char why [] = "Smoke test: shop";
    p->ChangeBalance ( -p->GetBalance (), why );
    RiJson args = RiJson::Object ().Set ( "title", RiJson::Str ( title ) );
    RiJson poor = RiCmdRun ( "shop.software.buy", args );
    FAILIF ( poor.GetBool ( "ok", true ) || poor.Get ( "error" )->GetString ( "code", "" ) != "no_credits", "broke purchase: %s", RiJsonWrite ( poor ).c_str () );
    FAILIF ( RiCmdRun ( "shop.software.buy", RiJson::Object ().Set ( "title", RiJson::Str ( "No_Such_Tool" ) ) ).Get ( "error" )->GetString ( "code", "" ) != "unknown_title", "unknown title not refused" );

    p->ChangeBalance ( cost + 5000, why );
    int before = p->GetBalance ();
    RiJson buy = RiCmdRun ( "shop.software.buy", args );
    FAILIF ( !buy.GetBool ( "ok", false ), "buy: %s", RiJsonWrite ( buy ).c_str () );
    FAILIF ( buy.Get ( "result" )->GetInt ( "cost", -1 ) != cost || p->GetBalance () != before - cost, "cost %d, balance %d -> %d: %s", cost, before, p->GetBalance (), RiJsonWrite ( buy ).c_str () );
    FAILIF ( !p->gateway.databank.GetData ( (char *) title ), "%s not in the gateway after buying", title );
    FAILIF ( !FindItem ( *RiCmdRun ( "shop.software.list", RiJson::Object () ).Get ( "result" ), title )->GetBool ( "owned", false ), "not marked owned" );

    // A bypasser needs HUD_ConnectionAnalysis first.
    RiJson swAll = RiShopSoftwareList ();
    const RiJson *all = swAll.Get ( "items" );
    for ( size_t i = 0; all && i < all->items.size (); ++i ) {
        if ( all->items [i].GetInt ( "type", 0 ) != SOFTWARETYPE_BYPASSER || p->gateway.HasHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS ) ) continue;
        p->ChangeBalance ( 1000000, why );
        RiJson b = RiCmdRun ( "shop.software.buy", RiJson::Object ().Set ( "title", RiJson::Str ( all->items [i].GetString ( "title", "" ) ) ) );
        FAILIF ( b.GetBool ( "ok", true ) || b.Get ( "error" )->GetString ( "code", "" ) != "needs_hud", "bypasser without HUD: %s", RiJsonWrite ( b ).c_str () );
        break;
    }

    // Hardware: list every part, buy the cheapest one that fits, see it booked.
    p->ChangeBalance ( 1000000, why );
    RiJson hw = RiCmdRun ( "shop.hardware.list", RiJson::Object () );
    FAILIF ( !hw.GetBool ( "ok", false ), "hardware.list: %s", RiJsonWrite ( hw ).c_str () );
    const RiJson *parts = hw.Get ( "result" )->Get ( "items" );
    FAILIF ( !parts || parts->items.empty (), "no hardware: %s", RiJsonWrite ( hw ).c_str () );
    const RiJson *pick = NULL;
    for ( size_t i = 0; i < parts->items.size (); ++i ) {
        const RiJson &part = parts->items [i];
        if ( part.GetBool ( "can_buy", false ) && ( !pick || part.GetInt ( "cost", 0 ) < pick->GetInt ( "cost", 0 ) ) ) pick = &part;
    }
    FAILIF ( !pick, "no part fits the starting gateway: %s", RiJsonWrite ( hw ).c_str () );
    std::string part = pick->GetString ( "title", "" );
    int partCost = pick->GetInt ( "cost", -1 );
    before = p->GetBalance ();
    RiJson hb = RiCmdRun ( "shop.hardware.buy", RiJson::Object ().Set ( "title", RiJson::Str ( part ) ) );
    FAILIF ( !hb.GetBool ( "ok", false ), "hardware.buy %s: %s", part.c_str (), RiJsonWrite ( hb ).c_str () );
    FAILIF ( p->GetBalance () != before - partCost, "hardware cost %d, balance %d -> %d", partCost, before, p->GetBalance () );
    RiJson after = RiCmdRun ( "shop.hardware.list", RiJson::Object () );     // kept: 'pending' points into it
    const RiJson *pending = after.Get ( "result" )->Get ( "pending" );
    bool booked = false;
    for ( size_t i = 0; pending && i < pending->items.size (); ++i ) booked = booked || pending->items [i].GetString ( "title", "" ) == part;
    FAILIF ( !booked, "%s not pending install: %s", part.c_str (), RiJsonWrite ( *pending ).c_str () );

    RiJson events = RiEventsSince ( s_cursor );
    FAILIF ( !HasBought ( events, title, cost ) || !HasBought ( events, part.c_str (), partCost ), "shop.bought events missing: %s", RiJsonWrite ( events ).c_str () );

    // the text bot goes through the same purchase
    std::string viaBot = RiBotExecute ( "buy No_Such_Tool" );
    FAILIF ( viaBot.find ( "unknown_title" ) == std::string::npos, "bot buy: %s", viaBot.c_str () );
    RiSmokeLog ( "shopcmds: bought %s (%dc) and %s (%dc)", title, cost, part.c_str (), partCost );
    return 0;
}

const RiSmokeMode kMode = { "shopcmds", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
