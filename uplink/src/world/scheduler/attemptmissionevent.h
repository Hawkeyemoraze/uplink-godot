
/*

  Attempt Mission Event

	Represents a NPC agent attempting one of his missions

  */

#ifndef _included_attemptmissionevent_h
#define _included_attemptmissionevent_h


#include "world/person.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields
#include "world/scheduler/uplinkevent.h"


class AttemptMissionEvent : public UplinkEvent
{

public:

	RiString agentname;					// ReImagined: was char [SIZE_PERSON_NAME]

public:

	AttemptMissionEvent ();
	~AttemptMissionEvent ();

	void Run ();

	void SetAgentName ( const char *newagentname );		// ReImagined: const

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

