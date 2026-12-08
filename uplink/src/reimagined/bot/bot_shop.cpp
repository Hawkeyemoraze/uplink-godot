// ReImagined: bot commands "shop" and "buy <title> [version]" for the Uplink software sales list (docs/reimagined/BOT.md).
//   shop                 title|type|v<N>:cost/size ... (cost after the starting-city bonus), owned marked
//   buy <title> [ver]    pays and installs it the way the Purchase button does (HUD upgrades, bypassers and LAN tools too)
#include "stdafx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "eclipse.h"
#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/company/sale.h"
#include "world/company/companyuplink.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "reimagined/bot/bot.h"
#include "reimagined/cmd/agent_ops.h"
#include "reimagined/bot/botcmd.h"

namespace {

std::string Fmt ( const char *fmt, int a, int b, int c ) { char buf [128]; snprintf ( buf, sizeof ( buf ), fmt, a, b, c ); return buf; }

// Both print the shop.list / shop.buy commands (botcmd.h), the same path as the Godot shop.
std::string Shop ()
{
    RiJson reply = RiBotCmd::Ask ( "shop.list" );
    std::string out;
    if ( RiBotCmd::Refused ( reply, out ) ) return out;
    const std::vector<RiJson> &items = RiBotCmd::Items ( RiBotCmd::Result ( reply ), "items" );
    for ( size_t i = 0; i < items.size (); ++i ) {
        out += items [i].GetString ( "title", "" ) + "|type=" + Fmt ( "%d", items [i].GetInt ( "type_id", 0 ), 0, 0 );
        const std::vector<RiJson> &versions = RiBotCmd::Items ( items [i], "versions" );
        for ( size_t v = 0; v < versions.size (); ++v )
            out += "|" + Fmt ( "v%d:%dc/%dGq", versions [v].GetInt ( "version", 0 ), versions [v].GetInt ( "cost", 0 ), versions [v].GetInt ( "size", 0 ) );
        out += items [i].GetBool ( "owned", false ) ? "|owned\n" : "\n";
    }
    return out;
}

// buy <title> [n]: n is the 1-based position in the shop's version list (shop.buy takes the version number)
std::string Buy ( const std::string &args )
{
    size_t sp = args.find ( ' ' );
    std::string title = args.substr ( 0, sp );
    int pos = sp == std::string::npos ? 1 : atoi ( args.c_str () + sp + 1 );
    RiJson list = RiBotCmd::Ask ( "shop.list" );
    std::string text;
    if ( RiBotCmd::Refused ( list, text ) ) return text;
    const std::vector<RiJson> &items = RiBotCmd::Items ( RiBotCmd::Result ( list ), "items" );
    int version = -1;
    for ( size_t i = 0; i < items.size (); ++i )
        if ( items [i].GetString ( "title", "" ) == title ) {
            const std::vector<RiJson> &versions = RiBotCmd::Items ( items [i], "versions" );
            if ( pos < 1 || pos > (int) versions.size () ) return "error: no such version (see shop; version is the 1-based list position)\n";
            version = versions [pos - 1].GetInt ( "version", 0 );
        }
    if ( version < 0 ) return "error: unknown title (see shop)\n";
    RiJson bought = RiBotCmd::Ask ( "shop.buy", RiJson::Object ().Set ( "title", RiJson::Str ( title ) ).Set ( "version", RiJson::Num ( version ) ) );
    if ( RiBotCmd::Refused ( bought, text ) ) return text;
    const RiJson &r = RiBotCmd::Result ( bought );
    return Fmt ( "bought=1 cost=%d balance=%d\n", r.GetInt ( "cost", 0 ), r.GetInt ( "balance", 0 ), 0 );
}

// route <ip> [hops]: bounce through that many known computers, connect, and open the target's first screen, as the world map's Connect does
std::string BotRoute ( const std::string &args )
{
    if ( !game || !game->IsRunning () ) return "error: no game running\n";
    Player *p = game->GetWorld ()->GetPlayer ();
    char ip [64]; int hops = 3;
    if ( sscanf ( args.c_str (), "%63s %d", ip, &hops ) < 1 ) return "error: route <ip> [hops]\n";
    VLocation *vl = game->GetWorld ()->GetVLocation ( ip );
    if ( !vl || !vl->GetComputer () ) return "error: unknown ip\n";
    Connection *c = p->GetConnection ();
    c->Disconnect (); c->Reset ();
    int used = 0;
    for ( int i = 0; i < p->links.Size () && used < hops; ++i ) {
        char *l = p->links.GetData ( i );
        VLocation *lv = l ? game->GetWorld ()->GetVLocation ( l ) : NULL;
        if ( !lv || !lv->GetComputer () || strcmp ( l, ip ) == 0 || strcmp ( l, p->localhost ) == 0 || c->LocationIncluded ( l ) ) continue;
        c->AddVLocation ( l ); ++used;
    }
    c->AddVLocation ( ip );
    c->Connect ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    return Fmt ( "connected=%d hops=%d\n", c->Connected () ? 1 : 0, used + 1, 0 );
}

// peek <ip>: the user records (name, password, security) of a computer - for debugging a bot run, not for play
std::string BotPeek ( const std::string &args )
{
    if ( !game || !game->IsRunning () ) return "error: no game running\n";
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) args.c_str () );
    if ( !vl || !vl->GetComputer () ) return "error: unknown ip\n";
    Computer *c = vl->GetComputer ();
    std::string out;
    for ( int i = 0; c->recordbank.GetRecord ( i ); ++i ) {
        Record *r = c->recordbank.GetRecord ( i );
        char *n = r->GetField ( (char *) "Name" ), *pw = r->GetField ( (char *) "Password" ), *sec = r->GetField ( (char *) "Security" );
        if ( pw ) out += std::string ( n ? n : "?" ) + "|" + pw + "|sec=" + ( sec ? sec : "?" ) + "\n";
    }
    if ( !out.empty () ) {
        Button *nb = EclGetButton ( (char *) "useridscreen_name" ), *cb = EclGetButton ( (char *) "useridscreen_code" );
        if ( nb && cb ) {
            Record *r = c->recordbank.GetRecordFromNamePassword ( nb->caption, cb->caption );
            out += std::string ( "login fields: [" ) + nb->caption + "] [" + cb->caption + "] -> " + ( r ? "match" : "no match" ) + "\n";
        }
    }
    return out.empty () ? "none\n" : out;
}

