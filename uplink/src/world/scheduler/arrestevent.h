
/*

  Arrest event 

	Occurs when a person is arrested by federal agents
	(usually for hacking)

  */

#ifndef _included_arrestevent_h
#define _included_arrestevent_h


#include "world/person.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields
#include "world/scheduler/uplinkevent.h"


class ArrestEvent : public UplinkEvent
{

protected:

	char *reason;
	char *ip;							

public:

	RiString name;					// ReImagined: was char [SIZE_PERSON_NAME]

public:

	ArrestEvent ();
	~ArrestEvent ();

	void SetName	( const char *newname );		// ReImagined: const
	void SetReason	( char *newreason );
	void SetIP		( const char *newip );		// ReImagined: const

	void Run ();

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

