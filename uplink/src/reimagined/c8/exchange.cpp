// ReImagined (C8): the Exchange, game side (stock, buying, selling, menu install). See exchange.h.

#include <stdio.h>
#include <string.h>

#include <algorithm>
#include <set>
#include <string>
#include <vector>

#include "game/game.h"
#include "game/data/data.h"
#include "app/serialise.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/computer/computerscreen/genericscreen.h"

#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/menuscreen.h"

#include "reimagined/c8/c8_game.h"
#include "reimagined/c8/dirtymoney.h"
#include "reimagined/c8/exchange.h"
#include "reimagined/c8/stuffing.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"
#include "reimagined/difficulty/difficulty.h"
#include "reimagined/heat/heat.h"
#include "reimagined/localization/localization.h"
#include "reimagined/market/market_game.h"
#include "reimagined/missions/hubs.h"
#include "reimagined/ngplus/ngplus.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/world/worldstate.h"

#include "mmgr.h"

// ---- providers ----------------------------------------------------------------------------

namespace {

struct Provider
{
    std::string name;
    RiExchangeListFn list;
    RiExchangeSellFn sell;
};

std::vector<Provider> &Providers ()
{
    static std::vector<Provider> p;
    return p;
}

// Today's purchases (saved, block "C8.exchange")
long long g_day = -1;
std::set<int> g_sold;

bool Excluded ( const char *company )
{
    return !company || !company [0] || strcmp ( company, "Uplink" ) == 0 || strcmp ( company, "Player" ) == 0 ||
           strcmp ( company, "Government" ) == 0;
}

int PlayerRating ()
{
    return RiC8GameUp () ? game->GetWorld ()->GetPlayer ()->rating.uplinkrating : 0;
}

double Knob () { return RiDiff ( "c8_market_price" ); }

int Ask ( double list, double noise )
{
    return RiExchangeAsk ( list, noise, RiWorldMarketMood (), Knob (), RiNgLevel () );
}

// Companies whose user DBs the exchange can offer: those with an internal services machine, sorted.
void DbCandidates ( std::vector<std::string> &out )
{
    out.clear ();
    std::set<std::string> names;
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i ) {
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( c && c->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && !Excluded ( c->companyname ) && !RiWorldCompanyIsDefunct ( c->companyname ) )
            names.insert ( c->companyname.str () );
    }
    delete comps;
    out.assign ( names.begin (), names.end () );
}

void NewDayCheck ()
{
    long long day = RiC8DayNow ();
    if ( day != g_day ) { g_day = day; g_sold.clear (); }
}

std::string Money ( long long c )
{
    char raw [32], out [48];
    snprintf ( raw, sizeof ( raw ), "%lld", c < 0 ? -c : c );
    int len = (int) strlen ( raw ), o = 0;
    for ( int i = 0; i < len; ++i ) {
        if ( i > 0 && ( len - i ) % 3 == 0 ) out [o++] = ',';
        out [o++] = raw [i];
    }
    out [o] = '\0';
    return std::string ( c < 0 ? "-" : "" ) + out + "c";
}

std::string ExploitLabel ( int kind, int level )
{
    static const char *keys [RI_EXPLOIT_KINDS] = { "proxy", "firewall", "monitor", "login", "lock" };
    static const char *names [RI_EXPLOIT_KINDS] = { "Proxy zero-day", "Firewall zero-day", "Monitor zero-day", "Login zero-day", "Lock zero-day" };
    char key [64], line [96];
    snprintf ( key, sizeof ( key ), "reimagined.c8.exploit_%s", keys [kind] );
    snprintf ( line, sizeof ( line ), UT ( "reimagined.c8.exploit_label", "%s, level %d" ), UT ( key, names [kind] ), level );
    return line;
}

std::string DbLabel ( const std::string &company, int size )
{
    char line [128];
    snprintf ( line, sizeof ( line ), UT ( "reimagined.c8.userdb_label", "%s user DB, %d GQ" ), company.c_str (), size );
    return line;
}

