/*

  ReImagined: C5 one-off puzzle hacks, game side and trigger API.

  Puzzles are hand-made layouts (data/puzzles/ JSON, rules in c5logic.h)
  shown on a PuzzleHackScreen (c5screen.h). They are placed on computers by
  name, either by the story (B3 beats call RiC5Place / RiC5PlaceBreach) or by
  C5's own rules for the two classic special missions (ARCInfiltration and
  Darwin) when option "game_c5_classic_story" was on at agent creation.

  Placing is lazy and idempotent: calling it again for the same puzzle and
  computer does nothing. A placed puzzle *gates* a screen: by default the
  computer's file server screen is moved aside and the puzzle takes its
  index, so every menu, LAN link or bookmark that led to the file server now
  leads to the puzzle. Solving swaps the original screen back.

  Progress (maze position and tokens, switchboard patches, forensics order,
  breach arming and schedule) is kept in the "C5.puzzles" save block, so a
  long puzzle survives disconnects. See docs/reimagined/PUZZLES.md.

  */

#ifndef _included_reimagined_c5game_h
#define _included_reimagined_c5game_h

#include <string>

class Computer;
struct RiC5PuzzleDef;


// ---- Trigger API (for the story engine and mods) ---------------------------------

// Places a puzzle on a computer (by name or IP). 'node' is the breach node
// index (0 for other kinds). 'gatescreen' is the screen index the puzzle
// gates; -1 picks the computer's first file server screen (or, if it has none,
// adds the puzzle as a screen of its own). Returns the puzzle's screen index,
// or -1 if the puzzle or computer is unknown.
int  RiC5Place ( const char *computer, const char *puzzleid, int node = 0, int gatescreen = -1 );

// Places every node of a Coordinated Breach, one computer per node, in order.
bool RiC5PlaceBreach ( const char *puzzleid, const char * const *computers, int count );
// Takes a placed puzzle away again without solving it (the story moved on another way): the
// gated screen goes back where it was. False if it is not placed there (or is already solved).
bool RiC5Unplace ( const char *computer, const char *puzzleid );

// Story variables used in a puzzle's texts ("{mole}" -> a cast name). Set them
// before the player first opens the puzzle; they are saved with it.
void RiC5SetVariable ( const char *puzzleid, const char *name, const char *value );

bool        RiC5IsSolved        ( const char *puzzleid );
int         RiC5Failures        ( const char *puzzleid );
bool        RiC5FallbackOffered ( const char *puzzleid );      // failures reached the def's fallback_after
const char *RiC5Answer          ( const char *puzzleid );      // forensics: the name submitted ("" otherwise)
bool        RiC5AnswerCorrect   ( const char *puzzleid );      // forensics: it was the layout's answer

// Forgets a puzzle's progress and failures (a failed breach that resets).
void RiC5ResetPuzzle ( const char *puzzleid );

// Story listeners: called when a puzzle is solved, fails, or reaches its fallback.
#define RI_C5_EVENT_SOLVED      0
#define RI_C5_EVENT_FAILED      1
#define RI_C5_EVENT_FALLBACK    2
typedef void (*RiC5Listener) ( const char *puzzleid, int event, const char *answer );
void RiC5AddListener ( RiC5Listener fn );

// True if this agent gets the classic-mission puzzles (decided at creation).
bool RiC5ClassicStoryOn ();


// ---- Game hooks ----------------------------------------------------------------------

void RiC5OnNewGame ();                          // Game::NewGame
void RiC5OnPlayerConnect ( Computer *comp );    // Connection::Connect, before the first screen


// ---- For the puzzle screens ----------------------------------------------------------

void                 RiC5EnsureLoaded ();
const RiC5PuzzleDef *RiC5Def ( const char *puzzleid );
unsigned int         RiC5Seed ( const char *puzzleid );
std::string          RiC5Progress ( const char *puzzleid );
void                 RiC5SetProgress ( const char *puzzleid, const std::string &progress );
// Applies this puzzle's story variables to every layout load until the guard ends.
struct RiC5VarsGuard { explicit RiC5VarsGuard ( const char *puzzleid ); ~RiC5VarsGuard (); };

// A failed attempt: counts it, trace penalty on 'comp', hint mail and fallback when due.
void RiC5RecordFailure ( const char *puzzleid, Computer *comp );
// Solved: stats, achievements, listeners. 'answer' for forensics, 'correct' if it was right.
void RiC5RecordSolved ( const char *puzzleid, const char *answer, bool correct, bool perfect );

// Puts gated screens back on 'comp' for every solved puzzle there (solving, and later connects).
void RiC5UngateSolved ( Computer *comp );

// Absolute game time in seconds (for the breach window).
int RiC5Now ();

// Copies a file to the player's gateway memory. False if there is no room.
bool RiC5CopyToGateway ( const char *title, int size );

#endif
