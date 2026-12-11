// ReImagined: the living economy inside the game (see worldecon_game.h).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>

#include "game/game.h"
#include "world/world.h"
#include "world/date.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/company/news.h"

#include "reimagined/bot/bot.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/notifyregistry.h"
#include "reimagined/core/notifyschedule.h"
#include "reimagined/core/saveext.h"
#include "reimagined/localization/localization.h"
#include "reimagined/market/market.h"
#include "reimagined/market/market_game.h"
#include "reimagined/market/market_ids.h"
#include "reimagined/market/trading_game.h"
#include "reimagined/worldecon/worldecon_game.h"
#include "reimagined/worldecon/worldecon_ids.h"

#include "mmgr.h"

static bool GameUp ()
{
    return game && game->GetWorld () && game->GetWorld ()->GetPlayer ();
}

void RiWorldEconInstall ()
{
    RiMarketGet ().hiringHook = RiWorldEconHiringHook;
}

// === News ===================================================================

static void Report ( const RiEcoEvent &e )
{
    const char *sector = RiMarket::SectorName ( e.sector >= 0 ? e.sector : 0 );
    char head [160], body [512];
    switch ( e.type ) {
        case RI_ECOEV_CRUNCH:
            UtFormat ( head, sizeof ( head ), UT ( "reimagined.worldecon.news_crunch_head", "{1} burns through its cash reserves" ), e.company.c_str () );
            UtFormat ( body, sizeof ( body ), UT ( "reimagined.worldecon.news_crunch_body", "Analysts say {1} has only about {2} months of cash left. Suppliers are asking for payment up front and new projects have been put on hold." ),
                       e.company.c_str (), UtArg ( (int) e.value ) );
            RiMarketPostNews ( RI_NEWS_MARKET_COMPANY, e.company.c_str (), head, body );
            break;
        case RI_ECOEV_RECOVERED:
            UtFormat ( head, sizeof ( head ), UT ( "reimagined.worldecon.news_recovered_head", "{1} rebuilds its cash position" ), e.company.c_str () );
            UtFormat ( body, sizeof ( body ), UT ( "reimagined.worldecon.news_recovered_body", "{1} says it is out of the danger zone and is hiring contractors again." ), e.company.c_str () );
            RiMarketPostNews ( RI_NEWS_MARKET_COMPANY, e.company.c_str (), head, body );
            break;
        case RI_ECOEV_SECTOR_BOOM:
            UtFormat ( head, sizeof ( head ), UT ( "reimagined.worldecon.news_boom_head", "Cash-rich {1} sector goes shopping" ), sector );
            UtFormat ( body, sizeof ( body ), UT ( "reimagined.worldecon.news_boom_body", "More than half the listed {1} companies are sitting on large cash piles. Expect more contracts and more takeover talk." ), sector );
            RiMarketPostNews ( RI_NEWS_MARKET_COMPANY, NULL, head, body );
            break;
        case RI_ECOEV_SECTOR_SLUMP:
            UtFormat ( head, sizeof ( head ), UT ( "reimagined.worldecon.news_slump_head", "{1} sector short of cash" ), sector );
            UtFormat ( body, sizeof ( body ), UT ( "reimagined.worldecon.news_slump_body", "A growing number of {1} companies are close to running out of money. Bankers are turning down loans." ), sector );
            RiMarketPostNews ( RI_NEWS_MARKET_COMPANY, NULL, head, body );
            break;
        default: break;
    }
}

// === Tick ===================================================================

void RiWorldEconTick ()
{
    if ( !GameUp () ) return;
    RiWorldEconInstall ();
    RiMarketTick ();
    RiMarket &market = RiMarketGet ();
    if ( !market.IsSeeded () ) return;
    RiWorldEcon &econ = RiWorldEconGet ();
    econ.Tick ( market, RiMarketHourNow () );
    std::vector<RiEcoEvent> events;
    econ.PollEvents ( events );
    for ( size_t i = 0; i < events.size (); ++i ) Report ( events [i] );
}

