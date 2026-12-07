/*

  ReImagined: the living market inside the game (tasks B5 + B4).

  market.h is the simulation; this is everything that touches the World:
  listing the world's companies, the hourly tick, live prices for
  Company::GetSharePrice, news stories, dividends, liquidation consequences,
  the hooks called by the news/consequence generators, and the save block.

  Design: docs/reimagined/MARKET.md

  */

#ifndef _included_reimagined_market_game_h
#define _included_reimagined_market_game_h

#include <string>

class Computer;
class AccessLog;
class Person;
class Mission;
class Company;
struct RiMarketEvent;


// --- Prices for the vanilla Company class and screens -------------------------

// False when the company is not listed on the living market (vanilla price applies).
// A suspended company reports its last traded price; a delisted one reports 0.
bool RiMarketLivePrice ( const char *company, int *price );
bool RiMarketDayChange ( const char *company, int *percent );

// False while trading is suspended or after delisting (Buy/Sell must refuse).
// True for companies the market does not know.
bool RiMarketCanTrade ( const char *company );

// Short status for lists: "" when trading normally, otherwise a translated
// word such as "SUSPENDED" or "DELISTED".
const char *RiMarketStatusLabel ( const char *company );


// --- Hooks from the generators (who did what to whom) -------------------------

void RiMarketOnComputerHacked    ( Computer *comp, AccessLog *al );             // break-in noticed
void RiMarketOnComputerDestroyed ( Computer *comp, bool filesdeleted );
void RiMarketOnAllFilesStolen    ( Computer *comp, Mission *mission, Person *thief );
void RiMarketOnAllFilesDeleted   ( Computer *comp );
void RiMarketOnArrested          ( Person *person );
void RiMarketOnCaughtHacking     ( Person *person, Computer *comp );            // publicly tied to the hack
void RiMarketOnMissionCompleted  ( Mission *mission, Person *person );

// While suspended (a counter: true adds one, false takes one off) the hooks above do nothing. For checks
// that call a generator several times on purpose and undo it (news text-parity, newstext_parity.cpp).
void RiMarketSuspendHooks ( bool suspend );


// --- News -----------------------------------------------------------------------

// Posts a story on the Uplink news server. newstype is one of RI_NEWS_* (market_ids.h);
// company may be NULL. The headline is cut to fit.
void RiMarketPostNews ( int newstype, const char *company, const std::string &headline, const std::string &body );


// --- Time ---------------------------------------------------------------------

// Whole game hours since year 0 of the game calendar (30-day months).
long long RiMarketHourNow ();

// Runs the market up to the current game hour. Called by the hourly
// notification; safe to call at any time.
void RiMarketTick ();


// --- Listeners (C1, Script Daemon, achievements ...) --------------------------

typedef void (*RiMarketListener) ( const RiMarketEvent &event );
void RiMarketSubscribe ( RiMarketListener listener );


#endif
