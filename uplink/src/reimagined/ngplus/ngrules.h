// ReImagined (B3): New Game+ rules. No engine dependencies (unit tested in ri_ngplus_tests).
//
// The profile file ngplus.txt ("key value" per line, next to lifetime_stats.txt) remembers
// which endings any agent of this profile reached, the highest New Game+ level finished and
// who the last agent to reach an ending was. Nothing in it belongs to one save.

#ifndef _included_reimagined_ngrules_h
#define _included_reimagined_ngrules_h

#include <map>
#include <set>
#include <string>
#include <vector>

struct RiNgProfile
{
    RiNgProfile () : maxLevel ( -1 ) {}
    std::set<std::string> endings;
    int         maxLevel;               // highest level an ending was reached at; -1: none yet
    std::string lastHandle, lastEnding, lastDate;

    bool Any () const { return !endings.empty (); }
};

bool RiNgProfileRead  ( const std::string &path, RiNgProfile &out );         // false if there is no file (out is empty)
bool RiNgProfileWrite ( const std::string &path, const RiNgProfile &p );
// Records an ending reached by an agent playing at 'level'. Returns true if anything changed.
bool RiNgProfileRecord ( RiNgProfile &p, const std::string &ending, int level, const std::string &handle, const std::string &date );

struct RiNgLevels
{
    RiNgLevels () : maxLevel ( 3 ), traceSpeedPerLevel ( -0.10 ), securityPerLevel ( 1 ), paymentPerLevel ( 0.10 ), aggressionPerLevel ( 0.25 ) {}
    int    maxLevel;
    double traceSpeedPerLevel;
    int    securityPerLevel;
    double paymentPerLevel;
    double aggressionPerLevel;
};

int RiNgHighestLevel ( const RiNgProfile &p, const RiNgLevels &l );         // 0: New Game+ not available; else 1 .. maxLevel
int RiNgPerkSlots    ( const RiNgProfile &p );                              // 0 without an ending; 1, +1 per further distinct ending, at most 3
// Seconds per trace step at this level (smaller is faster). Values of 0 or less (no trace) are kept.
int RiNgTraceSpeed   ( int tracespeed, int level, const RiNgLevels &l );
int RiNgSecurityLevel( int securitylevel, int level, const RiNgLevels &l ); // capped at 5
int RiNgPayment      ( int payment, int level, const RiNgLevels &l );
double RiNgAggression( int level, const RiNgLevels &l );                    // multiplier for C1

#endif