RI_REGISTER_NOTIFICATION ( RI_NOTIFY_WORLDECON_TICK, "Living economy", RiWorldEconTick, 60 );

// === Hooks ==================================================================

void RiWorldEconPlayerSpent ( int flow, int credits, const char *company, int sector )
{
    RiMarket &market = RiMarketGet ();
    if ( !market.IsSeeded () ) return;
    RiWorldEconGet ().PlayerSpent ( market, flow, credits, company, sector );
}

int RiWorldEconAuthorise ( const char *company, int wanted, int flow )
{
    RiMarket &market = RiMarketGet ();
    if ( !market.IsSeeded () ) return wanted;
    return RiWorldEconGet ().Authorise ( market, company, wanted, flow );
}

void RiWorldEconContractPaid ( const char *company, int credits )
{
    RiMarket &market = RiMarketGet ();
    if ( !market.IsSeeded () ) return;
    RiWorldEconGet ().Record ( market, company, credits, RI_ECO_PAY_CONTRACT );
}

double RiWorldEconPayFactor ( const char *company )
{
    const RiMktCompany *c = RiMarketGet ().Find ( company );
    return c ? RiWorldEconGet ().PayFactor ( *c ) : 1.0;
}

void RiWorldEconEscrow ( const char *company, int credits )
{
    RiWorldEconGet ().EscrowContract ( company, credits );
}

// === Save ===================================================================

static void Save ( FILE *f ) { RiWorldEconGet ().Save ( f ); }
static bool Load ( FILE *f, int version ) { return RiWorldEconGet ().Load ( f, version ); }
static void Reset () { RiWorldEconGet ().Reset (); RiWorldEconInstall (); RiNotifyRequestEnsure (); }
static bool ShouldSave () { return RiWorldEconGet ().LastHour () != 0; }
static RiSaveExtRegistrar g_reg ( "WE.state", 1, Save, Load, Reset, ShouldSave );

// === Bot commands: `econ` and `stock` ========================================

static std::string F ( const char *fmt, ... )
{
    char b [1024];
    va_list ap; va_start ( ap, fmt ); vsnprintf ( b, sizeof ( b ), fmt, ap ); va_end ( ap );
    return b;
}

static std::vector<std::string> Words ( const std::string &s )
{
    std::vector<std::string> w;
    size_t i = 0;
    while ( i < s.size () ) {
        while ( i < s.size () && s [i] == ' ' ) ++i;
        size_t j = i;
        while ( j < s.size () && s [j] != ' ' ) ++j;
        if ( j > i ) w.push_back ( s.substr ( i, j - i ) );
        i = j;
    }
    return w;
}

static std::string Join ( const std::vector<std::string> &w, size_t from, size_t to )
{
    std::string out;
    for ( size_t i = from; i < to && i < w.size (); ++i ) { if ( !out.empty () ) out += " "; out += w [i]; }
    return out;
}

static const char *FlowName ( int f )
{
    static const char *names [RI_ECO_FLOW_COUNT] = { "bill", "fee", "spend", "contract", "ransom", "buyback", "other" };
    return f >= 0 && f < RI_ECO_FLOW_COUNT ? names [f] : "?";
}

static int FlowByName ( const std::string &s )
{
    for ( int i = 0; i < RI_ECO_FLOW_COUNT; ++i ) if ( s == FlowName ( i ) ) return i;
    return -1;
}

static const char *StressName ( int s ) { return s == RI_ECO_CRUNCH ? "crunch" : ( s == RI_ECO_TIGHT ? "tight" : "flush" ); }

