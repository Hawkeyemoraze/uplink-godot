/*

  ReImagined: C5 one-off puzzle hacks, the computer screen that hosts a puzzle.

  Stores which puzzle it shows (data id), the breach node, and how it is
  wired into the computer:

    gated      the puzzle sits at 'gateindex', where another screen (usually
               the file server) used to be; that screen now lives at
               'asideindex'. Solving puts it back and the puzzle moves aside.
    standalone 'gateindex' and 'asideindex' are -1; solving goes on to
               'nextpage' if it is set, otherwise the screen just reports success.

  Saved inside the computer with its own OID (OID_RI_C5_PUZZLESCREEN).

  */

#ifndef _included_reimagined_c5screen_h
#define _included_reimagined_c5screen_h

#include "world/computer/computerscreen/computerscreen.h"

#define SIZE_RI_C5_PUZZLE_ID   64

class PuzzleHackScreen : public ComputerScreen
{

public:

	char puzzleid [SIZE_RI_C5_PUZZLE_ID];
	int  node;                  // breach node index (0 otherwise)
	int  gateindex;             // the index this puzzle gates (-1: standalone)
	int  asideindex;            // where the gated screen was moved (-1: none)
	int  nextpage;              // standalone: where to go once solved (-1: stay)

public:

	PuzzleHackScreen ();
	virtual ~PuzzleHackScreen ();

	void SetPuzzle   ( const char *newpuzzleid );
	void SetNode     ( int newnode );
	void SetGate     ( int newgateindex, int newasideindex );
	void SetNextPage ( int newnextpage );

	bool  Load  ( FILE *file );
	void  Save  ( FILE *file );
	void  Print ();

	char *GetID ();
	int   GetOBJECTID ();

};

#endif
