/*

  ReImagined: named bounce routes, last route, remembered credentials (task A4)

  Data model only (no game dependencies, unit tested). Everything is stored in
  the save's extension chunk ("A4.routes", "A4.creds"), so each agent has its own.

  Routes     named lists of IPs, source to target order, as in Connection::vlocations.
             At most RI_ROUTES_MAX; saving under an existing name replaces it.
  Last route the route of the player's most recent connection (one-click reconnect).
  Creds      per server IP, the logins that worked (user may be empty for
             password-only screens), most recently used first, at most
             RI_CREDS_PER_IP per server.

  */

#ifndef _included_reimagined_routes_h
#define _included_reimagined_routes_h

#include <string>
#include <vector>

#define RI_ROUTES_MAX           40
#define RI_ROUTE_HOPS_MAX       30
#define RI_ROUTE_NAME_MAX       24
#define RI_CREDS_PER_IP         6
#define RI_CRED_IPS_MAX         500

struct RiRoute
{
    std::string              name;
    std::vector<std::string> ips;
};

struct RiCred
{
    std::string user;       // "" for a password-only screen
    std::string pass;
};

// Same rules as save slot names: letters, digits, space, - _ ; trimmed; 24 chars.
bool RiRouteSanitizeName ( const char *in, std::string &out );

int            RiRouteCount ();
const RiRoute *RiRouteAt    ( int index );                 // in saved order
const RiRoute *RiRouteFind  ( const char *name );          // case-insensitive
// Returns false if the name is unusable, the route empty/too long, or the list is full.
bool           RiRouteSave   ( const char *name, const std::vector<std::string> &ips );
bool           RiRouteRemove ( const char *name );

const std::vector<std::string> &RiRouteLast ();
void           RiRouteNoteConnected ( const std::vector<std::string> &ips );

void                      RiCredRemember ( const char *ip, const char *user, const char *pass );
const std::vector<RiCred> *RiCredGet     ( const char *ip );   // NULL if none
bool                      RiCredForget   ( const char *ip, int index );

void RiRoutesResetAll ();       // also what a new game gets

#endif
