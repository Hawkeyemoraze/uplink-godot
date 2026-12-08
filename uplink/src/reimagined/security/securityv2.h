/*

  ReImagined: B2 Security v2 systems (game side).

  Data:     data/security/ (JSON) -> securitydefs.h (loaded on first use)
  Screen:   SecurityPuzzleScreen (puzzlescreen.h), one per placed system
  UI:       SecurityPuzzleScreenInterface, which hosts a puzzle *kind*
  Kinds:    "lightsout" (kind_lightsout.cpp), "progression" (kind_progression.cpp)
  Tools:    VDPIN_Breaker, Sequence_Analyser (securityv2_tools.cpp)
  Placing:  lazily, when the player first connects to a computer, from the
            placement rules in the data. Only in games started with this
            feature (old saves keep their computers as they are).

  A new puzzle kind is a subclass of RiPuzzle registered with
  RI_REGISTER_PUZZLE_KIND ( "name", Class ). Data files then use it as
  "kind": "name". See docs/reimagined/SECURITY_V2.md.

  */

#ifndef _included_reimagined_securityv2_h
#define _included_reimagined_securityv2_h

#include <stddef.h>

#include "reimagined/core/registrar.h"
#include "reimagined/security/puzzlelogic.h"
#include "reimagined/security/securitydefs.h"
#include "reimagined/data/rijson.h"

class Computer;
class SecurityPuzzleScreen;


// ---- Puzzle kinds ------------------------------------------------------------

// What a puzzle can ask of the screen hosting it.
class RiPuzzleHost
{
public:
	virtual ~RiPuzzleHost () {}

	// A cell/button was clicked. Returns true if the click went to a cracking
	// program the player had selected (then the puzzle must not treat it as a move).
	virtual bool OfferToTool ( const char *buttonname ) = 0;

	// The player used up their attempts: applies the trace penalty.
	virtual void Lockout () = 0;

	// Ask the host to check Solved() and move on.
	virtual void CheckSolved () = 0;
};

class RiPuzzle
{
public:
	virtual ~RiPuzzle () {}

	// Builds a fresh puzzle. Called once, before CreateWidgets.
	virtual void Generate ( const RiSecSystemDef &def, int difficulty, RiRng &rng ) = 0;

	// Registers Eclipse buttons inside the given area. Prefix names "ri_b2_".
	virtual void CreateWidgets ( RiPuzzleHost *host, int x, int y, int w, int h ) = 0;
	virtual void RemoveWidgets () = 0;
	virtual void Update () {}

	virtual bool Solved () const = 0;

	// One line under the puzzle, e.g. "MOVES 3 / 24".
	virtual void StatusLine ( char *buf, size_t size ) const = 0;

	// Cracking software: number of steps left, and do one step (a press, a
	// register...). Steps must lead to Solved().
	virtual int  ToolStepsLeft () const = 0;
	virtual void ToolStep () = 0;

	// What the player sees, for the commands (puzzle.view board) and a front end that draws it itself:
	// the cells, rows or choices and the control (button name) that plays each. Nothing the player
	// can't see on screen (no answers, no solution).
	virtual void Board ( RiJson &out ) const { (void) out; }
};

typedef RiPuzzle *(*RiPuzzleFactory) ();

bool      RiRegisterPuzzleKind ( const char *kind, RiPuzzleFactory factory );
bool      RiHasPuzzleKind      ( const char *kind );
RiPuzzle *RiCreatePuzzle       ( const char *kind );       // NULL when unknown

struct RiPuzzleKindRegistrar
{
	RiPuzzleKindRegistrar ( const char *kind, RiPuzzleFactory factory ) { RiRegisterPuzzleKind ( kind, factory ); }
};

#define RI_REGISTER_PUZZLE_KIND(kind, Class) \
	static RiPuzzleKindRegistrar RI_UNIQUE_NAME(ri_puzzlekind_) ( kind, []() -> RiPuzzle * { return new Class (); } )


// ---- Data --------------------------------------------------------------------

// Loads the data/security/ JSON files the first time it is called (after mods are mounted).
void RiSecurityV2EnsureLoaded ();

// The definition behind a placed screen, or NULL if a mod that defined it is gone.
const RiSecSystemDef *RiSecurityV2Def ( const SecurityPuzzleScreen *screen );


// ---- Game hooks --------------------------------------------------------------

// Game::NewGame, after the world is generated: turns placement on for this game.
void RiSecurityV2OnNewGame ();

// Connection::Connect for the player, before the first screen runs: places
// the systems the data assigns to this computer (once; later calls no-op).
void RiSecurityV2OnPlayerConnect ( Computer *comp );

// Places systems on one computer now (also used by the smoke test). Returns
// the number of screens added.
int RiSecurityV2Install ( Computer *comp, bool force );

// Places one system by its data id ("vdpin", "patternlock") on every high-security gate of
// 'comp' that does not have it yet, at 'difficulty' (the dev cheat "puzzles" and bot tests).
// Returns the number of screens added (0: unknown id, no gate, or already there).
int RiSecurityV2InstallSystem ( Computer *comp, const char *id, int difficulty );


// ---- Trace -------------------------------------------------------------------

// Starts a trace on the player if 'comp' runs an active monitor (like Decypher).
void RiSecurityV2TraceIfMonitored ( Computer *comp );

// Lockout penalty: starts a trace if none is running, otherwise brings the
// next trace hop 'seconds' closer.
void RiSecurityV2TracePenalty ( Computer *comp, int seconds );

#endif
