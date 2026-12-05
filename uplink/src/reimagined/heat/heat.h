/*

  ReImagined: heat (F-HEAT, docs/reimagined/design/FRAMEWORKS.md, docs/reimagined/HEAT.md)

  How angry each enemy is at the player, 0 .. 100 per faction key:

      "feds"                  law enforcement
      "corp:<company name>"   a company whose systems the player hit
      "agent:<agent name>"    a rival Uplink agent
      "faction:<id>"          story factions

  This file is the table only: no engine dependencies, unit tested. The
  game side (hooks, daily decay, the link to the reactive world of B5, the
  "HEAT.table" save block) is heat_game.cpp.

      RiHeatAdd ( "corp:Acme Systems", 8, "hacked" );
      int total = RiHeatTotal ();           // the player's notoriety as C1 and C6 see it

  */

#ifndef _included_reimagined_heat_h
#define _included_reimagined_heat_h

#include <stdio.h>
#include <string>
#include <vector>

#define RI_HEAT_MAX             100
#define RI_HEAT_KEY_MAX         160

#define RI_HEAT_KIND_OTHER      0
#define RI_HEAT_KIND_AGENT      1
#define RI_HEAT_KIND_CORP       2
#define RI_HEAT_KIND_FEDS       3
#define RI_HEAT_KIND_FACTION    4

struct RiHeatEntry
{
    std::string key;
    double      heat;
};

int         RiHeatGet    ( const char *key );                               // 0 for unknown keys
void        RiHeatAdd    ( const char *key, double amount, const char *reason = NULL );   // clamped to 0 .. 100
void        RiHeatSet    ( const char *key, double value );
void        RiHeatRaiseTo ( const char *key, double value );                // never lowers
int         RiHeatCount  ();
int         RiHeatTop    ( int n, std::vector<RiHeatEntry> &out );          // hottest first; returns out.size ()

// One number for "how notorious": the hottest faction, plus half of the
// second and a quarter of the third, capped at 100.
int         RiHeatTotal  ();

void        RiHeatDecay  ( double amount );                                 // every faction loses this much; cold entries are dropped
void        RiHeatClear  ();

int         RiHeatKind   ( const char *key );                               // RI_HEAT_KIND_*
std::string RiHeatName   ( const char *key );                               // key without its prefix ("feds" stays "feds")
std::string RiHeatKey    ( int kind, const char *name );                    // e.g. ( RI_HEAT_KIND_CORP, "Acme" ) -> "corp:Acme"

void        RiHeatSave   ( FILE *file );
bool        RiHeatLoad   ( FILE *file );

#endif
