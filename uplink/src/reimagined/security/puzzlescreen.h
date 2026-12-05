/*

  ReImagined: B2 Security v2, the computer screen that hosts a puzzle.

  One class for every Security v2 system: it stores which system it is
  (the data id, e.g. "vdpin"), its difficulty and where it leads. The
  puzzle itself is built fresh each time the screen opens, like the
  vanilla cypher screen. Saved inside the computer with its own OID
  (OID_RI_SECURITYPUZZLESCREEN, registered in the object registry).

  */

#ifndef _included_reimagined_puzzlescreen_h
#define _included_reimagined_puzzlescreen_h

#include "world/computer/computerscreen/computerscreen.h"

#define SIZE_RI_SECURITYSYSTEM_ID   64

class SecurityPuzzleScreen : public ComputerScreen
{

public:

	char systemid [SIZE_RI_SECURITYSYSTEM_ID];
	int  mode;                  // RI_SECV2_MODE_* (securitydefs.h)
	int  difficulty;            // 1..5
	int  nextpage;              // high-security mode: the high-security screen; after-login: the login's old target
	int  returnpage;            // high-security mode: where Cancel goes (-1: no Cancel button)

public:

	SecurityPuzzleScreen ();
	virtual ~SecurityPuzzleScreen ();

	void SetSystem     ( const char *newsystemid );
	void SetMode       ( int newmode );
	void SetDifficulty ( int newdifficulty );
	void SetNextPage   ( int newnextpage );
	void SetReturnPage ( int newreturnpage );

	// Common functions

	bool  Load  ( FILE *file );
	void  Save  ( FILE *file );
	void  Print ();

	char *GetID ();
	int   GetOBJECTID ();

};

#endif
