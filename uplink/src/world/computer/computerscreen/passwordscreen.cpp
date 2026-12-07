// PasswordScreen.cpp: implementation of the PasswordScreen class.
//
//////////////////////////////////////////////////////////////////////

#include <string.h>
#include <stdio.h>

#include "gucci.h"

#include "game/game.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "world/computer/computerscreen/passwordscreen.h"

#include "mmgr.h"


PasswordScreen::PasswordScreen()
{

	nextpage = -1;
	difficulty = 1;
	password = "";		// ReImagined: RiString

}

PasswordScreen::~PasswordScreen()
{

}

void PasswordScreen::SetNextPage ( int newnextpage )
{

	nextpage = newnextpage;

}

void PasswordScreen::SetPassword ( const char *newpassword )		// ReImagined: const
{

	password = newpassword;		// ReImagined: RiString

}

void PasswordScreen::SetDifficulty ( int newdifficulty )
{

	difficulty = newdifficulty;

}

bool PasswordScreen::Load  ( FILE *file )
{

	LoadID ( file );

	if ( !ComputerScreen::Load ( file ) ) return false;

	if ( !FileReadData ( &nextpage, sizeof(nextpage), 1, file ) ) return false;

	// ReImagined: RiString password; saves older than SAV59 (fixed size) are no longer read.
	if ( !LoadDynamicStringPtr ( password, file ) ) return false;

	if ( !FileReadData ( &difficulty, sizeof(difficulty), 1, file ) ) return false;

	LoadID_END ( file );

	return true;

}

void PasswordScreen::Save  ( FILE *file )
{

	SaveID ( file );

	ComputerScreen::Save ( file );

	fwrite ( &nextpage, sizeof(nextpage), 1, file );
	SaveDynamicString ( password, file );		// ReImagined: RiString, no length limit
	fwrite ( &difficulty, sizeof(difficulty), 1, file );

	SaveID_END ( file );

}

void PasswordScreen::Print ()
{

	printf ( "PasswordScreen : \n" );
	ComputerScreen::Print ();
	printf ( "Nextpage = %d, Password = %s, Difficulty = %d\n", nextpage, password.c_str (), difficulty );		// ReImagined: .c_str () through "..."

}
	
char *PasswordScreen::GetID ()
{

	return "SCR_PASS";

}

int PasswordScreen::GetOBJECTID ()
{

	return OID_PASSWORDSCREEN;

}

