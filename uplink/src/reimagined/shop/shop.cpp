// ReImagined: Uplink software and hardware sales without the remote screens (shop.h).
// The checks mirror SWSalesScreenInterface::AcceptClick and HWSalesScreenInterface::AcceptClick
// step by step, with the same player-facing text, so a purchase from the command layer, the
// bot or the Godot shop behaves exactly like one from the sales screens.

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

// HUD upgrades are sold as software but are flags on the gateway.
char HudFlag ( const char *title )
{
    if ( strcmp ( title, "HUD_MapShowTrace" ) == 0 )       return HUDUPGRADE_MAPSHOWSTRACE;
    if ( strcmp ( title, "HUD_ConnectionAnalysis" ) == 0 ) return HUDUPGRADE_CONNECTIONANALYSIS;
    if ( strcmp ( title, "HUD_IRC-Client" ) == 0 )         return HUDUPGRADE_IRCCLIENT;
    if ( strcmp ( title, "HUD_LANView" ) == 0 )            return HUDUPGRADE_LANVIEW;
    return 0;
}

Sale *FindSale ( bool hardware, const std::string &title )
{
    CompanyUplink *cu = Uplink ();
    if ( !cu ) return NULL;
    for ( int i = 0; ; ++i ) {
        Sale *s = hardware ? cu->GetHWSale ( i ) : cu->GetSWSale ( i );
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

// The hardware screen's checks, in its order. Empty code = can buy.
std::string HardwareRefusal ( Player *p, Sale *sale, std::string &message )
{
    SaleVersion *sv = sale->GetVersion ( 1 );
    if ( !sv ) { message = "This item has no price."; return "no_version"; }
    Gateway *gateway = &p->gateway;
    GatewayDef *gd = gateway->curgatewaydef;

    if ( p->GetBalance () < RiLocScaleI ( "shop_hardware", sv->cost ) ) {
        message = UT("remote.hwsalesscreen.you_do_not_have_enough", "You do not have enough credits to purchase this device.");
        return "no_credits";
    }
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

RiJson RiShopSoftwareList ()
{
    RiJson items = RiJson::Array ();
    CompanyUplink *cu = Uplink ();
    Player *p = ThePlayer ();
    for ( int i = 0; cu && p && cu->GetSWSale ( i ); ++i ) {
        Sale *s = cu->GetSWSale ( i );
        RiJson item = RiJson::Object ();
        item.Set ( "title", RiJson::Str ( s->title ) ).Set ( "type", RiJson::Num ( s->swhwTYPE ) );
        RiJson versions = RiJson::Array ();
        for ( int v = 1; s->GetVersion ( v ); ++v ) {
            SaleVersion *sv = s->GetVersion ( v );
            versions.Push ( RiJson::Object ().Set ( "version", RiJson::Num ( v ) ).Set ( "data", RiJson::Num ( sv->data ) )
                            .Set ( "cost", RiJson::Num ( RiLocScaleI ( "shop_software", sv->cost ) ) ).Set ( "size", RiJson::Num ( sv->size ) )
                            .Set ( "details", RiJson::Str ( Str ( sv->GetDetails () ) ) ) );
        }
        item.Set ( "versions", versions );
        char hud = HudFlag ( s->title );
        Data *owned = hud ? NULL : p->gateway.databank.GetData ( s->title );
        bool has = hud ? p->gateway.HasHUDUpgrade ( hud ) : owned != NULL;
        item.Set ( "owned", RiJson::Bool ( has ) );
        item.Set ( "owned_version", RiJson::Num ( owned ? owned->version : 0 ) );
        items.Push ( item );
    }
    return RiJson::Object ().Set ( "items", items );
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
        items.Push ( RiJson::Object ().Set ( "title", RiJson::Str ( s->title ) ).Set ( "type", RiJson::Num ( s->swhwTYPE ) )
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

RiShopResult RiShopBuySoftware ( const std::string &title, int version )
{
    Player *p = ThePlayer ();
    if ( !p ) return Failed ( "no_game", "No agent is logged in." );
    Sale *sale = FindSale ( false, title );
    if ( !sale ) return Failed ( "unknown_title", "Uplink does not sell '" + title + "'." );
    if ( version <= 0 ) version = 1;
    SaleVersion *sv = sale->GetVersion ( version );
    if ( !sv ) return Failed ( "no_version", "That version is not for sale." );

    char hud = sale->swhwTYPE == SOFTWARETYPE_HUDUPGRADE ? HudFlag ( sale->title ) : 0;
    if ( sale->swhwTYPE == SOFTWARETYPE_HUDUPGRADE && !hud ) return Failed ( "unknown_title", "Unrecognised HUD upgrade." );
    if ( hud && p->gateway.HasHUDUpgrade ( hud ) ) return Failed ( "owned", "Your gateway already has this upgrade." );

    int cost = RiLocScaleI ( "shop_software", sv->cost );
    Data *newsw = NULL;
    int memoryindex = -1;
    if ( !hud ) {
        newsw = new Data ();
        newsw->SetTitle ( sale->title );
        newsw->SetDetails ( DATATYPE_PROGRAM, sv->size, 0, 0, (float) sv->data, sale->swhwTYPE );
        memoryindex = p->gateway.databank.FindValidPlacement ( newsw );
    }
    // The screen reports memory before money.
    if ( !hud && memoryindex == -1 ) {
        delete newsw;
        return Failed ( "no_memory", UT("remote.swsalesscreen.you_do_not_have_enough", "You do not have enough memory to store this program.") );
    }
    if ( p->GetBalance () < cost ) {
        delete newsw;
        return Failed ( "no_credits", UT("remote.swsalesscreen.you_do_not_have_enough_2", "You do not have enough credits to purchase this program.") );
    }
    if ( sale->swhwTYPE == SOFTWARETYPE_BYPASSER && !p->gateway.HasHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS ) ) {
        delete newsw;
        return Failed ( "needs_hud", UT("remote.swsalesscreen.you_require_a_hud_connectionanal", "You require a HUD_ConnectionAnalysis upgrade before purchasing any bypasser.") );
    }
    if ( sale->swhwTYPE == SOFTWARETYPE_LANTOOL && !p->gateway.HasHUDUpgrade ( HUDUPGRADE_LANVIEW ) ) {
        delete newsw;
        return Failed ( "needs_hud", UT("remote.swsalesscreen.you_require_a_hud_lanview", "You require a HUD_LanView upgrade before purchasing any LAN tools.") );
    }

    if ( hud ) p->gateway.GiveHUDUpgrade ( hud );
    else       p->gateway.databank.PutData ( newsw, memoryindex );
    char why [] = "Uplink Corporation Software sales";
    p->ChangeBalance ( -cost, why );
    RiOpeningOnSoftwarePurchase ();

    RiShopResult r;
    r.ok = true;
    r.title = sale->title;
    r.cost = cost;
    r.balance = p->GetBalance ();
    r.version = version;
    r.swhwType = sale->swhwTYPE;
    r.message = UT("remote.swsalesscreen.item_purchased", "Item purchased");
    return r;
}

RiShopResult RiShopBuyHardware ( const std::string &title )
{
    Player *p = ThePlayer ();
    if ( !p ) return Failed ( "no_game", "No agent is logged in." );
    Sale *sale = FindSale ( true, title );
    if ( !sale ) return Failed ( "unknown_title", "Uplink does not sell '" + title + "'." );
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
    r.version = 1;
    r.swhwType = sale->swhwTYPE;
    r.message = "Item purchased. The hardware will be installed in the next 24 hours.";
    return r;
}
