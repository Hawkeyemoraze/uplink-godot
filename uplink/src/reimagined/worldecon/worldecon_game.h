/*

  ReImagined: the living economy inside the game. Rules are in worldecon.h; design in
  docs/reimagined/WORLDECON.md. This file is the tick, the hooks other features call,
  the news, the save block and the bot commands (`econ`, `stock`).

  */

#ifndef _included_reimagined_worldecon_game_h
#define _included_reimagined_worldecon_game_h

#include <string>
#include <vector>
#include "reimagined/worldecon/worldecon.h"

// Runs the market, then the economy, up to the current game hour. Hourly notification; safe any time.
void RiWorldEconTick ();

// The player spent money (bill, fee ...). 'company' may be NULL: the money goes to the sector.
void RiWorldEconPlayerSpent ( int flow, int credits, const char *company = NULL, int sector = -1 );

// A company is about to pay the player. Returns what it will pay (0 .. wanted).
int  RiWorldEconAuthorise ( const char *company, int wanted, int flow );

// A vanilla contract finished and was paid: take it from the employer's treasury.
void RiWorldEconContractPaid ( const char *company, int credits );

// Contract board: the pay factor for an employer (1 = unchanged) and committing its weekly budget.
double RiWorldEconPayFactor ( const char *company );
void   RiWorldEconEscrow ( const char *company, int credits );

// The bot commands, callable directly (smoke tests use them like the bot does): "econ ..." and "stock ...".
std::string RiWorldEconBot ( const char *command, const std::string &args );

// ---- Shared by the bot commands and the command layer (reimagined/cmd/cmd_world.cpp) ----
// Callers run RiWorldEconTick first so the numbers are current.

struct RiEconCompanyInfo                    // what "econ company" and econ.company show
{
    std::string name, sector, life, stress;
    double price, dayChangePct, runway, cash, budget, hiring, pay, standing;
    int rating, owned;
    bool trading;
    RiEconCompanyInfo () : price ( 0 ), dayChangePct ( 0 ), runway ( 0 ), cash ( 0 ), budget ( 0 ), hiring ( 1 ), pay ( 1 ), standing ( 0 ), rating ( 0 ), owned ( 0 ), trading ( false ) {}
};
bool RiWorldEconCompanyInfo ( int index, RiEconCompanyInfo &out );        // index into the market; false when out of range

struct RiEconNewsItem { int index, type; std::string date, headline, details, company; RiEconNewsItem () : index ( 0 ), type ( 0 ) {} };
bool RiWorldEconNews ( int max, std::vector<RiEconNewsItem> &out );        // newest first; false: no Uplink company

struct RiStockHolding { std::string company; int shares, paid; double price; RiStockHolding () : shares ( 0 ), paid ( 0 ), price ( 0 ) {} };
void RiWorldEconPortfolio ( std::vector<RiStockHolding> &out );            // listed companies the player holds shares in

// Buys (qty > 0) or sells (qty < 0) shares through RiTradeShares, the trading screen's path.
enum { RI_STOCK_OK = 0, RI_STOCK_NO_GAME, RI_STOCK_UNKNOWN_COMPANY, RI_STOCK_BAD_QTY, RI_STOCK_NO_SHARES, RI_STOCK_REFUSED };
struct RiStockTradeInfo
{
    int trade;                              // RI_TRADE_* from RiTradeShares (RI_STOCK_REFUSED: why)
    int qty;                                // shares actually traded, signed (a sale is capped at what is owned)
    int balanceBefore, balance, owned;
    RiStockTradeInfo () : trade ( 0 ), qty ( 0 ), balanceBefore ( 0 ), balance ( 0 ), owned ( 0 ) {}
};
int RiWorldEconTrade ( const char *company, int qty, RiStockTradeInfo &info );     // RI_STOCK_*

// Registers hooks with the market. Idempotent; called by the tick and the save-reset.
void RiWorldEconInstall ();

#endif
