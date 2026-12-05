// ReImagined: B2 Security v2 puzzle computer screen. See puzzlescreen.h.

#include <stdio.h>
#include <string.h>

#include "app/serialise.h"

#include "reimagined/core/objectregistry.h"
#include "reimagined/security/puzzlescreen.h"
#include "reimagined/security/securitydefs.h"
#include "reimagined/security/securityv2_ids.h"

#include "mmgr.h"

RI_REGISTER_UPLINK_OBJECT ( OID_RI_SECURITYPUZZLESCREEN, SecurityPuzzleScreen );

SecurityPuzzleScreen::SecurityPuzzleScreen ()
{
	systemid [0] = '\0';
	mode = RI_SECV2_MODE_HIGHSECURITY;
	difficulty = 1;
	nextpage = -1;
	returnpage = -1;
}

SecurityPuzzleScreen::~SecurityPuzzleScreen ()
{
}

void SecurityPuzzleScreen::SetSystem ( const char *newsystemid )
{
	snprintf ( systemid, sizeof ( systemid ), "%s", newsystemid ? newsystemid : "" );
}

void SecurityPuzzleScreen::SetMode ( int newmode )             { mode = newmode; }
void SecurityPuzzleScreen::SetNextPage ( int newnextpage )     { nextpage = newnextpage; }
void SecurityPuzzleScreen::SetReturnPage ( int newreturnpage ) { returnpage = newreturnpage; }

void SecurityPuzzleScreen::SetDifficulty ( int newdifficulty )
{
	if ( newdifficulty < 1 ) newdifficulty = 1;
	if ( newdifficulty > RI_SECV2_MAX_DIFFICULTY ) newdifficulty = RI_SECV2_MAX_DIFFICULTY;
	difficulty = newdifficulty;
}

bool SecurityPuzzleScreen::Load ( FILE *file )
{
	LoadID ( file );

	if ( !ComputerScreen::Load ( file ) ) return false;

	if ( !LoadDynamicStringStatic ( systemid, SIZE_RI_SECURITYSYSTEM_ID, file ) ) return false;
	if ( !FileReadData ( &mode,       sizeof ( mode ),       1, file ) ) return false;
	if ( !FileReadData ( &difficulty, sizeof ( difficulty ), 1, file ) ) return false;
	if ( !FileReadData ( &nextpage,   sizeof ( nextpage ),   1, file ) ) return false;
	if ( !FileReadData ( &returnpage, sizeof ( returnpage ), 1, file ) ) return false;

	LoadID_END ( file );

	return true;
}

void SecurityPuzzleScreen::Save ( FILE *file )
{
	SaveID ( file );

	ComputerScreen::Save ( file );

	SaveDynamicString ( systemid, SIZE_RI_SECURITYSYSTEM_ID, file );
	fwrite ( &mode,       sizeof ( mode ),       1, file );
	fwrite ( &difficulty, sizeof ( difficulty ), 1, file );
	fwrite ( &nextpage,   sizeof ( nextpage ),   1, file );
	fwrite ( &returnpage, sizeof ( returnpage ), 1, file );

	SaveID_END ( file );
}

void SecurityPuzzleScreen::Print ()
{
	printf ( "SecurityPuzzleScreen : \n" );
	ComputerScreen::Print ();
	printf ( "\tSystem:%s, Mode:%d, Difficulty:%d, NextPage:%d, ReturnPage:%d\n",
	         systemid, mode, difficulty, nextpage, returnpage );
}

char *SecurityPuzzleScreen::GetID ()
{
	return (char *) "RI_SECPZ";
}

int SecurityPuzzleScreen::GetOBJECTID ()
{
	return OID_RI_SECURITYPUZZLESCREEN;
}
