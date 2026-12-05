/*

  ReImagined: random world events, strange encounters and side-mysteries (task B4).
  Design: docs/reimagined/MARKET.md §5

  Runs once per game day from a registered notification. World events move
  the living market and make the news; encounters are emails to the player
  (a tipster who is right two times in three, a misdirected admin login, a
  headhunter, a frightened insider, a blackmailer, a fan); three mysteries
  unfold over weeks through news stories and emails:

    the Phantom Trader      find the ledger a compliance officer points to
    Dead Man's Portfolio    own what a dead man owned and see what he knew
    the Numbers Station     digits by email that predict a sector's next day

  State is saved in the "B4.events" extension block.

  */

#ifndef _included_reimagined_worldevents_h
#define _included_reimagined_worldevents_h

#include <string>

// The daily roll (also called by the scheduler).
void RiWorldEventsDaily ();

// For tests and debugging: fire one world event (1 .. RiWorldEventsCount ())
// or encounter (101 ..) now, ignoring its cooldown. False if it could not run.
bool RiWorldEventsForce ( int id );
int  RiWorldEventsCount ();

// Stage of a mystery: 0 Phantom Trader, 1 Dead Man's Portfolio, 2 Numbers Station.
int  RiWorldEventsMysteryStage ( int mystery );
void RiWorldEventsNoteCollapse ();

// In-game self test used by the smoke tests. Restores its own state, the
// player's inbox and balance; the caller restores the market, clock and news.
bool RiWorldEventsSelfTest ( std::string &report );

#endif
