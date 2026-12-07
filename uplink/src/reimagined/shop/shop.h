// ReImagined: Uplink software and hardware sales, without the remote screens.
//
// The same rules as the Purchase buttons on the Uplink software and hardware sales screens
// (swsalesscreen_interface.cpp, hwsalesscreen_interface.cpp), for the command layer
// (shop.* commands, cmd_shop.cpp), the text bot (shop, buy) and the Godot shop app.
// Costs are after the starting-city bonus (RiLocScaleI).

#ifndef _included_reimagined_shop_h
#define _included_reimagined_shop_h

#include <string>

#include "reimagined/data/rijson.h"

struct RiShopResult
{
    RiShopResult () : ok ( false ), cost ( 0 ), balance ( 0 ), version ( 0 ), swhwType ( 0 ) {}
    bool        ok;
    std::string code;           // on failure: unknown_title, no_version, no_credits, no_memory, needs_hud, owned, no_fit, ...
    std::string message;        // player-facing text (localized), as the sales screen would show it
    std::string title;
    int         cost;
    int         balance;        // after the purchase
    int         version;        // software: the 1-based version index bought
    int         swhwType;
};

// {"items":[{"title","type","versions":[{"version","data","cost","size","details"}],"owned","owned_version"}]}
RiJson RiShopSoftwareList ();
// {"items":[{"title","type","type_name","cost","size","data","details","can_buy","reason"}],"pending":[{"title","due"}]}
// type < 0: every type.
RiJson RiShopHardwareList ( int type );

// version: the 1-based position in the item's version list (0 = the first one).
RiShopResult RiShopBuySoftware ( const std::string &title, int version );
// Pays, then schedules the engineer's visit (installed later, as on the sales screen).
RiShopResult RiShopBuyHardware ( const std::string &title );

const char *RiShopHardwareTypeName ( int type );

#endif
