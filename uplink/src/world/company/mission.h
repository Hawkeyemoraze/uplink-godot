
/*

   Mission class object
   Part of the World sub-system

   A representation of a mission or task to be completed
	
	*/


#ifndef _included_mission_h
#define _included_mission_h

// ============================================================================

#include "app/uplinkobject.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields
#include "world/date.h"

#define SIZE_MISSION_DESCRIPTION    512		// ReImagined: was 128 (saved as a length-prefixed string, old saves still load)
#define SIZE_MISSION_EMPLOYER       64
#define SIZE_MISSION_COMPLETION     64

#define SIZE_PERSON_NAME	 128

#define MISSIONPAYMENT_AFTERCOMPLETION		0
#define MISSIONPAYMENT_HALFATSTART			1
#define MISSIONPAYMENT_ALLATSTART			2

// ============================================================================


class Mission : public UplinkObject
{

protected:

	char *details;						// Listed on bbs boards
	char *fulldetails;					// Listed after acceptance (contains actual target details)
	Date *duedate;						// Can be NULL

	char *whysomuchmoney;				// Answer to these questions
	char *howsecure;					// They can be NULL
	char *whoisthetarget;				//

public:

	int TYPE;												// Defined in MissionGenerator
	RiString employer;    		// ReImagined: was char [SIZE_MISSION_EMPLOYER]
	RiString contact;     		// ReImagined: was char [SIZE_PERSON_NAME]
	RiString description; 		// ReImagined: was char [SIZE_MISSION_DESCRIPTION]

	Date createdate;

	RiString completionA; 		// ReImagined: was char [SIZE_MISSION_COMPLETION] // String used to determine if this mission is done
	RiString completionB; 		// ReImagined: was char [SIZE_MISSION_COMPLETION] // String used to determine if this mission is done
	RiString completionC; 		// ReImagined: was char [SIZE_MISSION_COMPLETION] // String used to determine if this mission is done
	RiString completionD; 		// ReImagined: was char [SIZE_MISSION_COMPLETION] // String used to determine if this mission is done
	RiString completionE; 		// ReImagined: was char [SIZE_MISSION_COMPLETION] // String used to determine if this mission is done

	int payment;
	int maxpayment;						// You can negotiate this if your rating is high enough
	int paymentmethod;					// Eg all now, half now, none now

	int difficulty;
	int minuplinkrating;				// If you have this rating you can view this mission
	int acceptrating;					// If you have this rating you can auto-accept this mission

	bool npcpriority;					// NPC's will take this one first if this bool is true

	LList <char *> links;				// All useful ip addresses (to be added to links)
	BTree <char *> codes;				// Access codes, indexed on ip

public:

	Mission ();
	~Mission ();

	void SetTYPE			( int newTYPE );
	void SetCompletion		( const char *newA, const char *newB, const char *newC, const char *newD, const char *newE );		// ReImagined: const

	void SetCreateDate		( Date *date );
	void SetEmployer		( const char *newemployer );		// ReImagined: const
	void SetContact			( const char *newcontact );		// ReImagined: const
	void SetPayment			( int newpayment, int newmaxpayment = -1 );
	void SetDifficulty		( int newdifficulty );
	void SetMinRating		( int newrating );
	void SetAcceptRating	( int newrating );
	void SetNpcPriority		( bool newpriority );
	void SetDescription		( const char *newdescription );		// ReImagined: const
	void SetDetails			( char *newdetails );
	void SetFullDetails		( char *newdetails );
	
	void SetWhySoMuchMoney	( char *answer );
	void SetHowSecure		( char *answer );
	void SetWhoIsTheTarget  ( char *answer );

	void GiveLink			( const char *ip );		// ReImagined: const
	void GiveCode			( const char *ip, const char *code );		// ReImagined: const

	void SetDueDate			( Date *newdate );
	Date *GetDueDate		();							// Can return NULL

	char *GetDetails		();
	char *GetFullDetails	();
	char *GetWhySoMuchMoney ();							// Can return NULL
	char *GetHowSecure		();							// Can return NULL
	char *GetWhoIsTheTarget ();							// Can return NULL

	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	
	char *GetID ();
	int   GetOBJECTID ();

};


#endif
