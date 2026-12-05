// ReImagined (C8): shared game-side helpers for the underground features.

#ifndef _included_reimagined_c8_game_h
#define _included_reimagined_c8_game_h

#include <string>

#include "reimagined/c8/c8rules.h"

const RiC8Tuning &RiC8GetTuning ();         // data/c8/*.json, loaded on first use
void              RiC8ReloadTuning ();      // tests and the smoke harness

bool      RiC8GameUp ();                    // a world with a player exists
long long RiC8HourNow ();                   // game hours since year 0 (same clock as the B5 market)
long long RiC8DayNow ();
float     RiC8InstalledVersion ( const char *program );     // best version in the player's memory, 0 if none
long long RiC8PlayerBalance ();
// Shared with C7: how valuable a company is, from its B5 share price against the market median
// (RiValuationFactor in c8rules.h): 0.6 .. 2.0, 1.0 when it is not listed.
double    RiUndergroundValuationFactor ( const char *company );     // exchange.cpp

void      RiC8SendMail ( const char *from, const std::string &subject, const std::string &body );

#endif
