// ReImagined: game commands for the world around the agent (docs/reimagined/COMMANDS.md):
// game speed and saving, the gateway's hardware, the stock market and economy news, rivals and
// the trace pursuit. Reads and trades share their game path with the text bot commands
// (`econ`, `stock`: worldecon_game.h; `rivals`: rivalgoals_game.h; `trace`: pursuit_game.h).
// Watchers for game.speed and world.news; smoke mode "cmdworld".

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "eclipse.h"

#include "app/app.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/gateway.h"
#include "world/computer/gatewaydef.h"
#include "world/company/companyuplink.h"

#include "reimagined/bot/bot.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/saveext.h"
#include "reimagined/defense/defense_game.h"
#include "reimagined/defense/defense_ids.h"
#include "reimagined/hardware/hwgame.h"
#include "reimagined/hardware/hwmodel.h"
#include "reimagined/market/market.h"
#include "reimagined/market/market_game.h"
#include "reimagined/market/market_ids.h"
#include "reimagined/market/trading_game.h"
#include "reimagined/pursuit/pursuit_game.h"
#include "reimagined/rivals/rivalgoals_game.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/worldecon/worldecon_game.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

std::string Str ( const char *s ) { return s ? s : ""; }
RiJson Num ( double v ) { return RiJson::Num ( v ); }

// ---- game.speed, game.save ----

const char *SpeedName ( int speed )
{
    switch ( speed ) {
        case GAMESPEED_GAMEOVER: return "gameover";
        case GAMESPEED_PAUSED:   return "paused";
        case GAMESPEED_NORMAL:   return "normal";
        case GAMESPEED_FAST:     return "fast";
        case GAMESPEED_MEGAFAST: return "megafast";
        case GAMESPEED_OHMYGOD:  return "ohmygod";
    }
    return "unknown";
}

#ifdef CHEATMODES_ENABLED
const int MAX_SPEED = GAMESPEED_OHMYGOD;            // the HUD shows a fifth speed button
#else
const int MAX_SPEED = GAMESPEED_MEGAFAST;
#endif

// What the HUD speed buttons (HUDInterface::SpeedButtonClick) and the ZephyrOS menu-bar control do.
void SetSpeed ( int speed )
{
    game->SetGameSpeed ( speed );
    for ( int k = 0; k <= MAX_SPEED; ++k ) {
        char name [32];
        snprintf ( name, sizeof ( name ), "hud_speed %d", k );
        EclDirtyButton ( name );
    }
}

void SpeedJson ( RiJson &r )
{
    int speed = game->GameSpeed ();
    RiJson speeds = RiJson::Array ();
    for ( int k = GAMESPEED_PAUSED; k <= MAX_SPEED; ++k ) speeds.Push ( RiJson::Str ( SpeedName ( k ) ) );
    r.Set ( "speed", Num ( speed ) ).Set ( "name", RiJson::Str ( SpeedName ( speed ) ) ).Set ( "max", Num ( MAX_SPEED ) ).Set ( "speeds", speeds );
}

void WorldWatch ();
void NoteSpeed ( int speed );

bool Cmd_GameSpeed ( const RiJson &args, RiCmdReply &reply )
{
    int previous = game->GameSpeed ();
    if ( args.Get ( "speed" ) ) {
        int speed = args.GetInt ( "speed", -99 );
        char why [96];
        snprintf ( why, sizeof ( why ), "speed must be %d..%d", GAMESPEED_PAUSED, MAX_SPEED );
        if ( speed < GAMESPEED_PAUSED || speed > MAX_SPEED ) return reply.Fail ( "bad_speed", why );
        WorldWatch ();                                  // report what changed before, then this change at once
        SetSpeed ( speed );
        if ( speed != previous ) {
            RiEventEmit ( "game.speed", RiJson::Object ().Set ( "speed", Num ( speed ) ).Set ( "name", RiJson::Str ( SpeedName ( speed ) ) ).Set ( "previous", Num ( previous ) ) );
            NoteSpeed ( speed );
        }
    }
    SpeedJson ( reply.result );
    reply.result.Set ( "previous", Num ( previous ) );
    return true;
}
RI_REGISTER_COMMAND ( "game.speed", Cmd_GameSpeed, "speed:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Read or set the game speed (0 paused, 1 normal, 2 fast, 3 megafast) like the HUD speed buttons" );

long FileBytes ( const std::string &path )
{
    FILE *f = fopen ( path.c_str (), "rb" );
    if ( !f ) return -1;
    fseek ( f, 0, SEEK_END );
    long size = ftell ( f );
    fclose ( f );
    return size;
}

bool Cmd_GameSave ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    std::string handle = Str ( p->handle );
    if ( handle.empty () || handle == "NEWAGENT" ) return reply.Fail ( "not_saveable", "the agent is not registered yet" );
    // Game::Save writes nothing while paused: save as running, then pause again
    int speed = game->GameSpeed ();
    if ( speed == GAMESPEED_PAUSED ) game->SetGameSpeed ( GAMESPEED_NORMAL );
    char name [256];
    snprintf ( name, sizeof ( name ), "%s", handle.c_str () );
    app->SaveGame ( name );
    if ( speed == GAMESPEED_PAUSED ) game->SetGameSpeed ( GAMESPEED_PAUSED );
    std::string path = std::string ( app->userpath ) + handle + ".usr";
    long bytes = FileBytes ( path );
    if ( bytes <= 0 ) return reply.Fail ( "save_failed", "no save at " + path );
    reply.result.Set ( "handle", RiJson::Str ( handle ) ).Set ( "path", RiJson::Str ( path ) ).Set ( "bytes", Num ( (double) bytes ) );
    return true;
}
RI_REGISTER_COMMAND ( "game.save", Cmd_GameSave, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION, "Save the agent now (App::SaveGame, the live profile)" );

// ---- gateway.state ----

const char *UpgradeTypeName ( int type )
{
    switch ( type ) {
        case GATEWAYUPGRADETYPE_CPU:      return "cpu";
        case GATEWAYUPGRADETYPE_MODEM:    return "modem";
        case GATEWAYUPGRADETYPE_COOLING:  return "cooling";
        case GATEWAYUPGRADETYPE_MEMORY:   return "memory";
        case GATEWAYUPGRADETYPE_SECURITY: return "security";
        case GATEWAYUPGRADETYPE_POWER:    return "power";
        case GATEWAYUPGRADETYPE_TASKMGR:  return "taskmgr";
        case 8:                           return "defense";         // C1 gateway hardening (defense_ids.h)
        case GATEWAYUPGRADETYPE_GPU:      return "gpu";
        case GATEWAYUPGRADETYPE_RAM:      return "ram";
        case GATEWAYUPGRADETYPE_STORAGE:  return "storage";
    }
    return "other";
}

