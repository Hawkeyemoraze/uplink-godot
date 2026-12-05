// ReImagined (A10): turns lifetime stat keys into display rows. No engine dependencies, unit tested.
#ifndef _included_statsrows_h
#define _included_statsrows_h

#include <string>
#include <map>
#include <vector>

struct RiStatRow { std::string label, value; };

// "h:mm" for seconds ("12:05"), e.g. 43500 -> "12:05"
std::string RiStatsFormatTime ( long long seconds );

// Rows for the stats page: known keys first with friendly labels (english), then every
// other key (except "ach.*") by name. Keys with value 0 are listed too only when
// includezero. The label of a known key comes from RiStatsKnownLabel.
void RiStatsBuildRows ( const std::map<std::string, long long> &stats, bool includezero, std::vector<RiStatRow> &rows );

// English label of a well-known key, or NULL. (The screen passes it through UT.)
const char *RiStatsKnownLabel ( const char *key );

#endif
