// ReImagined: Uplink hardware sales without the remote screen (shop.h).
// The checks mirror HWSalesScreenInterface::AcceptClick step by step, with the same
// player-facing text, so a purchase from the command layer or the Godot shop behaves exactly
// like one from the sales screen.

#include <stdio.h>
#include <string.h>
#include <string>

#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/date.h"
#include "world/company/sale.h"
#include "world/company/companyuplink.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/computer/databank.h"
#include "world/scheduler/installhardwareevent.h"

#include "reimagined/hardware/hwgame.h"
#include "reimagined/localization/localization.h"
#include "reimagined/location/locbonus.h"
#include "reimagined/opening/opening.h"
#include "reimagined/shop/shop.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !game || !game->IsRunning () || !game->GetWorld () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

CompanyUplink *Uplink ()
{
    if ( !game || !game->GetWorld () ) return NULL;
    return (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
}

std::string Str ( const char *s ) { return s ? s : ""; }

Sale *FindHardware ( const std::string &title )
{
    CompanyUplink *cu = Uplink ();
    if ( !cu ) return NULL;
    for ( int i = 0; ; ++i ) {
        Sale *s = cu->GetHWSale ( i );
        if ( !s ) return NULL;
        if ( title == s->title ) return s;
    }
}

RiShopResult Failed ( const char *code, const std::string &message )
{
    RiShopResult r;
    r.code = code;
    r.message = message;
    return r;
}

// The hardware screen's checks. Empty code = can buy. Fit and ownership come before money, so a part the gateway
// cannot take says why even when the agent is also short of credits.
std::string HardwareRefusal ( Player *p, Sale *sale, std::string &message )
{
    SaleVersion *sv = sale->GetVersion ( 1 );
    if ( !sv ) { message = "This item has no price."; return "not_for_sale"; }
    Gateway *gateway = &p->gateway;
    GatewayDef *gd = gateway->curgatewaydef;

    std::string hwreason;
    if ( !RiHwCanBuy ( sale, &hwreason ) ) { message = hwreason; return "no_fit"; }

    if ( sale->swhwTYPE == GATEWAYUPGRADETYPE_MEMORY && gd && gateway->memorysize + sv->data > gd->maxmemory * 8 ) {
        message = UT("remote.hwsalesscreen.you_cannot_fit_this_amount", "You cannot fit this amount of memory in your gateway.");
        return "no_fit";
    }
    if ( sale->swhwTYPE == GATEWAYUPGRADETYPE_TASKMGR && gateway->GetTaskManagerTier () >= sv->data ) {
        message = UT("remote.hwsalesscreen.your_task_manager_scheduler_is", "Your Task Manager Scheduler is already this good or better.");
        return "owned";
    }
    if ( sale->swhwTYPE == GATEWAYUPGRADETYPE_SECURITY && gd ) {
        if ( gateway->GetNumSecurity () + 1 > gd->maxsecurity ) {
            message = UT("remote.hwsalesscreen.you_cannot_fit_this_security", "You cannot fit this security device in your gateway.");
            return "no_fit";
        }
        if ( strcmp ( sale->title, "Gateway Self Destruct" ) == 0 || strcmp ( sale->title, "Gateway Motion Sensor" ) == 0 ) {
            DataBank *db = &gateway->databank;
            int alldatasize = 0;
            for ( int i = 0; i < db->GetDataSize (); i++ ) {
                Data *d = db->GetDataFile ( i );
                if ( d ) alldatasize += d->size;
            }
            if ( alldatasize >= db->GetSize () ) {
                message = UT("remote.hwsalesscreen.you_cannot_fit_this_security_2", "You cannot fit this security device in your gateway, you need at least 1Gq of free memory for the driver.");
                return "no_memory";
            }
        }
    }
    if ( sale->swhwTYPE == GATEWAYUPGRADETYPE_MODEM && gd && gd->bandwidth < sv->data ) {
        message = UT("remote.hwsalesscreen.your_gateway_does_not_have", "Your gateway does not have sufficient bandwidth to run a modem of that speed.");
        return "no_fit";
    }
    // money last: a part that cannot fit says so whatever the balance (the reason a player can act on)
    if ( p->GetBalance () < RiLocScaleI ( "shop_hardware", sv->cost ) ) {
        message = UT("remote.hwsalesscreen.you_do_not_have_enough", "You do not have enough credits to purchase this device.");
        return "no_money";
    }
    return "";
}

}   // namespace

