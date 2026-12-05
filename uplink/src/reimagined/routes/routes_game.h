/*

  ReImagined: A4 game glue (connection hooks, credential hooks, routes panel, one-click reconnect)

  */

#ifndef _included_reimagined_routes_game_h
#define _included_reimagined_routes_game_h

#include <string>

class Connection;

// Called from Connection::Connect for the player's connection.
void RiRoutesOnPlayerConnect ( Connection *connection );

// Called when a login works: userid screens pass the name, password-only screens "".
void RiCredsOnLoginSuccess ( const char *ip, const char *user, const char *pass );

// Remembered-login buttons for a password / user id screen (remote interface).
// userid=false: password-only screen (click fills the box, the screen's own check proceeds).
// userid=true : click fills name and code and presses Return (proceeds).
void RiCredsCreateButtons ( const char *ip, int x, int y, int w, bool userid );
void RiCredsRemoveButtons ();

// One click: rebuild the last route and dial it. Returns false (with a message box) if it can't.
bool RiRouteReconnectLast ();

// For the Script Daemon: the same two actions, but a refusal comes back as text
// instead of a message box. Named routes are matched like the panel (case-insensitive).
bool RiRouteReconnectLastQuiet ( std::string &err );
bool RiRouteConnectNamed ( const char *name, std::string &err );

// World map (large) buttons: create after the map's own buttons, remove with them.
void RiRoutesWorldMapCreate ( int x1, int y1 );
void RiRoutesWorldMapRemove ();

void RiRoutesPanelOpen ();
void RiRoutesPanelClose ();

#endif