const char *ThreatName ( int level )
{
    switch ( level ) {
        case RI_THREATLEVEL_QUIET:    return "quiet";
        case RI_THREATLEVEL_RUMOURS:  return "rumours";
        case RI_THREATLEVEL_INTEREST: return "interest";
        case RI_THREATLEVEL_HOSTILE:  return "hostile";
    }
    return "unknown";
}

bool Cmd_GatewayState ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    Gateway &g = p->gateway;
    RiJson &r = reply.result;
    GatewayDef *def = g.curgatewaydef;
    RiJson model = RiJson::Object ();
    if ( def )
        model.Set ( "name", RiJson::Str ( Str ( def->name ) ) ).Set ( "description", RiJson::Str ( Str ( def->description ) ) )
             .Set ( "max_cpus", Num ( def->maxcpus ) ).Set ( "max_memory", Num ( def->maxmemory ) ).Set ( "max_upgrades", Num ( def->maxupgrades ) )
             .Set ( "max_security", Num ( def->maxsecurity ) ).Set ( "bandwidth", Num ( def->bandwidth ) );
    r.Set ( "id", Num ( g.id ) ).Set ( "model", model ).Set ( "pending_model", RiJson::Str ( g.newgatewaydef ? Str ( g.newgatewaydef->name ) : "" ) )
     .Set ( "nuked", RiJson::Bool ( g.nuked ) ).Set ( "proximity", Num ( g.proximity ) );

    RiHwRig rig = RiHwPlayerRig ();
    RiJson cpu = RiJson::Object ();
    cpu.Set ( "speed", Num ( g.GetCPUSpeed () ) ).Set ( "count", Num ( g.GetNumCPUs () ) ).Set ( "rating", Num ( rig.cputotal ) )
       .Set ( "cores", Num ( rig.cores ) ).Set ( "threads", Num ( rig.threads ) ).Set ( "line", RiJson::Str ( RiHwCpuLine () ) );
    RiJson ram = RiJson::Object ();
    ram.Set ( "gb", Num ( rig.ramgb ) ).Set ( "sticks", Num ( rig.ramsticks ) ).Set ( "mts", Num ( rig.rammts ) ).Set ( "program_bonus", Num ( rig.rambonus ) );
    RiJson memory = RiJson::Object ();
    memory.Set ( "size", Num ( g.memorysize ) ).Set ( "slots", Num ( g.databank.GetSize () ) ).Set ( "files", Num ( g.databank.NumDataFiles () ) )
          .Set ( "used", Num ( g.databank.GetDataSize () ) ).Set ( "storage_factor", Num ( RiHwStorageFactor () ) ).Set ( "auto_arrange", RiJson::Bool ( RiHwAutoArrange () ) );
    RiJson modem = RiJson::Object ();
    modem.Set ( "type", RiJson::Str ( Str ( g.modemtype ) ) ).Set ( "speed", Num ( g.modemspeed ) ).Set ( "bandwidth", Num ( g.GetBandwidth () ) );
    RiJson power = RiJson::Object ();
    power.Set ( "draw", Num ( RiHwPowerDraw () ) ).Set ( "cpu_watts", Num ( rig.cpuwatts ) ).Set ( "gpu_watts", Num ( rig.gpuwatts ) )
         .Set ( "supply", Num ( rig.psu ) ).Set ( "cooling", Num ( rig.cooling ) ).Set ( "throttle", Num ( RiHwThrottle () ) )
         .Set ( "debt", Num ( RiHwPowerDebt () ) ).Set ( "last_bill", Num ( RiHwLastBill () ) ).Set ( "upkeep", Num ( rig.upkeep ) );
    r.Set ( "cpu", cpu ).Set ( "gpu", RiJson::Object ().Set ( "cracking", Num ( rig.gputotal ) ) ).Set ( "ram", ram ).Set ( "memory", memory )
     .Set ( "modem", modem ).Set ( "power", power );

    RiJson hud = RiJson::Array ();
    if ( g.HasHUDUpgrade ( HUDUPGRADE_MAPSHOWSTRACE ) )      hud.Push ( RiJson::Str ( "map_shows_trace" ) );
    if ( g.HasHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS ) ) hud.Push ( RiJson::Str ( "connection_analysis" ) );
    if ( g.HasHUDUpgrade ( HUDUPGRADE_IRCCLIENT ) )          hud.Push ( RiJson::Str ( "irc_client" ) );
    if ( g.HasHUDUpgrade ( HUDUPGRADE_LANVIEW ) )            hud.Push ( RiJson::Str ( "lan_view" ) );
    r.Set ( "hud_upgrades", hud ).Set ( "task_manager_tier", Num ( g.GetTaskManagerTier () ) );

    RiJson hardware = RiJson::Array ();
    RiJson devices = RiJson::Array ();
    for ( int i = 0; i < g.hardware.Size (); ++i ) {
        char *name = g.hardware.ValidIndex ( i ) ? g.hardware.GetData ( i ) : NULL;
        if ( !name ) continue;
        const ComputerUpgrade *up = GetHardwareUpgrade ( name );
        RiJson h = RiJson::Object ();
        h.Set ( "name", RiJson::Str ( name ) ).Set ( "type", RiJson::Str ( up ? UpgradeTypeName ( up->TYPE ) : "other" ) ).Set ( "value", Num ( up ? up->data : 0 ) );
        hardware.Push ( h );
        if ( up && up->TYPE == GATEWAYUPGRADETYPE_SECURITY ) devices.Push ( RiJson::Str ( name ) );
    }
    r.Set ( "hardware", hardware );
    RiJson security = RiJson::Object ();
    security.Set ( "devices", devices ).Set ( "count", Num ( (double) devices.items.size () ) ).Set ( "firewall_tier", Num ( RiDefenseFirewallTier () ) )
            .Set ( "intrusion_monitor", RiJson::Bool ( RiDefenseHasIntrusionMonitor () ) ).Set ( "backup_array", RiJson::Bool ( RiDefenseHasBackupArray () ) )
            .Set ( "threat", RiJson::Str ( ThreatName ( RiDefenseThreatLevel () ) ) ).Set ( "under_attack", RiJson::Bool ( RiDefenseUnderAttack () ) );
    r.Set ( "security", security );
    return true;
}
RI_REGISTER_COMMAND ( "gateway.state", Cmd_GatewayState, "", RI_CMD_NEEDS_GAME,
                      "Gateway model, CPU, RAM, memory, modem, power, HUD upgrades, installed hardware, security" );