const char *RiShopHardwareTypeName ( int type )
{
    switch ( type ) {
        case GATEWAYUPGRADETYPE_CPU:      return "cpu";
        case GATEWAYUPGRADETYPE_MODEM:    return "modem";
        case GATEWAYUPGRADETYPE_COOLING:  return "cooling";
        case GATEWAYUPGRADETYPE_MEMORY:   return "memory";
        case GATEWAYUPGRADETYPE_SECURITY: return "security";
        case GATEWAYUPGRADETYPE_POWER:    return "power";
        case GATEWAYUPGRADETYPE_TASKMGR:  return "taskmanager";
        case 8:                           return "hardening";
        case GATEWAYUPGRADETYPE_GPU:      return "gpu";
        case GATEWAYUPGRADETYPE_RAM:      return "ram";
        case GATEWAYUPGRADETYPE_STORAGE:  return "storage";
    }
    return "other";
}

RiJson RiShopHardwareList ( int type )
{
    RiJson items = RiJson::Array ();
    CompanyUplink *cu = Uplink ();
    Player *p = ThePlayer ();
    for ( int i = 0; cu && p && cu->GetHWSale ( i ); ++i ) {
        Sale *s = cu->GetHWSale ( i );
        if ( type >= 0 && s->swhwTYPE != type ) continue;
        SaleVersion *sv = s->GetVersion ( 1 );
        if ( !sv ) continue;
        std::string reason;
        std::string refusal = HardwareRefusal ( p, s, reason );
        items.Push ( RiJson::Object ().Set ( "title", RiJson::Str ( s->title.str () ) ).Set ( "type", RiJson::Num ( s->swhwTYPE ) )
                     .Set ( "type_name", RiJson::Str ( RiShopHardwareTypeName ( s->swhwTYPE ) ) )
                     .Set ( "cost", RiJson::Num ( RiLocScaleI ( "shop_hardware", sv->cost ) ) ).Set ( "size", RiJson::Num ( sv->size ) )
                     .Set ( "data", RiJson::Num ( sv->data ) ).Set ( "details", RiJson::Str ( Str ( sv->GetDetails () ) ) )
                     .Set ( "can_buy", RiJson::Bool ( refusal.empty () ) ).Set ( "refusal", RiJson::Str ( refusal ) )
                     .Set ( "reason", RiJson::Str ( reason ) ) );
    }
    RiJson pending = RiJson::Array ();
    if ( p ) {
        LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
        for ( int i = 0; i < events.Size (); ++i ) {
            UplinkEvent *e = events.GetData ( i );
            if ( !e || e->GetOBJECTID () != OID_INSTALLHWEVENT ) continue;
            // hwsale is protected: the title is in the event's short string, "HW Install of <title>, version <n>"
            char *shortstring = e->GetShortString ();
            std::string text = Str ( shortstring );
            delete [] shortstring;
            const std::string prefix = "HW Install of ";
            size_t comma = text.rfind ( ", version" );
            if ( text.compare ( 0, prefix.size (), prefix ) != 0 || comma == std::string::npos || comma < prefix.size () ) continue;
            pending.Push ( RiJson::Object ().Set ( "title", RiJson::Str ( text.substr ( prefix.size (), comma - prefix.size () ) ) )
                           .Set ( "due", RiJson::Str ( Str ( e->rundate.GetLongString () ) ) ) );
        }
    }
    return RiJson::Object ().Set ( "items", items ).Set ( "pending", pending );
}

RiShopResult RiShopBuyHardware ( const std::string &title )
{
    Player *p = ThePlayer ();
    if ( !p ) return Failed ( "no_game", "No agent is logged in." );
    Sale *sale = FindHardware ( title );
    if ( !sale ) return Failed ( "not_for_sale", "Uplink does not sell '" + title + "'." );
    std::string message;
    std::string refusal = HardwareRefusal ( p, sale, message );
    if ( !refusal.empty () ) return Failed ( refusal.c_str (), message );

    SaleVersion *sv = sale->GetVersion ( 1 );
    int cost = RiLocScaleI ( "shop_hardware", sv->cost );
    char why [] = "Uplink hardware sales";
    p->ChangeBalance ( -cost, why );
    RiOpeningOnHardwarePurchase ();

    // The engineer's visit, as on the sales screen.
    Date duedate;
    duedate.SetDate ( &(game->GetWorld ()->date) );
    duedate.AdvanceMinute ( TIME_TOINSTALLHARDWARE );
    Date warningdate;
    warningdate.SetDate ( &duedate );
    warningdate.AdvanceMinute ( TIME_TOINSTALLHARDWARE_WARNING * -1 );
    InstallHardwareEvent *event = new InstallHardwareEvent ();
    event->SetRunDate ( &duedate );
    event->SetHWSale ( sale, 1 );
    game->GetWorld ()->scheduler.ScheduleWarning ( event, &warningdate );
    game->GetWorld ()->scheduler.ScheduleEvent ( event );

    RiShopResult r;
    r.ok = true;
    r.title = sale->title;
    r.cost = cost;
    r.balance = p->GetBalance ();
    r.swhwType = sale->swhwTYPE;
    r.message = "Item purchased. The hardware will be installed in the next 24 hours.";
    return r;
}
