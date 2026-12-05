// ReImagined (F-COND): the real game behind the condition language (see cond.h).

#ifndef _included_reimagined_cond_game_h
#define _included_reimagined_cond_game_h

#include <string>

class Computer;
class Record;

// Installs the game world as the condition world. Called once at start-up (RiStoryInit).
void RiCondGameInstall ();

// A computer by name or IP address; NULL if there is none.
Computer *RiCondFindComputer ( const std::string &nameOrIp );

// The record with this name (first field) on a computer; NULL if there is none.
Record *RiCondFindRecord ( Computer *comp, const std::string &name );

// Minutes of the current game date (RiCondMinutes); 0 without a world.
long long RiCondGameNow ();

// Names for { "screen_open": "name" }. The vanilla screens are built in; a feature adds its own.
void RiCondRegisterScreenName ( const char *name, int localscreencode );

// F-HEAT and F-DIFF are built by other features; they plug in here. Until then heat is 0
// and the difficulty is "agent" (1).
void RiCondSetHeatProvider ( int (*fn) ( const char *faction ) );
void RiCondSetDifficultyProvider ( int (*fn) () );

#endif
