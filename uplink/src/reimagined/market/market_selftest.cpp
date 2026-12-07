// ReImagined: in-game self test of the living market, run by the "features" smoke
// test (reimagined/smoketest). It soaks the real world for a few game weeks, hits a
// company until it is suspended, and then puts the market and the clock back.

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include <string>

#include "app/app.h"
#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/market/market.h"
#include "reimagined/market/market_game.h"
#include "reimagined/market/market_selftest.h"
#include "reimagined/market/market_monitor.h"
#include "reimagined/market/contracts.h"
#include "reimagined/market/trading_selftest.h"
#include "reimagined/events/worldevents.h"

#define FAIL(...) do { char b [256]; snprintf ( b, sizeof ( b ), __VA_ARGS__ ); report = b; ok = false; } while (0)

bool RiMarketSelfTest ( std::string &report )
{
    bool ok = true;
    RiMarket &market = RiMarketGet ();
    World *world = game->GetWorld ();
    CompanyUplink *cu = (CompanyUplink *) world->GetCompany ( "Uplink" );

    RiMarketTick ();
    if ( !market.IsSeeded () || market.NumCompanies () < 10 ) { report = "market did not list the world's companies"; return false; }

    // Snapshot, so the soak leaves no trace.
    const char *snapshot = "ri_market_selftest.tmp";
    FILE *f = fopen ( snapshot, "wb" );
    if ( !f ) { report = "cannot write the snapshot file"; return false; }
    market.Save ( f );
    fclose ( f );
    Date saved;
    saved.SetDate ( &world->date );
    int newsBefore = cu->news.Size ();

    // Vanilla screens read the live price.
    const RiMktCompany *first = NULL;
    for ( int i = 0; i < market.NumCompanies () && !first; ++i )
        if ( !market.GetCompany ( i )->isProtected && !market.GetCompany ( i )->isBank ) first = market.GetCompany ( i );
    Company *company = first ? world->GetCompany ( (char *) first->name.c_str () ) : NULL;
    int live = 0;
    if ( !company || !RiMarketLivePrice ( company->name, &live ) || company->GetSharePrice () != live || live < 1 )
        FAIL ( "Company::GetSharePrice does not follow the market (%d)", live );

    // Player trading and the regulator, before the soak wears the companies down.
    if ( ok ) {
        std::string tradingReport;
        if ( !RiTradingSelfTest ( tradingReport ) ) FAIL ( "trading: %s", tradingReport.c_str () );
    }

    // Three game weeks, hour by hour.
    double indexStart = market.Index ();
    for ( int h = 0; ok && h < 24 * 21; ++h ) {
        world->date.AdvanceHour ( 1 );
        RiMarketTick ();
    }
    if ( ok && market.Index () == indexStart ) FAIL ( "the index did not move in three weeks" );
    if ( ok && cu->news.Size () <= newsBefore ) FAIL ( "three weeks of trading produced no market news" );
    for ( int i = 0; ok && i < market.NumCompanies (); ++i ) {
        const RiMktCompany *c = market.GetCompany ( i );
        if ( c->IsListed () && !( c->price >= 1.0 && c->price < 1e7 ) ) FAIL ( "%s has a broken price", c->name.c_str () );
    }

    // Destroy a company's systems until trading is suspended.
    if ( ok && company ) {
        std::string name = company->name.str ();
        Computer *comp = NULL;
        DArray <Computer *> *all = world->computers.ConvertToDArray ();
        for ( int i = 0; i < all->Size () && !comp; ++i )
            if ( all->ValidIndex ( i ) && strcmp ( all->GetData ( i )->companyname, name.c_str () ) == 0 ) comp = all->GetData ( i );
        delete all;

        if ( !comp ) FAIL ( "no computer found for %s", name.c_str () );
        int before = company->GetSharePrice ();
        for ( int i = 0; ok && i < 8 && RiMarketCanTrade ( name.c_str () ); ++i ) {
            world->date.AdvanceHour ( 25 );                 // outside the duplicate-report window
            RiMarketOnComputerDestroyed ( comp, true );
            RiMarketTick ();
        }
        const RiMktCompany *c = market.Find ( name.c_str () );
        if ( ok && ( !c || c->IsTrading () ) ) FAIL ( "%s survived eight destroyed systems", name.c_str () );
        if ( ok && RiMarketCanTrade ( name.c_str () ) ) FAIL ( "a suspended company can still be traded" );
        if ( ok && !RiMarketStatusLabel ( name.c_str () ) [0] ) FAIL ( "a suspended company has no status label" );
        if ( ok && company->GetSharePrice () >= before ) FAIL ( "the share price did not fall (%d -> %d)", before, company->GetSharePrice () );
        if ( ok && RiContractHiringWeight ( name.c_str () ) != 0 ) FAIL ( "a suspended company is still hiring" );

        // The board never offers work from a company that cannot trade.
        for ( int i = 0; ok && i < 200; ++i ) {
            int type = MISSION_STEALFILE;
            Company *employer = WorldGenerator::GetRandomCompany ();
            RiContractShapeOffer ( &type, &employer );
            if ( !employer || !RiMarketCanTrade ( employer->name ) ) FAIL ( "a company that cannot trade was picked as employer" );
            if ( type < MISSION_STEALFILE || type > MISSION_REMOVEUSER ) FAIL ( "shaped mission type %d is out of range", type );
        }
    }

    // B4: world events, encounters and mysteries on the same soaked world.
    if ( ok ) {
        std::string eventsReport;
        if ( !RiWorldEventsSelfTest ( eventsReport ) ) FAIL ( "world events: %s", eventsReport.c_str () );
    }

    // The monitor screen, on a market with suspended and delisted companies in it.
    if ( ok ) {
        std::string monitorReport;
        if ( !RiMarketMonitorSelfTest ( monitorReport ) ) FAIL ( "%s", monitorReport.c_str () );
    }

    // RI_MARKET_DUMP=1 prints the stories the soak produced (for tuning the news flow).
    if ( getenv ( "RI_MARKET_DUMP" ) )
        for ( int i = cu->news.Size () - newsBefore - 1; i >= 0; --i )
            printf ( "[market] %s | %s\n", cu->news.GetData ( i )->date.GetShortString (), cu->news.GetData ( i )->headline.c_str () );		// ReImagined: RiString

    // Put everything back.
    while ( cu->news.Size () > newsBefore ) {
        delete cu->news.GetData ( 0 );
        cu->news.RemoveData ( 0 );
    }
    world->date.SetDate ( &saved );
    f = fopen ( snapshot, "rb" );
    bool restored = f && market.Load ( f, 1 );
    if ( f ) fclose ( f );
    remove ( snapshot );
    if ( ok && !restored ) FAIL ( "could not restore the market snapshot" );

    return ok;
}
