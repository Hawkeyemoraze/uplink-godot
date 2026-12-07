
/*

  Rating class object

	TJ is going to cane Sega Rally!  Merry Xmas!

	Stores the world rating of a person or the player	
	i.e how well qualified they are

  */

#ifndef _included_rating_h
#define _included_rating_h


#include "app/uplinkobject.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields

#define SIZE_PERSON_NAME 128



class Rating : public UplinkObject
{

public:

	RiString owner;						// ReImagined: was char [SIZE_PERSON_NAME]

	int uplinkrating;
	int uplinkscore;

	int neuromancerrating;
	int neuromancerscore;

	int creditrating;

public:

	Rating ();
	~Rating ();

	void SetOwner ( const char *newowner );		// ReImagined: const
	
	void SetUplinkRating	  ( int rating );
	void SetNeuromancerRating ( int rating );
	
	void ChangeUplinkScore		( int amount );
	void ChangeNeuromancerScore ( int amount );

	char *GetUplinkRating	   ();
	char *GetNeuromancerRating ();

	void SetCreditRating ( int rating );
    void ChangeCreditRating ( int amount );

	static char *GetUplinkRatingString ( int urating );
	static char *GetNeuromancerRatingString ( int nrating );

	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	void Update ();
	
	char *GetID ();

};



#endif
