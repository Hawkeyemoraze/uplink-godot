
/*

	Password Screen definition

	Requires the correct password to pass

  */

#ifndef _included_passwordscreen_h
#define _included_passwordscreen_h

// ============================================================================

#include "world/computer/computerscreen/computerscreen.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields

#define SIZE_PASSWORDSCREEN_PASSWORD  64

// ============================================================================


class PasswordScreen : public ComputerScreen  
{

public:

	int nextpage;
	int difficulty;									// 1 = easy, >1 = getting harder
	RiString password; 	// ReImagined: was char [SIZE_PASSWORDSCREEN_PASSWORD]

public:

	PasswordScreen();
	virtual ~PasswordScreen();

	
	void SetNextPage ( int newnextpage );
	void SetPassword ( const char *newpassword );		// ReImagined: const
	void SetDifficulty ( int newdifficulty );


	// Common functions

	bool Load  ( FILE *file );			
	void Save  ( FILE *file );		
	void Print ();						
	
	char *GetID ();						
	int   GetOBJECTID ();			

};


#endif