static std::string Summary ()
{
    RiMarket &m = RiMarketGet ();
    RiWorldEcon &e = RiWorldEconGet ();
    int st [3]; e.StressCounts ( m, st );
    std::string out = F ( "hour=%lld market_hour=%lld seeded=%d companies=%d trading=%d\n", (long long) RiMarketHourNow (), (long long) m.LastHour (), m.IsSeeded () ? 1 : 0, m.NumCompanies (), m.NumTrading () );
    out += F ( "index=%.2f day_change=%+.2f%% mood=%d regime=%d panic=%.2f notoriety=%.1f\n", m.Index (), m.IndexDayChangePct (), m.Mood (), m.Regime (), m.Panic (), m.Notoriety () );
    out += F ( "treasury_total=%.0f flush=%d tight=%d crunch=%d\n", e.TotalCash ( m ), st [0], st [1], st [2] );
    const RiEcoTotals &t = e.Totals ();
    out += F ( "player_out=%lld player_in=%lld refused=%lld\n", (long long) t.PlayerOut (), (long long) t.PlayerIn (), (long long) t.refused );
    for ( int i = 0; i < RI_ECO_FLOW_COUNT; ++i ) out += F ( "flow.%s=%lld\n", FlowName ( i ), (long long) t.flow [i] );
    return out;
}

bool RiWorldEconCompanyInfo ( int index, RiEconCompanyInfo &out )
{
    out = RiEconCompanyInfo ();
    RiMarket &m = RiMarketGet ();
    const RiMktCompany *c = index >= 0 && index < m.NumCompanies () ? m.GetCompany ( index ) : NULL;
    if ( !c ) return false;
    RiWorldEcon &e = RiWorldEconGet ();
    out.name = c->name; out.sector = RiMarket::SectorName ( c->sector ); out.life = RiMarket::LifestyleName ( c->life ); out.stress = StressName ( e.Stress ( *c ) );
    out.price = c->price; out.dayChangePct = c->DayChangePct (); out.runway = c->runway; out.cash = e.Cash ( *c ); out.budget = e.ContractBudget ( c->name.c_str () );
    out.hiring = e.HiringFactor ( *c ); out.pay = e.PayFactor ( *c ); out.standing = c->standing; out.rating = c->rating;
    out.trading = c->IsTrading ();
    out.owned = RiTradeSharesOwned ( c->name.c_str () );
    return true;
}

static int CompanyIndex ( const RiMktCompany &c )
{
    RiMarket &m = RiMarketGet ();
    for ( int i = 0; i < m.NumCompanies (); ++i ) if ( m.GetCompany ( i ) == &c ) return i;
    return -1;
}

static std::string CompanyLine ( const RiMktCompany &c )
{
    RiEconCompanyInfo i;
    RiWorldEconCompanyInfo ( CompanyIndex ( c ), i );
    return F ( "%s|sector=%s|price=%.2f|day=%+.2f%%|life=%s|runway=%.1f|cash=%.0f|budget=%.0f|hiring=%.2f|pay=%.2f|stress=%s|rating=%d|standing=%.0f",
               i.name.c_str (), i.sector.c_str (), i.price, i.dayChangePct, i.life.c_str (), i.runway,
               i.cash, i.budget, i.hiring, i.pay, i.stress.c_str (), i.rating, i.standing );
}

static std::string List ( int n )
{
    RiMarket &m = RiMarketGet ();
    std::string out;
    for ( int i = 0; i < m.NumCompanies () && i < n; ++i ) out += CompanyLine ( *m.GetCompany ( i ) ) + "\n";
    return out;
}

bool RiWorldEconNews ( int max, std::vector<RiEconNewsItem> &out )
{
    out.clear ();
    CompanyUplink *cu = game && game->GetWorld () ? (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) : NULL;
    if ( !cu ) return false;
    int total = cu->news.Size ();
    for ( int i = 0; i < total && (int) out.size () < max; ++i ) {                // CreateNews puts the newest first
        News *ne = cu->news.GetData ( i );
        if ( !ne ) continue;
        RiEconNewsItem it;
        it.index = i; it.type = ne->NEWSTYPE; it.date = ne->date.GetShortString (); it.headline = ne->headline;
        it.details = ne->GetDetails () ? ne->GetDetails () : ""; it.company = ne->data1;
        out.push_back ( it );
    }
    return true;
}