// ---- economy and stocks ----

// Brings the market up to the current hour, as the bot's econ/stock commands do. false: not running yet.
bool MarketReady ()
{
    RiWorldEconTick ();
    return RiMarketGet ().IsSeeded ();
}

int CompanyIndex ( const std::string &name )
{
    RiMarket &m = RiMarketGet ();
    for ( int i = 0; i < m.NumCompanies (); ++i ) if ( m.GetCompany ( i )->name == name ) return i;
    return -1;
}

RiJson CompanyJson ( const RiEconCompanyInfo &c )
{
    RiJson j = RiJson::Object ();
    j.Set ( "name", RiJson::Str ( c.name ) ).Set ( "sector", RiJson::Str ( c.sector ) ).Set ( "price", Num ( c.price ) )
     .Set ( "day_change_pct", Num ( c.dayChangePct ) ).Set ( "trading", RiJson::Bool ( c.trading ) ).Set ( "status", RiJson::Str ( c.life ) )
     .Set ( "stress", RiJson::Str ( c.stress ) ).Set ( "runway", Num ( c.runway ) ).Set ( "cash", Num ( c.cash ) ).Set ( "budget", Num ( c.budget ) )
     .Set ( "hiring", Num ( c.hiring ) ).Set ( "pay", Num ( c.pay ) ).Set ( "rating", Num ( c.rating ) ).Set ( "standing", Num ( c.standing ) )
     .Set ( "owned", Num ( c.owned ) );
    return j;
}

bool Cmd_EconSummary ( const RiJson &, RiCmdReply &reply )
{
    bool seeded = MarketReady ();
    RiMarket &m = RiMarketGet ();
    RiJson &r = reply.result;
    r.Set ( "seeded", RiJson::Bool ( seeded ) ).Set ( "companies", Num ( m.NumCompanies () ) ).Set ( "trading", Num ( m.NumTrading () ) );
    if ( !seeded ) return true;
    RiWorldEcon &e = RiWorldEconGet ();
    int st [3] = { 0, 0, 0 };
    e.StressCounts ( m, st );
    r.Set ( "index", Num ( m.Index () ) ).Set ( "day_change_pct", Num ( m.IndexDayChangePct () ) ).Set ( "mood", Num ( m.Mood () ) )
     .Set ( "regime", Num ( m.Regime () ) ).Set ( "panic", Num ( m.Panic () ) ).Set ( "treasury", Num ( e.TotalCash ( m ) ) )
     .Set ( "flush", Num ( st [0] ) ).Set ( "tight", Num ( st [1] ) ).Set ( "crunch", Num ( st [2] ) );
    return true;
}
RI_REGISTER_COMMAND ( "econ.summary", Cmd_EconSummary, "", RI_CMD_NEEDS_GAME, "Market index, mood, regime, panic, company counts, treasury stress" );

bool Cmd_EconCompanies ( const RiJson &args, RiCmdReply &reply )
{
    MarketReady ();
    std::string filter = args.GetString ( "filter", "" );
    int limit = args.GetInt ( "limit", 200 );
    if ( limit < 1 ) return reply.Fail ( "bad_args", "limit must be >= 1" );
    RiMarket &m = RiMarketGet ();
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < m.NumCompanies () && (int) list.items.size () < limit; ++i ) {
        RiEconCompanyInfo c;
        if ( !RiWorldEconCompanyInfo ( i, c ) ) continue;
        if ( !filter.empty () && c.name.find ( filter ) == std::string::npos ) continue;
        list.Push ( CompanyJson ( c ) );
    }
    reply.result.Set ( "count", Num ( (double) list.items.size () ) ).Set ( "companies", list );
    return true;
}
RI_REGISTER_COMMAND ( "econ.companies", Cmd_EconCompanies, "filter:string?,limit:int?", RI_CMD_NEEDS_GAME,
                      "Listed companies: price, day change, trading, status, stress, owned shares" );

bool Cmd_EconCompany ( const RiJson &args, RiCmdReply &reply )
{
    MarketReady ();
    std::string name = args.GetString ( "name", "" );
    int index = CompanyIndex ( name );
    RiEconCompanyInfo c;
    if ( index < 0 || !RiWorldEconCompanyInfo ( index, c ) ) return reply.Fail ( "unknown_company", "no listed company '" + name + "'" );
    reply.result = CompanyJson ( c );
    const RiMktCompany *mc = RiMarketGet ().GetCompany ( index );
    RiJson daily = RiJson::Array (), hourly = RiJson::Array ();
    for ( size_t i = mc->daily.size () > 30 ? mc->daily.size () - 30 : 0; i < mc->daily.size (); ++i ) daily.Push ( Num ( mc->daily [i] ) );
    for ( size_t i = mc->hourly.size () > 24 ? mc->hourly.size () - 24 : 0; i < mc->hourly.size (); ++i ) hourly.Push ( Num ( mc->hourly [i] ) );
    reply.result.Set ( "high", Num ( mc->high ) ).Set ( "low", Num ( mc->low ) ).Set ( "day_open", Num ( mc->dayOpen ) ).Set ( "prev_close", Num ( mc->prevClose ) )
                .Set ( "daily", daily ).Set ( "hourly", hourly );
    return true;
}
RI_REGISTER_COMMAND ( "econ.company", Cmd_EconCompany, "name:string", RI_CMD_NEEDS_GAME,
                      "One company: as econ.companies plus high, low, open, last 30 daily and 24 hourly prices" );

