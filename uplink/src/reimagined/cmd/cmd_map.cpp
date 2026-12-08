// ReImagined: world map commands for the sim/UI command layer (docs/reimagined/COMMANDS.md).
//   map.locations   what the world map draws: the gateway, every known link it shows (displayed,
//                   or part of the current route), map coordinates, highlight, and the route;
//                   all:true also lists the known links the map hides (displayed false: a finished
//                   mission's target, or one switched off on the links screen)
// Coordinates are the map's virtual ones (VLocation x, y; width VIRTUAL_WIDTH, height VIRTUAL_HEIGHT),
// so a front end scales them to whatever size it draws the map at.
// Connecting and disconnecting are connection.connect / connection.disconnect.
// Smoke mode "mapcmds".

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !game || !game->IsRunning () || !game->GetWorld () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

RiJson LocationJson ( VLocation *vl, bool inRoute )
{
    Computer *c = vl->GetComputer ();
    return RiJson::Object ().Set ( "ip", RiJson::Str ( vl->ip ) )
        .Set ( "computer", RiJson::Str ( c ? c->name : "" ) )
        .Set ( "x", RiJson::Num ( vl->x ) ).Set ( "y", RiJson::Num ( vl->y ) )
        .Set ( "colored", RiJson::Bool ( vl->colored ) ).Set ( "displayed", RiJson::Bool ( vl->displayed ) )
        .Set ( "in_route", RiJson::Bool ( inRoute ) );
}

// The same set the world map registers buttons for (WorldMapInterface: known links that are
// displayed or in the connection), in link order.
RiJson Locations ( Player *p, bool all )
{
    World *w = game->GetWorld ();
    RiJson out = RiJson::Object ();
    out.Set ( "width", RiJson::Num ( VIRTUAL_WIDTH ) ).Set ( "height", RiJson::Num ( VIRTUAL_HEIGHT ) );
    VLocation *home = w->GetVLocation ( p->localhost );
    out.Set ( "gateway", home ? LocationJson ( home, true ) : RiJson::Object () );
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < p->links.Size (); ++i ) {
        char *ip = p->links.GetData ( i );
        VLocation *vl = ip ? w->GetVLocation ( ip ) : NULL;
        if ( !vl ) continue;
        bool inRoute = p->connection.LocationIncluded ( vl->ip );
        if ( !vl->displayed && !inRoute && !all ) continue;
        list.Push ( LocationJson ( vl, inRoute ) );
    }
    out.Set ( "locations", list );
    RiJson route = RiJson::Array ();
    for ( int i = 0; i < p->connection.vlocations.Size (); ++i ) {
        char *ip = p->connection.vlocations.GetData ( i );
        if ( ip ) route.Push ( RiJson::Str ( ip ) );
    }
    out.Set ( "route", route ).Set ( "connected", RiJson::Bool ( p->connection.Connected () ) );
    return out;
}

bool Cmd_Locations ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "No agent is logged in." );
    reply.result = Locations ( p, args.GetBool ( "all", false ) );
    return true;
}

RI_REGISTER_COMMAND ( "map.locations", Cmd_Locations, "all:bool?", RI_CMD_NEEDS_GAME, "What the world map shows: gateway, known links with map coordinates, the route (all: hidden links too)" );

// ---- smoke mode "mapcmds" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    if ( stage != 0 ) return 0;
    RiJson r = RiCmdRun ( "map.locations", RiJson::Object () );
    FAILIF ( !r.GetBool ( "ok", false ), "map.locations: %s", RiJsonWrite ( r ).c_str () );
    const RiJson *res = r.Get ( "result" );
    FAILIF ( res->GetInt ( "width", 0 ) != VIRTUAL_WIDTH || res->GetInt ( "height", 0 ) != VIRTUAL_HEIGHT, "map size: %s", RiJsonWrite ( r ).c_str () );
    FAILIF ( res->Get ( "gateway" )->GetString ( "ip", "" ) != p->localhost, "gateway: %s", RiJsonWrite ( r ).c_str () );

    // every displayed link is listed once, inside the map, with its computer's name
    int displayed = 0;
    for ( int i = 0; i < p->links.Size (); ++i ) {
        VLocation *vl = game->GetWorld ()->GetVLocation ( p->links.GetData ( i ) );
        if ( vl && ( vl->displayed || p->connection.LocationIncluded ( vl->ip ) ) ) ++displayed;
    }
    const RiJson *locs = res->Get ( "locations" );
    FAILIF ( !locs || (int) locs->items.size () != displayed || displayed == 0, "listed %d of %d displayed links", locs ? (int) locs->items.size () : -1, displayed );
    for ( size_t i = 0; i < locs->items.size (); ++i ) {
        const RiJson &l = locs->items [i];
        int x = l.GetInt ( "x", -1 ), y = l.GetInt ( "y", -1 );
        FAILIF ( x < 0 || x >= VIRTUAL_WIDTH || y < 0 || y >= VIRTUAL_HEIGHT, "off the map: %s", RiJsonWrite ( l ).c_str () );
        FAILIF ( l.GetString ( "computer", "" ).empty (), "no computer name: %s", RiJsonWrite ( l ).c_str () );
        VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) l.GetString ( "ip", "" ).c_str () );
        FAILIF ( !vl || vl->x != x || vl->y != y, "coordinates differ from the world: %s", RiJsonWrite ( l ).c_str () );
    }

    // a link the map hides is not listed; shown again, it is
    VLocation *first = game->GetWorld ()->GetVLocation ( (char *) locs->items [0].GetString ( "ip", "" ).c_str () );
    if ( first && !p->connection.LocationIncluded ( first->ip ) ) {
        first->SetDisplayed ( false );
        RiJson hidden = RiCmdRun ( "map.locations", RiJson::Object () );
        int n = (int) hidden.Get ( "result" )->Get ( "locations" )->items.size ();
        RiJson every = RiCmdRun ( "map.locations", RiJson::Object ().Set ( "all", RiJson::Bool ( true ) ) );
        const RiJson *el = every.Get ( "result" )->Get ( "locations" );
        bool listedHidden = false;
        for ( size_t i = 0; el && i < el->items.size (); ++i )
            if ( el->items [i].GetString ( "ip", "" ) == first->ip ) listedHidden = !el->items [i].GetBool ( "displayed", true );
        first->SetDisplayed ( true );
        FAILIF ( n != displayed - 1, "hidden link still listed (%d of %d)", n, displayed );
        FAILIF ( !listedHidden, "all:true does not list the hidden link as displayed false: %s", RiJsonWrite ( every ).c_str () );
    }
    RiSmokeLog ( "mapcmds: %d locations on a %dx%d map", displayed, VIRTUAL_WIDTH, VIRTUAL_HEIGHT );
    return 0;
}

const RiSmokeMode kMode = { "mapcmds", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
