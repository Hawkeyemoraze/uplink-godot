// ReImagined: hardware shop commands for the sim/UI command layer (docs/reimagined/COMMANDS.md).
//   hardware.list {type?}   gateway parts for sale, whether each fits (and why not), pending installs
//   hardware.buy  {item}    pay and book the engineer, like the hardware sales screen (event shop.bought)
// The rules live in reimagined/shop/shop.cpp. Software sales are shop.list / shop.buy.
// Smoke mode "hwshop".

#include <stdio.h>
#include <string>

#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "game/data/data.h"
#include "world/computer/gateway.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/shop/shop.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

RiJson ResultJson ( const char *kind, const RiShopResult &r )
{
    return RiJson::Object ().Set ( "kind", RiJson::Str ( kind ) ).Set ( "title", RiJson::Str ( r.title ) )
        .Set ( "type", RiJson::Num ( r.swhwType ) ).Set ( "type_name", RiJson::Str ( RiShopHardwareTypeName ( r.swhwType ) ) )
        .Set ( "cost", RiJson::Num ( r.cost ) ).Set ( "balance", RiJson::Num ( r.balance ) )
        .Set ( "message", RiJson::Str ( r.message ) );
}

bool Cmd_HardwareList ( const RiJson &args, RiCmdReply &reply )
{
    reply.result = RiShopHardwareList ( args.GetInt ( "type", -1 ) );
    return true;
}

bool Cmd_HardwareBuy ( const RiJson &args, RiCmdReply &reply )
{
    RiShopResult r = RiShopBuyHardware ( args.GetString ( "item", "" ) );
    if ( !r.ok ) return reply.Fail ( r.code.c_str (), r.message );
    reply.result = ResultJson ( "hardware", r );
    RiEventEmit ( "shop.bought", reply.result );
    return true;
}

RI_REGISTER_COMMAND ( "hardware.list", Cmd_HardwareList, "type:int?", RI_CMD_NEEDS_GAME, "Gateway hardware for sale, whether each part fits, pending installs" );
RI_REGISTER_COMMAND ( "hardware.buy", Cmd_HardwareBuy, "item:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION, "Buy a gateway part; the engineer installs it later" );

// ---- smoke mode "hwshop" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

bool HasBought ( const RiJson &events, const std::string &title, int cost )
{
    const RiJson *list = events.Get ( "events" );
    for ( size_t i = 0; list && i < list->items.size (); ++i ) {
        const RiJson &e = list->items [i];
        const RiJson *d = e.Get ( "data" );
        if ( e.GetString ( "type", "" ) == "shop.bought" && d && d->GetString ( "title", "" ) == title && d->GetInt ( "cost", -1 ) == cost ) return true;
    }
    return false;
}

std::string Code ( const RiJson &reply )
{
    const RiJson *e = reply.Get ( "error" );
    return e ? e->GetString ( "code", "" ) : "";
}

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = game && game->IsRunning () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    if ( stage != 0 ) return 0;
    long long cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
    char why [] = "Smoke test: hardware shop";

    RiJson hw = RiCmdRun ( "hardware.list", RiJson::Object () );
    FAILIF ( !hw.GetBool ( "ok", false ), "hardware.list: %s", RiJsonWrite ( hw ).c_str () );
    const RiJson *parts = hw.Get ( "result" )->Get ( "items" );
    FAILIF ( !parts || parts->items.empty (), "no hardware: %s", RiJsonWrite ( hw ).c_str () );

    // the cheapest part that fits the starting gateway (with money, so only fit decides)
    p->ChangeBalance ( 1000000, why );
    RiJson rich = RiCmdRun ( "hardware.list", RiJson::Object () );
    const RiJson *all = rich.Get ( "result" )->Get ( "items" );
    const RiJson *pick = NULL;
    for ( size_t i = 0; i < all->items.size (); ++i ) {
        const RiJson &part = all->items [i];
        FAILIF ( !part.GetBool ( "can_buy", false ) && part.GetString ( "reason", "" ).empty (), "refused without a reason: %s", RiJsonWrite ( part ).c_str () );
        if ( part.GetBool ( "can_buy", false ) && ( !pick || part.GetInt ( "cost", 0 ) < pick->GetInt ( "cost", 0 ) ) ) pick = &part;
    }
    FAILIF ( !pick, "no part fits the starting gateway: %s", RiJsonWrite ( rich ).c_str () );
    std::string part = pick->GetString ( "title", "" );
    int partCost = pick->GetInt ( "cost", -1 );
    RiJson item = RiJson::Object ().Set ( "item", RiJson::Str ( part ) );

    // broke: refused with no_money, nothing paid
    p->ChangeBalance ( -p->GetBalance (), why );
    RiJson poor = RiCmdRun ( "hardware.buy", item );
    FAILIF ( Code ( poor ) != "no_money" || p->GetBalance () != 0, "broke purchase: %s", RiJsonWrite ( poor ).c_str () );
    FAILIF ( Code ( RiCmdRun ( "hardware.buy", RiJson::Object ().Set ( "item", RiJson::Str ( "No Such Part" ) ) ) ) != "not_for_sale", "unknown part not refused" );

    p->ChangeBalance ( partCost + 5000, why );
    int before = p->GetBalance ();
    RiJson hb = RiCmdRun ( "hardware.buy", item );
    FAILIF ( !hb.GetBool ( "ok", false ), "hardware.buy %s: %s", part.c_str (), RiJsonWrite ( hb ).c_str () );
    FAILIF ( p->GetBalance () != before - partCost, "hardware cost %d, balance %d -> %d", partCost, before, p->GetBalance () );
    RiJson after = RiCmdRun ( "hardware.list", RiJson::Object () );     // kept: 'pending' points into it
    const RiJson *pending = after.Get ( "result" )->Get ( "pending" );
    bool booked = false;
    for ( size_t i = 0; pending && i < pending->items.size (); ++i ) booked = booked || pending->items [i].GetString ( "title", "" ) == part;
    FAILIF ( !booked, "%s not pending install: %s", part.c_str (), RiJsonWrite ( after ).c_str () );

    RiJson events = RiEventsSince ( cursor );
    FAILIF ( !HasBought ( events, part, partCost ), "shop.bought event missing: %s", RiJsonWrite ( events ).c_str () );
    RiSmokeLog ( "hwshop: bought %s (%dc), %d parts listed", part.c_str (), partCost, (int) parts->items.size () );
    return 0;
}

const RiSmokeMode kMode = { "hwshop", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
