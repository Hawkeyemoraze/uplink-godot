// ReImagined: C5 puzzle hack computer screen. See c5screen.h.

#include <stdio.h>
#include <string.h>

#include "app/serialise.h"

#include "reimagined/core/objectregistry.h"
#include "reimagined/puzzles/c5ids.h"
#include "reimagined/puzzles/c5screen.h"

#include "mmgr.h"

RI_REGISTER_UPLINK_OBJECT ( OID_RI_C5_PUZZLESCREEN, PuzzleHackScreen );

PuzzleHackScreen::PuzzleHackScreen ()
{
	puzzleid [0] = '\0';
	node = 0;
	gateindex = -1;
	asideindex = -1;
	nextpage = -1;
}

PuzzleHackScreen::~PuzzleHackScreen ()
{
}

void PuzzleHackScreen::SetPuzzle ( const char *newpuzzleid )
{
	snprintf ( puzzleid, sizeof ( puzzleid ), "%s", newpuzzleid ? newpuzzleid : "" );
}

void PuzzleHackScreen::SetNode ( int newnode )               { node = newnode < 0 ? 0 : newnode; }
void PuzzleHackScreen::SetNextPage ( int newnextpage )       { nextpage = newnextpage; }

void PuzzleHackScreen::SetGate ( int newgateindex, int newasideindex )
{
	gateindex = newgateindex;
	asideindex = newasideindex;
}

bool PuzzleHackScreen::Load ( FILE *file )
{
	LoadID ( file );

	if ( !ComputerScreen::Load ( file ) ) return false;

	if ( !LoadDynamicStringStatic ( puzzleid, SIZE_RI_C5_PUZZLE_ID, file ) ) return false;
	if ( !FileReadData ( &node,       sizeof ( node ),       1, file ) ) return false;
	if ( !FileReadData ( &gateindex,  sizeof ( gateindex ),  1, file ) ) return false;
	if ( !FileReadData ( &asideindex, sizeof ( asideindex ), 1, file ) ) return false;
	if ( !FileReadData ( &nextpage,   sizeof ( nextpage ),   1, file ) ) return false;

	LoadID_END ( file );

	return true;
}

void PuzzleHackScreen::Save ( FILE *file )
{
	SaveID ( file );

	ComputerScreen::Save ( file );

	SaveDynamicString ( puzzleid, SIZE_RI_C5_PUZZLE_ID, file );
	fwrite ( &node,       sizeof ( node ),       1, file );
	fwrite ( &gateindex,  sizeof ( gateindex ),  1, file );
	fwrite ( &asideindex, sizeof ( asideindex ), 1, file );
	fwrite ( &nextpage,   sizeof ( nextpage ),   1, file );

	SaveID_END ( file );
}

void PuzzleHackScreen::Print ()
{
	printf ( "PuzzleHackScreen : \n" );
	ComputerScreen::Print ();
	printf ( "\tPuzzle:%s, Node:%d, Gate:%d, Aside:%d, NextPage:%d\n", puzzleid, node, gateindex, asideindex, nextpage );
}

char *PuzzleHackScreen::GetID ()
{
	return (char *) "RI_C5PZ";
}

int PuzzleHackScreen::GetOBJECTID ()
{
	return OID_RI_C5_PUZZLESCREEN;
}
