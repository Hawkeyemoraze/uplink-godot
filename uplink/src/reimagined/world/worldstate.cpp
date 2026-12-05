// ReImagined: world state for other features. See worldstate.h.

#include <stdio.h>

#include "reimagined/world/worldstate.h"
#include "reimagined/market/market.h"
#include "reimagined/market/market_game.h"

static double Clamp ( double v, double lo, double hi ) { return v < lo ? lo : ( v > hi ? hi : v ); }

int RiWorldNotoriety ()
{
    return (int) ( RiMarketGet ().Notoriety () + 0.5 );
}

void RiWorldAddNotoriety ( int amount, const char *reason )
{
    RiMarketGet ().AddNotoriety ( amount );
    if ( reason ) printf ( "ReImagined: notoriety %+d (%s), now %d\n", amount, reason, RiWorldNotoriety () );
}

int RiWorldCompanyStanding ( const char *company )
{
    const RiMktCompany *c = RiMarketGet ().Find ( company );
    return c ? (int) c->standing : 0;
}

int RiWorldCompanyHeat ( const char *company )
{
    const RiMktCompany *c = RiMarketGet ().Find ( company );
    return c ? (int) c->heat : 0;
}

void RiWorldAdjustStanding ( const char *company, int delta )
{
    RiMktCompany *c = RiMarketGet ().Find ( company );
    if ( c ) c->standing = Clamp ( c->standing + delta, -100.0, 100.0 );
}

void RiWorldAdjustHeat ( const char *company, int delta )
{
    RiMktCompany *c = RiMarketGet ().Find ( company );
    if ( c ) c->heat = Clamp ( c->heat + delta, 0.0, 100.0 );
}

void RiWorldGrudges ( std::vector<std::string> &out, int max )
{
    RiMarketGet ().Grudges ( out, max );
}

bool RiWorldCompanyIsTrading ( const char *company )
{
    const RiMktCompany *c = RiMarketGet ().Find ( company );
    return c && c->IsTrading ();
}

bool RiWorldCompanyIsDefunct ( const char *company )
{
    const RiMktCompany *c = RiMarketGet ().Find ( company );
    return c && !c->IsListed ();
}

int RiWorldMarketMood ()
{
    return RiMarketGet ().Mood ();
}

void RiWorldSubscribe ( RiWorldEventFn fn )
{
    RiMarketSubscribe ( fn );
}
