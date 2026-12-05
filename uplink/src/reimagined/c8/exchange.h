/*

  ReImagined (C8): the Exchange on Uplink Internal Services. Buys and sells
  zero-day exploits and user databases; other features can add goods the
  player holds (e.g. pentest findings) with a provider:

      static void ListVulns ( std::vector<RiExchangeGood> &out ) { ... base prices ... }
      static bool SellVuln  ( const std::string &id, int price )  { remove the file, side effects; return true; }
      RI_REGISTER_EXCHANGE_GOODS ( "PENTEST.vulns", ListVulns, SellVuln );

  RiExchangeGood::price is the provider's base price; the exchange applies the
  C6 knob c8_market_price and the New Game+ scale and shows the result. After
  sell returns true the exchange credits the player and books the money as
  dirty (RiDirtyIncome), so providers must not do either.

  See docs/reimagined/design/C8_UNDERGROUND.md section 4.

  */

#ifndef _included_reimagined_exchange_h
#define _included_reimagined_exchange_h

#include <string>
#include <vector>

#include "reimagined/core/ids.h"

class Computer;

#define SCREEN_RI_C8_EXCHANGE   ( RI_REMOTESCREEN_FIRST ( RI_SLOT_C8 ) + 0 )

struct RiExchangeGood
{
    std::string id;         // unique within the provider
    std::string label;      // shown in the list
    int         price;      // base price in credits (before knob and NG+)
};

typedef void (*RiExchangeListFn) ( std::vector<RiExchangeGood> &out );
typedef bool (*RiExchangeSellFn) ( const std::string &id, int price );

bool RiExchangeAddGoodsProvider ( const char *name, RiExchangeListFn list, RiExchangeSellFn sell );

struct RiExchangeProviderRegistrar
{
    RiExchangeProviderRegistrar ( const char *name, RiExchangeListFn list, RiExchangeSellFn sell )
    {   RiExchangeAddGoodsProvider ( name, list, sell );   }
};
#define RI_EXCHANGE_CAT2(a, b) a##b
#define RI_EXCHANGE_CAT(a, b) RI_EXCHANGE_CAT2(a, b)
#define RI_REGISTER_EXCHANGE_GOODS(name, list, sell) \
    static RiExchangeProviderRegistrar RI_EXCHANGE_CAT(ri_exchange_goods_, __LINE__) ( name, list, sell )


// ---- for the screen and the smoke test ----------------------------------------------------

struct RiExchangeOffer          // something the exchange sells today
{
    std::string label;
    std::string title;          // file it puts in memory
    int  kind;                  // RI_EXPLOIT_* or -1 (user DB)
    int  level;                 // exploit level or DB size
    int  ask;
    bool sold;
};

struct RiExchangeHolding        // something the player could sell
{
    std::string label;
    int  bid;
    int  provider;              // -1 = exchange's own goods (exploit or user DB)
    std::string id;             // provider id, or the file title
    float version;
};

void RiExchangeOffers   ( std::vector<RiExchangeOffer> &out );
void RiExchangeHoldings ( std::vector<RiExchangeHolding> &out );

// Return a line for the screen. ok tells whether it happened.
std::string RiExchangeBuy  ( int offerIndex, bool *ok = NULL );
std::string RiExchangeSell ( const RiExchangeHolding &h, bool *ok = NULL );

// Puts the Exchange on the black market server (profiles with contract hubs, screen 10) or
// on the Uplink Internal Services menu (older profiles). Idempotent; called on every
// connection. Returns the screen index on that computer, or -1.
int RiExchangeInstall ();
Computer *RiExchangeComputer ();     // where it lives, NULL if nowhere yet

#endif
