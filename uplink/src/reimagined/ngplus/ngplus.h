// ReImagined (B3): play-on after an ending, and New Game+. Rules: ngrules.h.
//
// Hooks (one line each in original files):
//   Game::NewGame, after the world is generated      RiNgOnNewGame ()
//   ScriptLibrary script 33 (agent registration)     RiNgApplyPerks ()
//   LoginInterface::Create / Remove                  RiNgPanelCreate ( x, y, draw ) / RiNgPanelRemove ()
//
// Endings arrive through RiStorySetEndingHook (story_game.h).

#ifndef _included_reimagined_ngplus_h
#define _included_reimagined_ngplus_h

#include <string>
#include <vector>

#include "reimagined/ngplus/ngrules.h"

class Button;

// ---- this agent (save block "B3.ngplus") ---------------------------------------------
int  RiNgLevel ();                                  // 0: an ordinary game
bool RiNgHasPerk ( const char *id );
bool RiNgInheritedEnding ( const char *id );        // an earlier agent of this profile reached it before this agent began
// For features that pay or attack: scaled by this agent's New Game+ level.
int    RiNgScalePayment ( int payment );
double RiNgAggressionScale ();

// ---- the profile ------------------------------------------------------------------------
const RiNgProfile &RiNgGetProfile ();               // read from <userdir>/ngplus.txt on first use
void RiNgReloadProfile ();
void RiNgEndingReached ( const char *id );          // records it, and sends the play-on mail for endings that continue

// ---- the choice made on the login screen, used by the next new game -----------------------
struct RiNgChoice { RiNgChoice () : level ( 0 ) {} int level; std::vector<std::string> perks; };
RiNgChoice &RiNgPendingChoice ();
int  RiNgPerkCount ();
const char *RiNgPerkId ( int index );
bool RiNgTogglePerk ( const char *id );             // false if there is no free slot

void RiNgOnNewGame ();
void RiNgApplyPerks ();
int  RiNgComputersAdjusted ();                      // how many systems the level overlay changed in this new world (smoke test)

void RiNgPanelCreate ( int x, int y, void (*draw) ( Button *, bool, bool ) );
void RiNgPanelRemove ();
void RiNgPanelRefresh ();                            // after ngplus.txt changed while the login screen is up

#endif