std::string BotShop ( const std::string &args )
{
    if ( !game || !game->IsRunning () ) return "error: no game running\n";
    return Shop ();
}
std::string BotBuy ( const std::string &args )
{
    if ( !game || !game->IsRunning () ) return "error: no game running\n";
    return Buy ( args );
}
// drop <title>: delete a file from the gateway (frees memory so a scenario can buy the next program)
std::string BotDrop ( const std::string &args )
{
    if ( !game || !game->IsRunning () ) return "error: no game running\n";
    Player *p = game->GetWorld ()->GetPlayer ();
    std::string title = args.substr ( 0, args.find ( ' ' ) );
    if ( title.empty () ) return "error: drop <title>\n";
    int idx = -1;
    for ( int i = 0; i < p->gateway.databank.GetDataSize (); ++i ) {
        Data *d = p->gateway.databank.GetDataFile ( i );
        if ( d && title == d->title ) { idx = i; break; }
    }
    if ( idx < 0 ) return "error: no such file on the gateway\n";
    p->gateway.databank.RemoveDataFile ( idx );
    return "dropped=1\n";
}
struct ShopRegistrar { ShopRegistrar () { RiBotRegisterCommand ( "drop", BotDrop ); RiBotRegisterCommand ( "shop", BotShop ); RiBotRegisterCommand ( "buy", BotBuy ); RiBotRegisterCommand ( "route", BotRoute ); RiBotRegisterCommand ( "peek", BotPeek ); } };
static ShopRegistrar g_shop;

} // namespace
