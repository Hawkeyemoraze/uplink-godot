/*

  ReImagined: bounce routing, the part that touches the game
  (docs/reimagined/design/BOUNCE_ROUTING.md, player guide docs/reimagined/BOUNCE.md).

  Rules are in bouncerules.h. This file builds RiBounceFacts from the world,
  checks routes before they are dialled, and keeps the "A4.bounce" save block.

  */

#ifndef _included_reimagined_bounce_game_h
#define _included_reimagined_bounce_game_h

#include <string>
#include <vector>

#include "reimagined/bounce/bouncerules.h"

const RiBounceConfig &RiBounceConf ();
RiBounceState        &RiBounceGetState ();
bool                  RiBounceEnforced ();          // C6 knob "bounce_knowledge"

// What the game knows about the server at 'ip'. targetIp: the route's target, for the
// trace seconds (NULL or "": no target, traceSeconds stays 0).
RiBounceFacts RiBounceFactsFor ( const char *ip, const char *targetIp );
int           RiBounceOwned ( const char *ip );     // RI_BOUNCE_OWN_*

// Short player-facing text for a RiBounceCheck result about 'ip' ("" for RI_BOUNCE_OK).
std::string RiBounceReasonText ( int reason, const char *ip );

// Checks every bounce of a route (gateway first, target last; the gateway and the target
// themselves are not checked). On refusal 'err' names the first hop that fails and why.
bool RiBounceCheckRoute ( const std::vector<std::string> &ips, std::string &err );
// The same for the route currently built in the player's connection.
bool RiBounceCheckPlayerRoute ( std::string &err );

// ---- planner and route facts (bounce_game.cpp) ----------------------------------------------

// Plans a route to 'targetIp' from the player's links. On success 'ips' is the whole route
// (gateway first, target last). Returns false with 'err' if there is no target or nothing usable
// (an empty plan with a target is still a valid direct route: returns true).
bool RiBouncePlanRoute ( const char *targetIp, int mode, int maxHops,
                         std::vector<std::string> &ips, RiBouncePlanResult &result, std::string &err );

// Totals for a route (gateway first, target last).
struct RiBounceRouteInfo
{
    int    hops;            // bounces between gateway and target
    double traceSeconds;    // whole trace, including the step through the gateway
    int    logsBack;
    double latencyMs;
    double bandwidth;       // factor 0..1
    RiBounceRouteInfo () : hops ( 0 ), traceSeconds ( 0 ), logsBack ( 0 ), latencyMs ( 0 ), bandwidth ( 1 ) {}
};
RiBounceRouteInfo RiBounceRouteInfoFor ( const std::vector<std::string> &ips );
void RiBouncePlayerRouteIps ( std::vector<std::string> &ips );

std::string RiBounceFormatSeconds ( double seconds );      // "3m 10s"

// ---- world map (bounce_panel.cpp) ---------------------------------------------------------

void RiBounceWorldMapCreate ( int x1, int y1, int w, int h );     // after the large map's own buttons
void RiBounceWorldMapRemove ();
void RiBounceWorldMapUpdate ();                                   // every frame while the large map is up
// Marks a server the player can't bounce through (called from DrawLocation; cheap, cached).
void RiBounceDrawMark ( const char *ip, int x, int y, int w, int h );
void RiBouncePlannerOpen ();
void RiBouncePlannerClose ();

#endif
