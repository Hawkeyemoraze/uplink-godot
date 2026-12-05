
#include "stdafx.h"

#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "game/data/data.h"

#include "mmgr.h"


/*	===========================================================================
	Uplink ratings

	Used in : Rating 


								Rating name		    Score 
								-----------         -----					*/


const UplinkRating 
UPLINKRATING [] =  {			
								"Unregistered",		0,      
                                "Registered",       1,
								"Beginner",			2,     
								"Novice",			6,     
								"Confident",		15,    
                                "Intermediate",		35,    
								"Skilled",			60,    
								"Experienced",		90,    
								"Knowledgeable",	125,   
								"Uber-Skilled",		160,   
								"Professional",		220,   
								"Elite",			300,   
								"Mage",				400,   
								"Expert",			600,   
								"Veteren",			1000,  
								"Techno-mage",		1500,  
								"TERMINAL",			2500   
																	};



const UplinkRating 
NEUROMANCERRATING [] = {		"Morally bankrupt",	-1024,
								"Sociopathic",  	-512,
								"Indiscriminate",	-128,
								"Notorious",		-32,
								"Untrustworthy",	-16,
								"Neutral",  		0,
								"Aggressive",		32,
								"Single minded",	64,
								"Activist", 		256,
								"Anarchic",     	1024,
								"Revolutionary",	2048,
																	};


const int 
NEUROMANCERCHANGE [] = {		
								0,					// Special
								0,					// Steal file
								5,					// Destroy file
								0,					// Find data
							   -5,					// Change data
							  -20,					// Frame user
							  -30,					// Trace user
							  -10,					// Change account
							   30,					// Remove computer
							   60,					// Remove company
							  -60					// Remove user
	
																	};

/*  ===========================================================================
	Physical locations of gateways

									City						Country				X		Y
									----						-------				-		-
  */


// ReImagined (D2-a): PHYSICALGATEWAYLOCATIONS and PHYSICALGATEWAYLOCATIONS_DEFCON
// moved to data/gatewaylocations/base.json (defcon_x / defcon_y hold the
// second map's coordinates). Loaded by reimagined/data/gamedata.cpp.



/*	===========================================================================
	Upgrade details

	Describes the stats of all software and hardware items

		SOFTWARETYPE_NONE		0
		SOFTWARETYPE_FILEUTIL	1
		SOFTWARETYPE_HWDRIVER	2
		SOFTWARETYPE_SECURITY	3
		SOFTWARETYPE_CRACKERS	4
		SOFTWARETYPE_BYPASSERS	5
		SOFTWARETYPE_LANTOOL	6
		SOFTWARETYPE_HUDUPGRADE 9
		SOFTWARETYPE_OTHER		10

							Name						TYPE	Cost	Size	Data	Description
							----						----	----	----	----	-----------

*/


// ReImagined (D2-a): SOFTWARE_UPGRADES and HARDWARE_UPGRADES moved to
// data/software/base.json and data/hardware/base.json (same rows, same order).
// Loaded by reimagined/data/gamedata.cpp; data.h maps the old names onto it.



const ComputerUpgrade *GetSoftwareUpgrade ( char *name )
{

	for ( int i = 0; i < NUM_STARTINGSOFTWAREUPGRADES; ++i ) {
		const ComputerUpgrade *cu = &(SOFTWARE_UPGRADES [i]);
		UplinkAssert (cu);
		if ( strcmp ( cu->name, name ) == 0 )
			return cu;
	}

	return NULL;
		
}

const ComputerUpgrade *GetHardwareUpgrade ( char *name )
{

	for ( int i = 0; i < NUM_STARTINGHARDWAREUPGRADES; ++i ) {
		const ComputerUpgrade *cu = &(HARDWARE_UPGRADES [i]);
		UplinkAssert (cu);
		if ( strcmp ( cu->name, name ) == 0 )
			return cu;
	}

	return NULL;
		
}