Player *ThePlayer () { return game->GetWorld ()->GetPlayer (); }

} // namespace

bool RiExchangeAddGoodsProvider ( const char *name, RiExchangeListFn list, RiExchangeSellFn sell )
{
    if ( !name || !list || !sell ) return false;
    for ( size_t i = 0; i < Providers ().size (); ++i )
        if ( Providers () [i].name == name ) { printf ( "ReImagined registry warning: exchange goods \"%s\" registered twice\n", name ); return false; }
    Provider p;
    p.name = name; p.list = list; p.sell = sell;
    Providers ().push_back ( p );
    return true;
}

// ---- valuation (shared with C7) ---------------------------------------------------------------

double RiUndergroundValuationFactor ( const char *company )
{
    if ( !company || !RiC8GameUp () ) return 1.0;
    int price = 0;
    if ( !RiMarketLivePrice ( company, &price ) || price <= 0 ) return 1.0;

    static long long cachedHour = -1;
    static double median = 0.0;
    long long hour = RiC8HourNow ();
    if ( hour != cachedHour ) {
        cachedHour = hour;
        std::vector<int> prices;
        DArray <Company *> *cs = game->GetWorld ()->companies.ConvertToDArray ();
        for ( int i = 0; i < cs->Size (); ++i ) {
            int p = 0;
            if ( cs->ValidIndex ( i ) && cs->GetData ( i ) && RiMarketLivePrice ( cs->GetData ( i )->name, &p ) && p > 0 ) prices.push_back ( p );
        }
        delete cs;
        median = 0.0;
        if ( !prices.empty () ) {
            std::sort ( prices.begin (), prices.end () );
            median = prices [prices.size () / 2];
        }
    }
    return RiValuationFactor ( price, median );
}

// ---- offers -------------------------------------------------------------------------------------

void RiExchangeOffers ( std::vector<RiExchangeOffer> &out )
{
    out.clear ();
    if ( !RiC8GameUp () ) return;
    NewDayCheck ();
    const RiC8Tuning &t = RiC8GetTuning ();
    std::vector<RiStockItem> stock;
    RiExchangeStock ( t, RiC8Salt () ^ 0xE8u, g_day, PlayerRating (), stock );
    std::vector<std::string> companies;
    DbCandidates ( companies );

    for ( size_t i = 0; i < stock.size (); ++i ) {
        const RiStockItem &s = stock [i];
        RiExchangeOffer o;
        o.kind = s.kind;
        o.level = s.level;
        o.sold = g_sold.count ( (int) i ) > 0;
        if ( s.kind >= 0 ) {
            o.label = ExploitLabel ( s.kind, s.level );
            o.title = RiExploitProgram ( s.kind );
            o.ask = Ask ( RiExploitListPrice ( t, s.kind, s.level ), s.noise );
        }
        else {
            if ( companies.empty () ) continue;
            const std::string &c = companies [s.pick % companies.size ()];
            o.label = DbLabel ( c, s.level );
            o.title = RiUserDbTitle ( c.c_str (), SIZE_DATA_TITLE );
            o.ask = Ask ( RiUserDbListPrice ( t, s.level, RiUndergroundValuationFactor ( c.c_str () ) ), s.noise );
        }
        out.push_back ( o );
    }
}

