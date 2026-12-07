// ReImagined: Uplink hardware sales, without the remote screen.
//
// The same rules as the Purchase button on the Uplink hardware sales screen
// (hwsalesscreen_interface.cpp), for the command layer (hardware.* in cmd_shop.cpp) and the
// Godot shop app. Costs are after the starting-city bonus (RiLocScaleI). Software sales are
// the command layer's shop.list / shop.buy.

#ifndef _included_reimagined_shop_h
#define _included_reimagined_shop_h

#include <string>

#include "reimagined/data/rijson.h"

struct RiShopResult
{
    RiShopResult () : ok ( false ), cost ( 0 ), balance ( 0 ), swhwType ( 0 ) {}
    bool        ok;
    std::string code;           // on failure: not_for_sale, no_money, no_memory, owned, no_fit
    std::string message;        // player-facing text (localized), as the sales screen would show it
    std::string title;
    int         cost;
    int         balance;        // after the purchase
    int         swhwType;
};

// {"items":[{"title","type","type_name","cost","size","data","details","can_buy","reason"}],"pending":[{"title","due"}]}
// type < 0: every type.
RiJson RiShopHardwareList ( int type );

// Pays, then schedules the engineer's visit (installed later, as on the sales screen).
RiShopResult RiShopBuyHardware ( const std::string &title );

const char *RiShopHardwareTypeName ( int type );

#endif
