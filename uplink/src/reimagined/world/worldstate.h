/*

  ReImagined: world state for other features (tasks B5 -> C1, Script Daemon, ...)

  A small, stable view of what the reactive world knows: how notorious the
  player is, which companies hold a grudge, how the market feels. Backed by
  the living market (reimagined/market); nothing here needs that header.

  Typical use by C1 (rival attacks):

      int n = RiWorldNotoriety ();                      // scale attack frequency
      std::vector<std::string> who;
      RiWorldGrudges ( who, 3 );                        // who strikes back first
      RiWorldSubscribe ( OnWorldEvent );                // react to crashes, bankruptcies ...

  */

#ifndef _included_reimagined_worldstate_h
#define _included_reimagined_worldstate_h

#include <string>
#include <vector>

struct RiMarketEvent;


// How aware the world is of the player, 0 (unknown) .. 100 (infamous). Rises
// with exposed hacks and with damage that makes the news; decays slowly.
int  RiWorldNotoriety ();
void RiWorldAddNotoriety ( int amount, const char *reason = NULL );

// The player's relationship with one company. Unlisted companies report 0.
//   standing  -100 (enemy) .. 100 (trusted contractor)
//   heat      0 .. 100, how strongly it suspects the player of attacking it
int  RiWorldCompanyStanding ( const char *company );
int  RiWorldCompanyHeat     ( const char *company );
void RiWorldAdjustStanding  ( const char *company, int delta );
void RiWorldAdjustHeat      ( const char *company, int delta );

// Companies most likely to retaliate, strongest grudge first.
void RiWorldGrudges ( std::vector<std::string> &out, int max );

// False while a company is suspended or after it was liquidated (also for
// names the market does not list, e.g. the Government).
bool RiWorldCompanyIsTrading ( const char *company );
bool RiWorldCompanyIsDefunct ( const char *company );

// -100 (panic) .. 100 (euphoria).
int  RiWorldMarketMood ();

// Called for every market report: hack follow-ups, crashes, administrations,
// liquidations, takeovers ... (types in reimagined/market/market.h).
typedef void (*RiWorldEventFn) ( const RiMarketEvent &event );
void RiWorldSubscribe ( RiWorldEventFn fn );


#endif
