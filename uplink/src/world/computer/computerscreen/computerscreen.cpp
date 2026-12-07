// ComputerScreen.cpp: implementation of the ComputerScreen class.
//
//////////////////////////////////////////////////////////////////////

#include "gucci.h"

#include "game/game.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "world/world.h"
#include "world/computer/computerscreen/computerscreen.h"

#include "mmgr.h"



ComputerScreen::ComputerScreen()
{

	maintitle = " ";		// ReImagined: RiString
	subtitle = " ";		// ReImagined: RiString
	computer = " ";		// ReImagined: RiString

}

ComputerScreen::~ComputerScreen()
{

}

void ComputerScreen::SetMainTitle ( const char *newmaintitle )		// ReImagined: const
{

	maintitle = newmaintitle;		// ReImagined: RiString

}

void ComputerScreen::SetSubTitle ( const char *newsubtitle )		// ReImagined: const
{

	subtitle = newsubtitle;		// ReImagined: RiString

}

void ComputerScreen::SetComputer ( const char *newcomputer )		// ReImagined: const
{

	computer = newcomputer;		// ReImagined: RiString

}

Computer *ComputerScreen::GetComputer ()
{

	return game->GetWorld ()->GetComputer ( computer );

}

bool ComputerScreen::Load  ( FILE *file )
{

	LoadID ( file );

	if ( !LoadDynamicStringPtr ( maintitle, file ) ) return false;		// ReImagined: RiString, no length limit
	if ( !LoadDynamicStringPtr ( subtitle, file ) ) return false;		// ReImagined: RiString, no length limit
	if ( !LoadDynamicStringPtr ( computer, file ) ) return false;		// ReImagined: RiString, no length limit

	LoadID_END ( file );

	return true;

}

void ComputerScreen::Save  ( FILE *file )
{

	SaveID ( file );

	SaveDynamicString ( maintitle, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( subtitle, file );		// ReImagined: RiString, no length limit
	SaveDynamicString ( computer, file );		// ReImagined: RiString, no length limit

	SaveID_END ( file );

}

void ComputerScreen::Print ()
{

	printf ( "MainTitle : %s\n", maintitle.c_str () );		// ReImagined: .c_str () through "..."
	printf ( "SubTitle  : %s\n", subtitle.c_str () );		// ReImagined: .c_str () through "..."

	printf ( "Computer  : %s\n", computer.c_str () );		// ReImagined: .c_str () through "..."

}

void ComputerScreen::Update ()
{
}

char *ComputerScreen::GetID ()
{

	return "COMPSCR";

}

int ComputerScreen::GetOBJECTID ()
{
	
	return OID_UNKNOWN;

}

