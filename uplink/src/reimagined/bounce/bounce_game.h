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

#endif