std::string RiExchangeBuy ( int index, bool *ok )
{
    if ( ok ) *ok = false;
    std::vector<RiExchangeOffer> offers;
    RiExchangeOffers ( offers );
    if ( index < 0 || index >= (int) offers.size () ) return "";
    const RiExchangeOffer &o = offers [index];
    if ( o.sold ) return UT ( "reimagined.c8.x_sold", "Already sold" );

    Player *player = ThePlayer ();
    if ( player->GetBalance () < o.ask ) return UT ( "reimagined.c8.x_funds", "You cannot afford it" );

    Data *d = new Data ();
    d->SetTitle ( (char *) o.title.c_str () );
    if ( o.kind >= 0 ) d->SetDetails ( DATATYPE_PROGRAM, 1, 0, 0, (float) o.level, SOFTWARETYPE_CRACKERS );
    else               d->SetDetails ( DATATYPE_DATA, o.level, 0, 0 );
    if ( !player->gateway.databank.PutData ( d ) ) { delete d; return UT ( "reimagined.c8.x_room", "Not enough free memory" ); }

    player->ChangeBalance ( -o.ask, (char *) UT ( "reimagined.c8.x_purchase", "Purchase on the Exchange" ) );
    g_sold.insert ( index );
    RiStatAdd ( o.kind >= 0 ? "c8.exploits_bought" : "c8.dbs_bought" );
    if ( ok ) *ok = true;
    return UT ( "reimagined.c8.x_bought", "Bought. It is in your memory banks." );
}

// ---- holdings -----------------------------------------------------------------------------------

void RiExchangeHoldings ( std::vector<RiExchangeHolding> &out )
{
    out.clear ();
    if ( !RiC8GameUp () ) return;
    const RiC8Tuning &t = RiC8GetTuning ();
    DataBank &db = ThePlayer ()->gateway.databank;
    std::set<std::string> seen;
    for ( int i = 0; i < db.GetDataSize (); ++i ) {
        Data *d = db.GetDataFile ( i );
        if ( !d ) continue;
        char key [96];
        snprintf ( key, sizeof ( key ), "%s/%.1f/%d", d->title.c_str (), d->version, d->size );
        RiExchangeHolding h;
        h.provider = -1;
        h.id = d->title;
        h.version = d->version;
        int kind = d->TYPE == DATATYPE_PROGRAM ? RiExploitKindOf ( d->title ) : -1;
        std::string company;
        if ( kind >= 0 ) {
            int level = (int) ( d->version + 0.01f );
            h.label = ExploitLabel ( kind, level );
            h.bid = RiExchangeBid ( Ask ( RiExploitListPrice ( t, kind, level ), 1.0 ), t.sellExploit );
        }
        else if ( d->TYPE == DATATYPE_DATA && d->encrypted == 0 && RiUserDbCompany ( d->title, company ) ) {
            h.label = DbLabel ( company, d->size );
            h.version = (float) d->size;
            h.bid = RiExchangeBid ( Ask ( RiUserDbListPrice ( t, d->size, RiUndergroundValuationFactor ( company.c_str () ) ), 1.0 ), t.sellDb );
        }
        else continue;
        if ( seen.count ( key ) ) continue;          // one line per identical file
        seen.insert ( key );
        out.push_back ( h );
    }
    for ( size_t p = 0; p < Providers ().size (); ++p ) {
        std::vector<RiExchangeGood> goods;
        Providers () [p].list ( goods );
        for ( size_t g = 0; g < goods.size (); ++g ) {
            RiExchangeHolding h;
            h.provider = (int) p;
            h.id = goods [g].id;
            h.label = goods [g].label;
            h.version = 0;
            int bid = (int) ( goods [g].price * Knob () * ( 1.0 + 0.1 * RiNgLevel () ) / 10.0 ) * 10;
            h.bid = bid < 10 ? 10 : bid;
            out.push_back ( h );
        }
    }
}

static bool RemoveFile ( const std::string &title, float version, bool program )
{
    DataBank &db = ThePlayer ()->gateway.databank;
    for ( int i = 0; i < db.GetDataSize (); ++i ) {
        Data *d = db.GetDataFile ( i );
        if ( !d || title != d->title.str () ) continue;
        if ( program ? ( d->TYPE != DATATYPE_PROGRAM || d->version != version ) : ( d->TYPE != DATATYPE_DATA || (float) d->size != version ) ) continue;
        db.RemoveDataFile ( i );
        return true;
    }
    return false;
}

