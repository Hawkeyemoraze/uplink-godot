/*

  ReImagined: lifetime stat counters (cheap groundwork for A10)

  Profile-wide counters that outlive any single agent, kept in a small text
  file (<userdir>/lifetime_stats.txt, "key value" per line) outside the save.
  Features bump counters with RiStatAdd ( "saves", 1 ); A10 will build the
  stats page and achievements on top. Keys are free-form ASCII (no spaces),
  prefix with your slot name, e.g. "a3.saves", "a4.routes_connected".

  The file is loaded lazily and written by RiStatsFlush (called after every
  save and at exit), never on every increment.

  */

#ifndef _included_reimagined_lifestats_h
#define _included_reimagined_lifestats_h

#include <string>
#include <map>

void RiStatsSetFile ( const char *path );              // set once at start-up; also reloads
void RiStatAdd      ( const char *key, long long amount = 1 );
void RiStatMax      ( const char *key, long long value );
long long RiStatGet ( const char *key );
const std::map<std::string, long long> &RiStatsAll ();
void RiStatsFlush   ();                                // writes only if something changed

#endif
