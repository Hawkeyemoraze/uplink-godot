// ReImagined (B4/B5): market pacing simulation.
//
// Runs the living market and the daily world events on the real game world for
// a few game months without a player, and reports per month how much happened:
// news stories by kind, market events by kind, mails to the player, companies
// suspended and liquidated, the lifestyle mix and the index. For checking the
// pacing without a playthrough:
//
//     tools/ci/smoke-linux.sh build/linux/bin build/smoke pacing
//     (report: build/smoke/pacing/pacing.log)
//
// Environment:
//     RI_PACING_MONTHS   game months to run (default 3, at most 24)
//     RI_PACING_HACKS    systems destroyed per month by an unseen hacker (default 0),
//                        to see how hard an active player shakes the market
//
// The world is left as the run ends (the smoke mode exits afterwards).

#ifndef _included_reimagined_market_pacing_h
#define _included_reimagined_market_pacing_h

#include <string>
#include <vector>

// lines: the report, one entry per line. Returns false (with 'error' set) when
// the pacing is outside the sanity limits.
bool RiMarketPacingRun ( std::vector<std::string> &lines, std::string &error );

#endif
