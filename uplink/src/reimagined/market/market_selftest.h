// ReImagined: in-game self test of the living market (used by the smoke tests).

#ifndef _included_reimagined_market_selftest_h
#define _included_reimagined_market_selftest_h

#include <string>

// Returns false and fills 'report' with the first problem found. Leaves the
// market, the clock and the news list as they were.
bool RiMarketSelfTest ( std::string &report );

#endif