bool Cmd_EconNews ( const RiJson &args, RiCmdReply &reply )
{
    int limit = args.GetInt ( "limit", 20 );
    if ( limit < 1 ) return reply.Fail ( "bad_args", "limit must be >= 1" );
    std::vector<RiEconNewsItem> items;
    RiWorldEconNews ( limit, items );
    RiJson list = RiJson::Array ();
    for ( size_t i = 0; i < items.size (); ++i )
        list.Push ( RiJson::Object ().Set ( "index", Num ( items [i].index ) ).Set ( "date", RiJson::Str ( items [i].date ) )
                    .Set ( "headline", RiJson::Str ( items [i].headline ) ).Set ( "details", RiJson::Str ( items [i].details ) )
                    .Set ( "type", Num ( items [i].type ) ).Set ( "subject", RiJson::Str ( items [i].company ) ) );
    reply.result.Set ( "count", Num ( (double) list.items.size () ) ).Set ( "news", list );
    return true;
}
RI_REGISTER_COMMAND ( "econ.news", Cmd_EconNews, "limit:int?", RI_CMD_NEEDS_GAME, "News stories, newest first: date, headline, details, type, subject" );

bool Cmd_StockPortfolio ( const RiJson &, RiCmdReply &reply )
{
    MarketReady ();
    Player *p = ThePlayer ();
    std::vector<RiStockHolding> h;
    RiWorldEconPortfolio ( h );
    RiJson list = RiJson::Array ();
    double total = 0;
    for ( size_t i = 0; i < h.size (); ++i ) {
        double value = h [i].shares * h [i].price;
        total += value;
        list.Push ( RiJson::Object ().Set ( "company", RiJson::Str ( h [i].company ) ).Set ( "shares", Num ( h [i].shares ) )
                    .Set ( "price", Num ( h [i].price ) ).Set ( "value", Num ( value ) ).Set ( "paid", Num ( h [i].paid ) ) );
    }
    reply.result.Set ( "holdings", list ).Set ( "value", Num ( total ) ).Set ( "balance", Num ( p ? p->GetBalance () : 0 ) );
    return true;
}
RI_REGISTER_COMMAND ( "stock.portfolio", Cmd_StockPortfolio, "", RI_CMD_NEEDS_GAME, "Shares the agent holds: company, shares, price, value, paid; total value, balance" );

bool Cmd_StockQuote ( const RiJson &args, RiCmdReply &reply )
{
    MarketReady ();
    std::string name = args.GetString ( "company", "" );
    int qty = args.GetInt ( "qty", 1 );
    int index = CompanyIndex ( name );
    RiEconCompanyInfo c;
    if ( index < 0 || !RiWorldEconCompanyInfo ( index, c ) ) return reply.Fail ( "unknown_company", "no listed company '" + name + "'" );
    if ( qty < 1 ) return reply.Fail ( "bad_qty", "qty must be >= 1" );
    double fill = RiTradeShareFill ( name.c_str (), qty );
    int fee = RiTradeShareFee ( name.c_str (), qty );
    int each = (int) ( fill + 0.5 );
    reply.result = CompanyJson ( c );
    reply.result.Set ( "qty", Num ( qty ) ).Set ( "fill", Num ( fill ) ).Set ( "fee", Num ( fee ) ).Set ( "cost", Num ( (double) qty * each + fee ) )
                .Set ( "max_affordable", Num ( RiTradeMaxSharesAffordable ( name.c_str () ) ) );
    return true;
}
RI_REGISTER_COMMAND ( "stock.quote", Cmd_StockQuote, "company:string,qty:int?", RI_CMD_NEEDS_GAME,
                      "Price of a company's shares; for qty (default 1): fill price, broker fee, cost; max_affordable, owned" );

bool Trade ( const RiJson &args, RiCmdReply &reply, bool buy )
{
    std::string name = args.GetString ( "company", "" );
    int qty = args.GetInt ( "qty", 0 );
    MarketReady ();
    if ( CompanyIndex ( name ) < 0 ) return reply.Fail ( "unknown_company", "no listed company '" + name + "'" );
    if ( qty < 1 ) return reply.Fail ( "bad_qty", "qty must be >= 1" );
    RiStockTradeInfo t;
    int r = RiWorldEconTrade ( name.c_str (), buy ? qty : -qty, t );
    switch ( r ) {
        case RI_STOCK_OK:              break;
        case RI_STOCK_UNKNOWN_COMPANY: return reply.Fail ( "unknown_company", "no listed company '" + name + "'" );
        case RI_STOCK_BAD_QTY:         return reply.Fail ( "bad_qty", "qty must be >= 1" );
        case RI_STOCK_NO_SHARES:       return reply.Fail ( "no_shares", "no shares in " + name + " to sell" );
        case RI_STOCK_NO_GAME:         return reply.Fail ( "no_game", "no agent" );
        default:
            switch ( t.trade ) {
                case RI_TRADE_NO_CASH:     return reply.Fail ( "no_money", "cannot afford " + name );
                case RI_TRADE_NOT_TRADING: return reply.Fail ( "not_trading", name + " is not trading" );
                case RI_TRADE_BANNED:      return reply.Fail ( "banned", "trading account suspended by the regulator" );
                default:                   return reply.Fail ( "refused", RiTradeResultText ( t.trade ) );
            }
    }
    reply.result.Set ( "company", RiJson::Str ( name ) ).Set ( "qty", Num ( t.qty ) ).Set ( "owned", Num ( t.owned ) )
                .Set ( "cost", Num ( t.balanceBefore - t.balance ) ).Set ( "balance", Num ( t.balance ) );
    return true;
}

bool Cmd_StockBuy  ( const RiJson &args, RiCmdReply &reply ) { return Trade ( args, reply, true ); }
bool Cmd_StockSell ( const RiJson &args, RiCmdReply &reply ) { return Trade ( args, reply, false ); }
RI_REGISTER_COMMAND ( "stock.buy", Cmd_StockBuy, "company:string,qty:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Buy shares like the trading screen (fill price moves with size, broker fee) -> qty, owned, cost, balance" );
RI_REGISTER_COMMAND ( "stock.sell", Cmd_StockSell, "company:string,qty:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Sell shares (at most what is owned) -> qty (negative), owned, cost (negative = proceeds), balance" );

// ---- rivals, trace ----