static Computer *CompanyMachine ( const char *company )
{
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    Computer *found = NULL;
    for ( int i = 0; i < comps->Size () && !found; ++i ) {
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( c && c->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && strcmp ( c->companyname, company ) == 0 ) found = c;
    }
    delete comps;
    return found;
}

std::string RiExchangeSell ( const RiExchangeHolding &h, bool *ok )
{
    if ( ok ) *ok = false;
    if ( !RiC8GameUp () || h.bid <= 0 ) return "";
    Player *player = ThePlayer ();

    if ( h.provider >= 0 ) {
        if ( h.provider >= (int) Providers ().size () || !Providers () [h.provider].sell ( h.id, h.bid ) )
            return UT ( "reimagined.c8.x_refused", "The buyer backed out" );
    }
    else {
        bool program = RiExploitKindOf ( h.id.c_str () ) >= 0;
        if ( !RemoveFile ( h.id, h.version, program ) ) return UT ( "reimagined.c8.x_gone", "You no longer have it" );
        std::string company;
        if ( !program && RiUserDbCompany ( h.id.c_str (), company ) ) {
            // A leak: the company's shares take the hit, and it knows who to blame.
            Computer *c = CompanyMachine ( company.c_str () );
            if ( c ) RiMarketOnAllFilesStolen ( c, NULL, player );
            RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_CORP, company.c_str () ).c_str (), RiC8GetTuning ().leakCorpHeat, "user DB leaked" );
            RiStatAdd ( "c8.dbs_sold" );
        }
        else RiStatAdd ( "c8.exploits_sold" );
    }

    player->ChangeBalance ( h.bid, (char *) UT ( "reimagined.c8.x_sale", "Sale on the Exchange" ) );
    RiDirtyIncome ( h.bid, "exchange" );
    if ( ok ) *ok = true;
    char line [128];
    snprintf ( line, sizeof ( line ), UT ( "reimagined.c8.x_paid", "Sold for %s (dirty money)" ), Money ( h.bid ).c_str () );
    return line;
}

// ---- the menu option -------------------------------------------------------------------------

// Profiles with contract hubs: the Exchange lives on the black market server (screen 10).
static int InstallOnBlackMarket ( Computer *bm )
{
    ComputerScreen *cs = bm->GetComputerScreen ( RI_HUB_SCREEN_EXCHANGE );
    if ( !cs ) {
        GenericScreen *gs = new GenericScreen ();
        gs->SetMainTitle ( (char *) RI_BLACKMARKET_NAME );
        gs->SetSubTitle ( (char *) UT ( "reimagined.c8.x_title", "The Exchange" ) );
        gs->SetScreenType ( SCREEN_RI_C8_EXCHANGE );
        gs->SetNextPage ( RI_HUB_SCREEN_MENU );
        bm->AddComputerScreen ( gs, RI_HUB_SCREEN_EXCHANGE );
        printf ( "C8: Exchange installed on the black market (screen %d)\n", RI_HUB_SCREEN_EXCHANGE );
    }
    else if ( cs->GetOBJECTID () != OID_GENERICSCREEN || ((GenericScreen *) cs)->SCREEN_TYPE != SCREEN_RI_C8_EXCHANGE ) {
        printf ( "C8: black market screen %d is taken by something else\n", RI_HUB_SCREEN_EXCHANGE );
        return -1;
    }
    RiBlackMarketAddService ( UT ( "reimagined.c8.x_menu_bm", "Zero-day exchange" ),
                              UT ( "reimagined.c8.x_menu_tip", "Buy and sell zero-day exploits and leaked user databases" ), RI_HUB_SCREEN_EXCHANGE );
    return RI_HUB_SCREEN_EXCHANGE;
}

