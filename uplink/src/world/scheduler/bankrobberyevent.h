
/*

  Bank Robbery Event

    Created when the player attempts to transfer money 
    into his own bank account

    Runs roughly two minutes later

    If the player hasn't covered his tracks, its game over

  */



#ifndef _included_bankrobberyevent_h
#define _included_bankrobberyevent_h

#include "world/scheduler/eventscheduler.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields


class BankRobberyEvent : public UplinkEvent
{

public:

    RiString source_ip;					// ReImagined: was char [128]
    RiString source_accno;					// ReImagined: was char [128]
    RiString target_ip;					// ReImagined: was char [128]
    RiString target_accno;					// ReImagined: was char [128]
    int amount;
    Date hackdate;

public:

    BankRobberyEvent ();
    ~BankRobberyEvent ();

	void Run ();

    void SetDetails ( const char *newsourceip, const char *newsourceaccno,		// ReImagined: const
                      const char *newtargetip, const char *newtargetaccno,		// ReImagined: const
                      int newamount, Date *newhackdate );

	char *GetShortString ();
	char *GetLongString ();

	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	
	char *GetID ();		
	int   GetOBJECTID ();

};


#endif