bool Cmd_RivalsList ( const RiJson &, RiCmdReply &reply )
{
    std::vector<RiRivalRow> rows;
    RiRivalSummary sum;
    RiRivalGoalsRows ( rows, sum );
    RiJson list = RiJson::Array ();
    for ( size_t i = 0; i < rows.size (); ++i ) {
        const RiRivalRow &r = rows [i];
        list.Push ( RiJson::Object ().Set ( "index", Num ( (double) i ) ).Set ( "handle", RiJson::Str ( r.handle ) ).Set ( "name", RiJson::Str ( r.name ) )
                    .Set ( "state", RiJson::Str ( r.state ) ).Set ( "status", RiJson::Str ( r.status ) ).Set ( "goal", RiJson::Str ( r.goal ) )
                    .Set ( "target", RiJson::Str ( r.target ) ).Set ( "progress", Num ( r.progress ) ).Set ( "needed", Num ( r.needed ) )
                    .Set ( "money", Num ( (double) r.money ) ).Set ( "score", Num ( (double) r.score ) ).Set ( "grudge", Num ( r.grudge ) )
                    .Set ( "notoriety", Num ( r.notoriety ) ).Set ( "contracts", Num ( r.contracts ) ).Set ( "raids", Num ( r.raids ) ) );
    }
    reply.result.Set ( "rivals", list ).Set ( "completed", Num ( (double) sum.completed ) ).Set ( "abandoned", Num ( (double) sum.abandoned ) )
                .Set ( "frames", Num ( (double) sum.frames ) ).Set ( "scrubbed", Num ( (double) sum.scrubbed ) ).Set ( "traces", Num ( sum.traces ) )
                .Set ( "hunts", Num ( sum.hunts ) ).Set ( "day", Num ( (double) sum.day ) );
    return true;
}
RI_REGISTER_COMMAND ( "rivals.list", Cmd_RivalsList, "", RI_CMD_NEEDS_GAME, "Rival agents: handle, state, goal, progress, money, grudge ...; goal totals" );

bool Cmd_TraceState ( const RiJson &, RiCmdReply &reply )
{
    RiPursuitInfo in;
    RiPursuitGetInfo ( in );
    RiJson route = RiJson::Array ();
    for ( size_t i = 0; i < in.route.size (); ++i )
        route.Push ( RiJson::Object ().Set ( "ip", RiJson::Str ( in.route [i].ip ) ).Set ( "compromised", RiJson::Bool ( in.route [i].compromised ) )
                     .Set ( "traced", RiJson::Bool ( in.route [i].traced ) ) );
    reply.result.Set ( "connected", RiJson::Bool ( in.connected ) ).Set ( "active", RiJson::Bool ( in.trace ) ).Set ( "hops", Num ( in.hops ) )
                .Set ( "progress", Num ( in.progress ) ).Set ( "remaining_seconds", Num ( in.remainingSeconds ) ).Set ( "feds_tier", Num ( in.fedsTier ) )
                .Set ( "cpu", Num ( in.cpu ) ).Set ( "factor", Num ( in.factor ) ).Set ( "response", RiJson::Str ( in.response ) )
                .Set ( "lockout_in", Num ( (double) in.lockoutIn ) ).Set ( "route", route )
                .Set ( "saved", RiJson::Object ().Set ( "progress", Num ( in.savedProgress ) ).Set ( "hops", Num ( in.savedHops ) )
                                 .Set ( "penalty_pending", RiJson::Bool ( in.penaltyPending ) ) );
    return true;
}
RI_REGISTER_COMMAND ( "trace.state", Cmd_TraceState, "", RI_CMD_NEEDS_GAME,
                      "Trace pursuit: active, hops, progress, remaining seconds, feds tier, last response, lockout, route [ip, compromised, traced]" );

// ---- watchers: game.speed, world.news ----

struct WorldFacts
{
    bool session;
    int speed;
    int newsCount;
    std::string newsTop;            // date + headline of the newest story
    WorldFacts () : session ( false ), speed ( -99 ), newsCount ( 0 ) {}
};
WorldFacts s_was;

std::string NewsKey ( const RiEconNewsItem &n ) { return n.date + "|" + n.headline; }

void WorldWatch ()
{
    if ( !ThePlayer () ) { s_was = WorldFacts (); return; }
    std::vector<RiEconNewsItem> top;
    RiWorldEconNews ( 1, top );
    WorldFacts now;
    now.session = true;
    now.speed = game->GameSpeed ();
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    now.newsCount = cu ? cu->news.Size () : 0;
    now.newsTop = top.empty () ? "" : NewsKey ( top [0] );
    if ( !s_was.session ) { s_was = now; return; }                  // a new session: what it holds is state, not news

    if ( now.speed != s_was.speed )
        RiEventEmit ( "game.speed", RiJson::Object ().Set ( "speed", Num ( now.speed ) ).Set ( "name", RiJson::Str ( SpeedName ( now.speed ) ) )
                                        .Set ( "previous", Num ( s_was.speed ) ) );
    if ( now.newsTop != s_was.newsTop || now.newsCount > s_was.newsCount ) {
        // stories newer than the last one seen (newest first); at most 32 at once
        std::vector<RiEconNewsItem> items;
        RiWorldEconNews ( 32, items );
        size_t fresh = 0;
        while ( fresh < items.size () && NewsKey ( items [fresh] ) != s_was.newsTop ) ++fresh;
        if ( fresh == items.size () && !s_was.newsTop.empty () ) fresh = now.newsCount > s_was.newsCount ? (size_t) ( now.newsCount - s_was.newsCount ) : 1;
        if ( fresh > items.size () ) fresh = items.size ();
        for ( size_t i = fresh; i-- > 0; )
            RiEventEmit ( "world.news", RiJson::Object ().Set ( "headline", RiJson::Str ( items [i].headline ) ).Set ( "type", Num ( items [i].type ) )
                                            .Set ( "subject", RiJson::Str ( items [i].company ) ).Set ( "news_date", RiJson::Str ( items [i].date ) ) );
    }
    s_was = now;
}

void NoteSpeed ( int speed ) { if ( s_was.session ) s_was.speed = speed; }

void WorldWatch_Tick () { WorldWatch (); }
RI_REGISTER_TICK ( WorldWatch_Tick );

void WorldWatch_GameReset () { s_was = WorldFacts (); }

struct Install
{
    Install () { RiEventAddPollHook ( WorldWatch ); RiAddGameResetListener ( WorldWatch_GameReset ); }
} s_install;

// ---- smoke mode "cmdworld" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

