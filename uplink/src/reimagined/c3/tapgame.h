// ReImagined (C3): Route Tap, engine side. Rules and state: taprules.h.
#ifndef _included_tapgame_h
#define _included_tapgame_h

// Installs a tap on ip, a bounce server of the player's current connection.
// Returns RI_TAPINSTALL_* (taprules.h). On success leaves a suspicious log on the
// server and makes sure the daily sweep is scheduled.
int RiTapInstallOnRoute ( const char *ip, float version );

#endif