int RiExchangeInstall ()
{
    if ( !game || !game->GetWorld () ) return -1;
    if ( RiHubsEnabled () ) {
        Computer *bm = RiBlackMarket ();
        return bm ? InstallOnBlackMarket ( bm ) : -1;
    }
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) IP_UPLINKINTERNALSERVICES );
    Computer *comp = vl ? vl->GetComputer () : NULL;
    if ( !comp ) return -1;

    int exchange = -1, menu = -1, swOption = -1;
    for ( int i = 0; i < comp->screens.Size (); ++i ) {
        if ( !comp->screens.ValidIndex ( i ) ) continue;
        ComputerScreen *cs = comp->screens.GetData ( i );
        if ( cs && cs->GetOBJECTID () == OID_GENERICSCREEN && ((GenericScreen *) cs)->SCREEN_TYPE == SCREEN_RI_C8_EXCHANGE ) exchange = i;
    }
    // The main menu: the menu that leads to the software shop.
    for ( int i = 0; i < comp->screens.Size () && menu < 0; ++i ) {
        if ( !comp->screens.ValidIndex ( i ) ) continue;
        ComputerScreen *cs = comp->screens.GetData ( i );
        if ( !cs || cs->GetOBJECTID () != OID_MENUSCREEN ) continue;
        MenuScreen *ms = (MenuScreen *) cs;
        for ( int o = 0; o < ms->NumOptions (); ++o ) {
            int next = ms->GetNextPage ( o );
            if ( exchange >= 0 && next == exchange ) return exchange;       // already installed
            ComputerScreen *target = comp->screens.ValidIndex ( next ) ? comp->screens.GetData ( next ) : NULL;
            if ( target && target->GetOBJECTID () == OID_GENERICSCREEN && ((GenericScreen *) target)->SCREEN_TYPE == SCREEN_SWSALESSCREEN ) {
                menu = i; swOption = o;
                break;
            }
        }
    }
    if ( menu < 0 ) return -1;

    if ( exchange < 0 ) {
        GenericScreen *gs = new GenericScreen ();
        gs->SetMainTitle ( (char *) "Uplink" );
        gs->SetSubTitle ( (char *) UT ( "reimagined.c8.x_title", "The Exchange" ) );
        gs->SetScreenType ( SCREEN_RI_C8_EXCHANGE );
        gs->SetNextPage ( menu );
        exchange = comp->AddComputerScreen ( gs );
    }
    MenuScreen *ms = (MenuScreen *) comp->screens.GetData ( menu );
    ms->AddOption ( (char *) UT ( "reimagined.c8.x_menu", "Exchange" ),
                    (char *) UT ( "reimagined.c8.x_menu_tip", "Buy and sell zero-day exploits and leaked user databases" ), exchange, 10, swOption );
    printf ( "C8: Exchange installed on Uplink Internal Services (screen %d)\n", exchange );
    return exchange;
}

// ---- save block "C8.exchange" v1 --------------------------------------------------------------

static void X_Save ( FILE *f )
{
    RiWriteI64 ( f, g_day );
    RiWriteInt ( f, (int) g_sold.size () );
    for ( std::set<int>::const_iterator it = g_sold.begin (); it != g_sold.end (); ++it ) RiWriteInt ( f, *it );
}

static bool X_Load ( FILE *f, int )
{
    int64_t day;
    int32_t n;
    if ( !RiReadI64 ( f, day ) || !RiReadCount ( f, n, 64 ) ) return false;
    std::set<int> sold;
    for ( int i = 0; i < n; ++i ) {
        int32_t v;
        if ( !RiReadInt ( f, v ) ) return false;
        sold.insert ( v );
    }
    g_day = day;
    g_sold = sold;
    return true;
}

static void X_Reset ()
{
    g_day = -1;
    g_sold.clear ();
}

static RiSaveExtRegistrar g_xReg ( "C8.exchange", 1, X_Save, X_Load, X_Reset, NULL );

Computer *RiExchangeComputer ()
{
    if ( !game || !game->GetWorld () ) return NULL;
    if ( RiHubsEnabled () ) return RiBlackMarket ();
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) IP_UPLINKINTERNALSERVICES );
    return vl ? vl->GetComputer () : NULL;
}