std::string W ( const RiJson &j ) { std::string s = RiJsonWrite ( j ); return s.size () > 700 ? s.substr ( 0, 700 ) + "..." : s; }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
double Number ( const RiJson &j, const char *key, double def ) { const RiJson *v = j.Get ( key ); return v && v->IsNumber () ? v->number : def; }
bool Ok ( const RiJson &r ) { return r.GetBool ( "ok", false ); }
const RiJson &Res ( const RiJson &r ) { static RiJson empty = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : empty; }

RiJson Run ( const char *name, const char *json = "{}" )
{
    RiJson args;
    std::string err;
    if ( !RiJsonParse ( json, args, err ) ) args = RiJson::Object ();
    return RiCmdRun ( name, args );
}

int CountEvents ( const RiJson &r, const char *type )
{
    int n = 0;
    const RiJson *events = r.Get ( "events" );
    for ( size_t i = 0; events && i < events->items.size (); ++i )
        if ( events->items [i].GetString ( "type", "" ) == type ) ++n;
    return n;
}

const char *HEADLINE = "Smoke test: cmdworld market story";

long long s_cursor = 0;
std::string s_company, s_gateway;
int s_cpu = 0, s_price = 0, s_kept = 0;

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    if ( stage == 0 ) {
        // gateway
        RiJson gw = Run ( "gateway.state" );
        FAILIF ( !Ok ( gw ), "gateway.state: %s", W ( gw ).c_str () );
        const RiJson &g = Res ( gw );
        const RiJson *model = g.Get ( "model" ), *cpu = g.Get ( "cpu" ), *modem = g.Get ( "modem" ), *hw = g.Get ( "hardware" );
        FAILIF ( !model || !p->gateway.curgatewaydef || model->GetString ( "name", "" ) != p->gateway.curgatewaydef->name, "gateway.state model: %s", W ( gw ).c_str () );
        FAILIF ( !cpu || cpu->GetInt ( "speed", -1 ) != p->gateway.GetCPUSpeed () || cpu->GetInt ( "count", -1 ) != p->gateway.GetNumCPUs (), "gateway.state cpu: %s", W ( gw ).c_str () );
        FAILIF ( !modem || modem->GetInt ( "speed", -1 ) != p->gateway.modemspeed, "gateway.state modem: %s", W ( gw ).c_str () );
        FAILIF ( !hw || (int) hw->items.size () != p->gateway.hardware.Size (), "gateway.state hardware (%d items): %s", p->gateway.hardware.Size (), W ( gw ).c_str () );
        FAILIF ( g.Get ( "memory" )->GetInt ( "size", -1 ) != p->gateway.memorysize, "gateway.state memory: %s", W ( gw ).c_str () );
        s_gateway = model->GetString ( "name", "" );
        s_cpu = cpu->GetInt ( "speed", 0 );

        // speed: the HUD path, pause keeps the session
        long long c0 = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        RiJson sp = Run ( "game.speed" );
        FAILIF ( !Ok ( sp ) || Res ( sp ).GetInt ( "speed", -9 ) != game->GameSpeed (), "game.speed read: %s", W ( sp ).c_str () );
        sp = Run ( "game.speed", "{\"speed\":2}" );
        FAILIF ( !Ok ( sp ) || game->GameSpeed () != GAMESPEED_FAST || Res ( sp ).GetString ( "name", "" ) != "fast", "game.speed 2: %s", W ( sp ).c_str () );
        FAILIF ( Code ( Run ( "game.speed", "{\"speed\":9}" ) ) != "bad_speed", "game.speed 9 not bad_speed" );
        FAILIF ( Code ( Run ( "game.speed", "{\"speed\":-1}" ) ) != "bad_speed", "game.speed -1 not bad_speed" );
        FAILIF ( Code ( Run ( "game.speed", "{\"speed\":\"fast\"}" ) ) != "bad_args", "game.speed \"fast\" not bad_args" );
        FAILIF ( game->GameSpeed () != GAMESPEED_FAST, "a refused game.speed changed the speed to %d", game->GameSpeed () );
        sp = Run ( "game.speed", "{\"speed\":0}" );
        FAILIF ( !Ok ( sp ) || game->GameSpeed () != GAMESPEED_PAUSED, "game.speed 0: %s", W ( sp ).c_str () );
        RiJson st = Run ( "game.state" );
        FAILIF ( !Res ( st ).GetBool ( "running", false ), "paused game reads as logged out: %s", W ( st ).c_str () );
        FAILIF ( !Ok ( Run ( "gateway.state" ) ), "gateway.state refused while paused" );
        sp = Run ( "game.speed", "{\"speed\":1}" );
        FAILIF ( !Ok ( sp ) || game->GameSpeed () != GAMESPEED_NORMAL || Res ( sp ).GetInt ( "previous", -9 ) != GAMESPEED_PAUSED, "game.speed 1: %s", W ( sp ).c_str () );
        RiJson ev = RiEventsSince ( c0 );
        FAILIF ( CountEvents ( ev, "game.speed" ) != 3, "want 3 game.speed events (fast, paused, normal): %s", W ( ev ).c_str () );
        FAILIF ( CountEvents ( ev, "session.ended" ) || CountEvents ( ev, "session.started" ), "pausing ended the session: %s", W ( ev ).c_str () );

        // market: up and running in any world
        if ( !MarketReady () ) RiWorldEconBot ( "econ", "step 2" );
        RiJson sum = Run ( "econ.summary" );
        FAILIF ( !Ok ( sum ) || !Res ( sum ).GetBool ( "seeded", false ) || Res ( sum ).GetInt ( "trading", 0 ) < 1, "econ.summary: %s", W ( sum ).c_str () );
        RiJson list = Run ( "econ.companies" );
        const RiJson *cs = Res ( list ).Get ( "companies" );
        FAILIF ( !Ok ( list ) || !cs || cs->items.empty (), "econ.companies: %s", W ( list ).c_str () );
        double best = 0;
        s_company.clear ();
        for ( size_t i = 0; i < cs->items.size (); ++i ) {
            const RiJson &c = cs->items [i];
            double price = Number ( c, "price", 0 );
            if ( !c.GetBool ( "trading", false ) || price < 1.5 || c.GetInt ( "owned", 0 ) != 0 ) continue;
            if ( s_company.empty () || price < best ) { best = price; s_company = c.GetString ( "name", "" ); }
        }
        FAILIF ( s_company.empty (), "no trading company with a price: %s", W ( list ).c_str () );
        std::string q = "{\"company\":" + RiJsonWrite ( RiJson::Str ( s_company ) ) + ",\"qty\":10}";
        RiJson co = Run ( "econ.company", ( "{\"name\":" + RiJsonWrite ( RiJson::Str ( s_company ) ) + "}" ).c_str () );
        FAILIF ( !Ok ( co ) || Res ( co ).GetString ( "name", "" ) != s_company, "econ.company: %s", W ( co ).c_str () );

        // errors
        FAILIF ( Code ( Run ( "econ.company", "{\"name\":\"No Such Company\"}" ) ) != "unknown_company", "econ.company unknown not unknown_company" );
        FAILIF ( Code ( Run ( "stock.buy", "{\"company\":\"No Such Company\",\"qty\":1}" ) ) != "unknown_company", "stock.buy unknown not unknown_company" );
        FAILIF ( Code ( Run ( "stock.buy", ( "{\"company\":" + RiJsonWrite ( RiJson::Str ( s_company ) ) + ",\"qty\":0}" ).c_str () ) ) != "bad_qty", "stock.buy qty 0 not bad_qty" );
        FAILIF ( Code ( Run ( "stock.buy", ( "{\"company\":" + RiJsonWrite ( RiJson::Str ( s_company ) ) + "}" ).c_str () ) ) != "bad_args", "stock.buy without qty not bad_args" );
        FAILIF ( Code ( Run ( "stock.sell", q.c_str () ) ) != "no_shares", "stock.sell with no shares not no_shares" );

        // a poor agent cannot buy: empty the account first
        char why [] = "Smoke test: cmdworld";
        p->ChangeBalance ( -p->GetBalance (), why );
        RiJson poor = Run ( "stock.buy", q.c_str () );
        FAILIF ( Code ( poor ) != "no_money", "stock.buy at 0c: %s", W ( poor ).c_str () );
        p->ChangeBalance ( 500000, why );

        RiJson quote = Run ( "stock.quote", q.c_str () );
        FAILIF ( !Ok ( quote ) || Number ( Res ( quote ), "price", 0 ) <= 0 || Res ( quote ).GetInt ( "max_affordable", 0 ) < 10, "stock.quote: %s", W ( quote ).c_str () );
        int maxq = Res ( quote ).GetInt ( "max_affordable", 0 );
        if ( maxq < 1000000000 ) {
            char big [256];
            snprintf ( big, sizeof ( big ), "{\"company\":%s,\"qty\":%d}", RiJsonWrite ( RiJson::Str ( s_company ) ).c_str (), maxq + 1 );
            RiJson over = Run ( "stock.buy", big );
            FAILIF ( Code ( over ) != "no_money", "stock.buy of max_affordable+1: %s", W ( over ).c_str () );
        }

        // buy 10 and sell them again
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        RiJson buy = Run ( "stock.buy", q.c_str () );
        FAILIF ( !Ok ( buy ) || Res ( buy ).GetInt ( "qty", 0 ) != 10 || Res ( buy ).GetInt ( "owned", 0 ) != 10 || Res ( buy ).GetInt ( "balance", -1 ) != p->GetBalance (),
                 "stock.buy: %s", W ( buy ).c_str () );
        FAILIF ( RiTradeSharesOwned ( s_company.c_str () ) != 10, "owned %d after stock.buy", RiTradeSharesOwned ( s_company.c_str () ) );
        s_price = Res ( buy ).GetInt ( "cost", 0 );
        RiJson pf = Run ( "stock.portfolio" );
        const RiJson *hold = Res ( pf ).Get ( "holdings" );
        bool listed = false;
        for ( size_t i = 0; hold && i < hold->items.size (); ++i )
            if ( hold->items [i].GetString ( "company", "" ) == s_company && hold->items [i].GetInt ( "shares", 0 ) == 10 ) listed = true;
        FAILIF ( !Ok ( pf ) || !listed, "stock.portfolio lacks 10 %s: %s", s_company.c_str (), W ( pf ).c_str () );
        // the bot's stock command reads the same portfolio
        std::string viaBot = RiWorldEconBot ( "stock", "portfolio" );
        FAILIF ( viaBot.find ( s_company + "|shares=10|" ) == std::string::npos, "bot stock portfolio: %s", viaBot.c_str () );
        RiJson sell = Run ( "stock.sell", ( "{\"company\":" + RiJsonWrite ( RiJson::Str ( s_company ) ) + ",\"qty\":25}" ).c_str () );
        FAILIF ( !Ok ( sell ) || Res ( sell ).GetInt ( "qty", 0 ) != -10 || Res ( sell ).GetInt ( "owned", -1 ) != 0, "stock.sell 25 of 10: %s", W ( sell ).c_str () );
        return 300;
    }
    if ( stage == 1 ) {
        RiJson ev = RiEventsSince ( s_cursor );
        const RiJson *events = ev.Get ( "events" );
        int bought = 0, sold = 0, balances = 0, buyPrice = -1, buyFee = 0, sellPrice = -1, sellFee = 0;
        std::vector<int> amounts;                       // agent.transaction amounts from the stock market desk
        for ( size_t i = 0; events && i < events->items.size (); ++i ) {
            const RiJson &e = events->items [i];
            const RiJson *d = e.Get ( "data" );
            if ( !d ) continue;
            std::string type = e.GetString ( "type", "" );
            if ( type == "stock.trade" && d->GetString ( "company", "" ) == s_company ) {
                if ( d->GetInt ( "qty", 0 ) == 10 && d->GetInt ( "owned", -1 ) == 10 ) { ++bought; buyPrice = d->GetInt ( "price", -1 ); buyFee = d->GetInt ( "fee", 0 ); }
                if ( d->GetInt ( "qty", 0 ) == -10 && d->GetInt ( "owned", -1 ) == 0 ) { ++sold; sellPrice = d->GetInt ( "price", -1 ); sellFee = d->GetInt ( "fee", 0 ); }
            }
            if ( type == "agent.transaction" && d->GetString ( "description", "" ) == "International Stock Market" ) amounts.push_back ( d->GetInt ( "amount", 0 ) );
            if ( type == "agent.balance" ) ++balances;
        }
        FAILIF ( bought != 1 || sold != 1, "stock.trade events (buy %d sell %d): %s", bought, sold, W ( ev ).c_str () );
        int want [4] = { -10 * buyPrice, -buyFee, 10 * sellPrice, -sellFee };
        for ( int k = 0; k < 4; ++k ) {
            if ( want [k] == 0 ) continue;              // no fee on a tiny order
            bool seen = false;
            for ( size_t i = 0; i < amounts.size (); ++i ) if ( amounts [i] == want [k] ) seen = true;
            FAILIF ( !seen, "no agent.transaction of %d (shares %d / fee %d at %d / %d): %s", want [k], k % 2 == 0, k % 2 == 1, buyPrice, sellPrice, W ( ev ).c_str () );
        }
        FAILIF ( balances < 1, "no agent.balance event: %s", W ( ev ).c_str () );
        s_cursor = (long long) ev.Get ( "next" )->number;

        // news: a story posted the way the economy posts them shows in econ.news and as world.news
        char body [] = "Smoke test: the cmdworld news watcher";
        RiMarketPostNews ( RI_NEWS_MARKET_COMPANY, s_company.c_str (), HEADLINE, body );
        RiJson news = Run ( "econ.news", "{\"limit\":5}" );
        const RiJson *items = Res ( news ).Get ( "news" );
        FAILIF ( !Ok ( news ) || !items || items->items.empty () || items->items [0].GetString ( "headline", "" ) != HEADLINE
                 || items->items [0].GetString ( "subject", "" ) != s_company, "econ.news: %s", W ( news ).c_str () );
        RiJson nev = RiEventsSince ( s_cursor );
        bool found = false;
        const RiJson *ne = nev.Get ( "events" );
        for ( size_t i = 0; ne && i < ne->items.size (); ++i )
            if ( ne->items [i].GetString ( "type", "" ) == "world.news" && ne->items [i].Get ( "data" )->GetString ( "headline", "" ) == HEADLINE ) found = true;
        FAILIF ( !found, "no world.news event for the story: %s", W ( nev ).c_str () );
        FAILIF ( CountEvents ( nev, "world.news" ) != 1, "world.news more than once: %s", W ( nev ).c_str () );

        // rivals and trace mirror the text commands
        RiJson rv = Run ( "rivals.list" );
        FAILIF ( !Ok ( rv ), "rivals.list: %s", W ( rv ).c_str () );
        std::vector<RiRivalRow> rows;
        RiRivalSummary rs;
        RiRivalGoalsRows ( rows, rs );
        const RiJson *rl = Res ( rv ).Get ( "rivals" );
        FAILIF ( !rl || rl->items.size () != rows.size (), "rivals.list has %d rivals, the roster %d", rl ? (int) rl->items.size () : -1, (int) rows.size () );
        std::string botRivals = RiRivalGoalsBot ( "list" );
        if ( !rows.empty () ) FAILIF ( botRivals.find ( rl->items [0].GetString ( "handle", "?" ) + "|" ) != 0, "bot rivals list: %s", botRivals.c_str () );
        RiJson tr = Run ( "trace.state" );
        FAILIF ( !Ok ( tr ) || Res ( tr ).GetBool ( "connected", true ) != p->IsConnected () || Res ( tr ).GetInt ( "cpu", -1 ) != p->gateway.GetCPUSpeed (), "trace.state: %s", W ( tr ).c_str () );
        FAILIF ( Res ( tr ).GetBool ( "active", true ), "trace.state active while idle: %s", W ( tr ).c_str () );

        // keep a holding through the harness's save and load; save once ourselves
        RiJson keep = Run ( "stock.buy", ( "{\"company\":" + RiJsonWrite ( RiJson::Str ( s_company ) ) + ",\"qty\":7}" ).c_str () );
        FAILIF ( !Ok ( keep ), "stock.buy 7: %s", W ( keep ).c_str () );
        s_kept = Res ( keep ).GetInt ( "owned", 0 );
        long long c1 = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        RiJson sv = Run ( "game.save" );
        FAILIF ( !Ok ( sv ) || Res ( sv ).GetInt ( "bytes", 0 ) < 1024 || Res ( sv ).GetString ( "handle", "" ) != p->handle, "game.save: %s", W ( sv ).c_str () );
        FAILIF ( CountEvents ( RiEventsSince ( c1 ), "game.saved" ) != 1, "no game.saved event" );
        RiSmokeLog ( "cmdworld: gateway %s cpu %d, traded %s (10 for %dc), %d rivals, kept %d shares", s_gateway.c_str (), s_cpu, s_company.c_str (), s_price, (int) rows.size (), s_kept );
        return 0;
    }
    return 0;
}