static std::string NewsList ( int n )
{
    std::vector<RiEconNewsItem> items;
    if ( !RiWorldEconNews ( n, items ) ) return "error: no Uplink company";
    std::string out;
    for ( size_t i = 0; i < items.size (); ++i )
        out += F ( "%d|%s|%s|type=%d|%s\n", items [i].index, items [i].date.c_str (), items [i].headline.c_str (), items [i].type, items [i].company.c_str () );
    return out;
}

static std::string Contracts ( int n )
{
    CompanyUplink *cu = game && game->GetWorld () ? (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" ) : NULL;
    if ( !cu ) return "error: no Uplink company";
    RiMarket &m = RiMarketGet ();
    RiWorldEcon &e = RiWorldEconGet ();
    std::string out;
    int shown = 0;
    for ( int i = 0; i < cu->missions.Size () && shown < n; ++i ) {
        Mission *ms = cu->missions.GetData ( i );
        if ( !ms ) continue;
        const RiMktCompany *c = m.Find ( ms->employer );
        out += F ( "%d|%s|type=%d|pay=%d|budget=%.0f|hiring=%.2f|stress=%s\n", i, ms->employer.c_str (), ms->TYPE, ms->payment,		// ReImagined: RiString
                   e.ContractBudget ( ms->employer ), c ? e.HiringFactor ( *c ) : 1.0, c ? StressName ( e.Stress ( *c ) ) : "n/a" );
        ++shown;
    }
    if ( out.empty () ) out = "no contracts on the board\n";
    return out;
}

// The days a bot step skips are days a player would have played: pay each fine the agent can afford, as a
// player does from the bank (the balance playtest does the same). Left unpaid, a fine from a backtrace or a
// trace disavows the agent halfway through a long step and every later bot scenario sees no game.
static int PayFines ()
{
    Player *pl = game->GetWorld ()->GetPlayer ();
    LList <Mission *> &l = pl->missions;
    int paid = 0;
    for ( int i = l.Size () - 1; i >= 0; --i ) {
        Mission *m = l.ValidIndex ( i ) ? l.GetData ( i ) : NULL;
        if ( !m || m->TYPE != MISSION_PAYFINE ) continue;
        int amount = m->completionC ? atoi ( m->completionC ) : 0;
        if ( amount <= 0 || amount > pl->GetBalance () ) continue;
        pl->ChangeBalance ( -amount, (char *) "fine" );
        l.RemoveData ( i );
        delete m;
        ++paid;
    }
    return paid;
}

static std::string Step ( int hours )
{
    if ( hours < 1 || hours > 24 * 60 ) return "error: hours 1..1440";
    if ( game->GameSpeed () == GAMESPEED_GAMEOVER ) return "error: game over\n";
    World *world = game->GetWorld ();
    int fines = 0;
    // ReImagined: the clock moves only by the steps below. With it running, World::Update advanced it by real time as well, and
    // while the game is paused (a trace scenario or a dialog paused it) Date::Update aborted: "Unrecognised Game Speed"
    world->date.DeActivate ();
    for ( int h = 0; h < hours; ++h ) {
        fines += PayFines ();
        for ( int k = 0; k < 6; ++k ) {
            world->date.AdvanceMinute ( 10 );
            world->Update ();
            RiRunTicks ();
            // the agent can still lose the game (arrested, gateway seized): stop there, never simulate on
            if ( game->GameSpeed () == GAMESPEED_GAMEOVER || !GameUp () ) {
                world->date.Activate ();
                return F ( "error: game over after %d hours (%s)\n", h, world->date.GetLongString () );
            }
        }
    }
    world->date.Activate ();
    RiWorldEconTick ();
    return F ( "advanced %d hours; now %s; fines paid %d\n", hours, world->date.GetLongString (), fines );
}

static std::string BotEcon ( const std::string &args )
{
    if ( !GameUp () ) return "error: no game running";
    std::vector<std::string> w = Words ( args );
    std::string sub = w.empty () ? "summary" : w [0];
    int num = w.size () > 1 ? atoi ( w [1].c_str () ) : 0;
    RiWorldEconTick ();                                     // reads are always current
    if ( sub == "summary" ) return Summary ();
    if ( sub == "list" )    return List ( num > 0 ? num : 20 );
    if ( sub == "news" )    return NewsList ( num > 0 ? num : 10 );
    if ( sub == "contracts" ) return Contracts ( num > 0 ? num : 20 );
    if ( sub == "step" )    return Step ( num > 0 ? num : 24 );
    if ( sub == "company" ) {
        const RiMktCompany *c = RiMarketGet ().Find ( Join ( w, 1, w.size () ).c_str () );
        return c ? CompanyLine ( *c ) + "\n" : "error: unknown company";
    }
    if ( sub == "events" ) {
        RiMarket &m = RiMarketGet ();
        return F ( "mood=%d regime=%d panic=%.2f index=%.2f\n", m.Mood (), m.Regime (), m.Panic (), m.Index () );
    }
    if ( sub == "pay" && w.size () >= 4 ) {                 // econ pay <company words> <amount> <flow>: a company pays the player
        int flow = FlowByName ( w.back () );
        int amount = atoi ( w [w.size () - 2].c_str () );
        if ( flow < RI_ECO_PAY_CONTRACT || amount <= 0 ) return "error: econ pay <company> <amount> contract|ransom|buyback|other";
        std::string company = Join ( w, 1, w.size () - 2 );
        int got = RiWorldEconAuthorise ( company.c_str (), amount, flow );
        game->GetWorld ()->GetPlayer ()->ChangeBalance ( got, (char *) "Economy test payment" );
        return F ( "asked=%d paid=%d balance=%d\n", amount, got, game->GetWorld ()->GetPlayer ()->GetBalance () );
    }
    if ( sub == "spend" && w.size () >= 3 ) {               // econ spend <amount> bill|fee|spend [company words]
        int amount = atoi ( w [1].c_str () );
        int flow = FlowByName ( w [2] );
        if ( flow < 0 || flow > RI_ECO_SINK_OTHER || amount <= 0 ) return "error: econ spend <amount> bill|fee|spend [company]";
        std::string company = Join ( w, 3, w.size () );
        game->GetWorld ()->GetPlayer ()->ChangeBalance ( -amount, (char *) "Economy test spending" );
        RiWorldEconPlayerSpent ( flow, amount, company.empty () ? NULL : company.c_str () );
        return F ( "spent=%d balance=%d\n", amount, game->GetWorld ()->GetPlayer ()->GetBalance () );
    }
    return "econ summary|list [n]|company <name>|news [n]|contracts [n]|step <hours>|pay <company> <amount> <flow>|spend <amount> <flow> [company]|events";
}

void RiWorldEconPortfolio ( std::vector<RiStockHolding> &out )
{
    out.clear ();
    if ( !GameUp () ) return;
    Player *player = game->GetWorld ()->GetPlayer ();
    RiMarket &m = RiMarketGet ();
    for ( int i = 0; i < m.NumCompanies (); ++i ) {
        const RiMktCompany *c = m.GetCompany ( i );
        int owned = player->NumSharesOwned ( (char *) c->name.c_str () );
        if ( owned <= 0 ) continue;
        RiStockHolding h;
        h.company = c->name; h.shares = owned; h.price = c->price; h.paid = player->SharesPricePaid ( (char *) c->name.c_str () );
        out.push_back ( h );
    }
}

int RiWorldEconTrade ( const char *company, int qty, RiStockTradeInfo &info )
{
    info = RiStockTradeInfo ();
    if ( !GameUp () ) return RI_STOCK_NO_GAME;
    Player *player = game->GetWorld ()->GetPlayer ();
    info.balanceBefore = info.balance = player->GetBalance ();
    const RiMktCompany *c = company ? RiMarketGet ().Find ( company ) : NULL;
    if ( !c ) return RI_STOCK_UNKNOWN_COMPANY;
    std::string name = c->name;                     // RiTradeShares can move the price; no pointer kept across it
    int before = RiTradeSharesOwned ( name.c_str () );
    info.owned = before;
    if ( qty == 0 ) return RI_STOCK_BAD_QTY;
    if ( qty < 0 && before <= 0 ) return RI_STOCK_NO_SHARES;
    info.trade = RiTradeShares ( name.c_str (), qty );
    info.balance = player->GetBalance ();
    info.owned = RiTradeSharesOwned ( name.c_str () );
    info.qty = info.owned - before;
    return info.trade == RI_TRADE_OK ? RI_STOCK_OK : RI_STOCK_REFUSED;
}

static std::string BotStock ( const std::string &args )
{
    if ( !GameUp () ) return "error: no game running";
    RiWorldEconTick ();
    std::vector<std::string> w = Words ( args );
    if ( w.empty () ) return "stock quote <company>|buy <company> <qty>|sell <company> <qty>|portfolio|max <company>";
    const std::string &sub = w [0];
    RiMarket &m = RiMarketGet ();
    if ( sub == "portfolio" ) {
        std::vector<RiStockHolding> h;
        RiWorldEconPortfolio ( h );
        std::string out;
        for ( size_t i = 0; i < h.size (); ++i )
            out += F ( "%s|shares=%d|price=%.2f|value=%.0f|paid=%d\n", h [i].company.c_str (), h [i].shares, h [i].price, h [i].shares * h [i].price, h [i].paid );
        return out.empty () ? "no shares\n" : out;
    }
    if ( w.size () < 2 ) return "error: company missing";
    if ( sub == "quote" || sub == "max" ) {
        std::string name = Join ( w, 1, w.size () );
        const RiMktCompany *c = m.Find ( name.c_str () );
        if ( !c ) return "error: unknown company";
        if ( sub == "max" ) return F ( "max_affordable=%d owned=%d\n", RiTradeMaxSharesAffordable ( name.c_str () ), RiTradeSharesOwned ( name.c_str () ) );
        return CompanyLine ( *c ) + F ( "|trading=%d|owned=%d\n", c->IsTrading () ? 1 : 0, RiTradeSharesOwned ( name.c_str () ) );
    }
    if ( ( sub == "buy" || sub == "sell" ) && w.size () >= 3 ) {
        int qty = atoi ( w.back ().c_str () );
        std::string name = Join ( w, 1, w.size () - 1 );
        if ( qty <= 0 || !m.Find ( name.c_str () ) ) return "error: stock buy|sell <company> <qty>";
        RiStockTradeInfo t;
        int r = RiWorldEconTrade ( name.c_str (), sub == "buy" ? qty : -qty, t );
        int trade = r == RI_STOCK_NO_SHARES ? RI_TRADE_BAD_ORDER : t.trade;              // as RiTradeShares answers a sale of nothing
        return F ( "result=%s balance=%d change=%d owned=%d\n", RiTradeResultText ( trade ), t.balance, t.balance - t.balanceBefore, t.owned );
    }
    return "error: unknown stock command";
}

std::string RiWorldEconBot ( const char *command, const std::string &args )
{
    return strcmp ( command, "stock" ) == 0 ? BotStock ( args ) : BotEcon ( args );
}

struct EconBotRegistrar { EconBotRegistrar () { RiBotRegisterCommand ( "econ", BotEcon ); RiBotRegisterCommand ( "stock", BotStock ); } };
static EconBotRegistrar g_econBot;
