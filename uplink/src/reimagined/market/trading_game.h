/*

  ReImagined: player trading inside the game. trading.h has the rules; this is
  the money, the mails, the hooks and the "B5.trading" save block.

  Design: docs/reimagined/TRADING.md

  Every function returns a RiTradeResult (trading.h); RiTradeResultText turns
  one into a translated sentence for a status line.

  */

#ifndef _included_reimagined_trading_game_h
#define _included_reimagined_trading_game_h

#include "reimagined/market/trading.h"

// --- Shares (the vanilla holding in Player::shares) ----------------------------

int RiTradeShares ( const char *company, int qty );             // > 0 buy, < 0 sell
int RiTradeSharesOwned ( const char *company );
int RiTradeMaxSharesAffordable ( const char *company );

// --- Options -----------------------------------------------------------------------

// strikeSlot 0 .. RI_TRADE_NUM_STRIKES-1, expirySlot 0 .. RI_TRADE_NUM_EXPIRIES-1.
// Quote checks an order and reports what it would cost; Buy places it.
int RiTradeQuoteOption ( const char *company, int kind, int strikeSlot, int expirySlot, int qty, int *cost, double *strike = NULL );
int RiTradeBuyOption   ( const char *company, int kind, int strikeSlot, int expirySlot, int qty, int *cost = NULL );
int RiTradeCloseOption ( int id, int *payout = NULL );

// The most shares one more option on this company may cover (0 = limit reached).
int RiTradeOptionRoom ( const char *company );

const char *RiTradeResultText ( int result );

// The player's Uplink rating level (0 ..), which sets the exposure limit.
int RiTradeRatingLevel ();

// --- Engine hooks ---------------------------------------------------------------------

// From Player::TradeShares, after a trade went through.
void RiTradingOnShareTrade ( const char *company, int qty, int price );

// Once a game hour (from the market tick): expiries and the regulator.
void RiTradingTick ();

#endif