bool Smoke_AfterLoad ( std::string &error )
{
    RiJson gw = Run ( "gateway.state" );
    if ( !Ok ( gw ) || Res ( gw ).Get ( "model" )->GetString ( "name", "" ) != s_gateway || Res ( gw ).Get ( "cpu" )->GetInt ( "speed", -1 ) != s_cpu ) {
        error = "gateway.state after load: " + W ( gw );
        return false;
    }
    RiJson pf = Run ( "stock.portfolio" );
    const RiJson *hold = Res ( pf ).Get ( "holdings" );
    bool kept = false;
    for ( size_t i = 0; hold && i < hold->items.size (); ++i )
        if ( hold->items [i].GetString ( "company", "" ) == s_company && hold->items [i].GetInt ( "shares", 0 ) == s_kept ) kept = true;
    if ( !Ok ( pf ) || !kept ) { error = "holding lost on load: " + W ( pf ); return false; }
    RiJson sp = Run ( "game.speed" );
    if ( !Ok ( sp ) || Res ( sp ).GetInt ( "speed", -9 ) < GAMESPEED_PAUSED ) { error = "game.speed after load: " + W ( sp ); return false; }
    RiJson news = Run ( "econ.news", "{\"limit\":50}" );
    const RiJson *items = Res ( news ).Get ( "news" );
    bool story = false;
    for ( size_t i = 0; items && i < items->items.size (); ++i ) if ( items->items [i].GetString ( "headline", "" ) == HEADLINE ) story = true;
    if ( !story ) { error = "the smoke story is gone after load: " + W ( news ); return false; }
    if ( !Ok ( Run ( "rivals.list" ) ) || !Ok ( Run ( "trace.state" ) ) ) { error = "rivals.list / trace.state after load"; return false; }
    return true;
}

const RiSmokeMode kMode = { "cmdworld", Smoke_Stage, Smoke_AfterLoad, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
