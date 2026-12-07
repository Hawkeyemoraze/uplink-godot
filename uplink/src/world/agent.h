
/*

  Agent class object

	Part of the World sub-system

  */


#ifndef _included_agent_h
#define _included_agent_h

// ============================================================================

#include <stdio.h>
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields

#include "world/person.h"
#include "world/computer/gateway.h"

class Message;
class Mission;

#define SIZE_AGENT_HANDLE		64


// ============================================================================


class Agent : public Person
{
	
public:

	LList <char *> links;					// The agents' "favourites" (IP)
	BTree <char *> codes;					// All known access codes, indexed on ip
	LList <Mission *> missions;				// The agents' missions	

	RiString handle;					// ReImagined: was char [SIZE_AGENT_HANDLE]

public:

	Agent ();
	~Agent ();

	void SetHandle ( const char *newhandle );		// ReImagined: const

	void GiveMission ( Mission *mission );
	void CheckMissionDueDates ();						// Have any missions expired?

	void GiveLink	 ( const char *ip );		// ReImagined: const
	bool HasLink     ( const char *ip );		// ReImagined: const
	void RemoveLink  ( char *ip );

	void GiveCode    ( const char *newip, const char *newcode );		// ReImagined: const
	void GiveMessage ( Message *message );
    int HasAccount  ( const char *ip );                           // Returns access level or -1   ReImagined: const

	int  CreateNewAccount ( const char *bankip, char *accname, char *password,		// ReImagined: const bankip
							int balance, int loan );			// Returns account number	

	bool HasMissionLink ( const char *ip );

	void AttemptMission ();								// Attempts mission 0
	void AttemptMission_StealFile ();
    void AttemptMission_DeleteFile ();
	void AttemptMission_ChangeAccount ();
	void AttemptMission_TraceUser ();
	void AttemptMission_RemoveComputer ();

	void EstablishConnection ( const char *ip );				// Complexity based on skill // ReImagined: const

    static bool ParseAccessCode ( const char *code, char *username, size_t usernamesize, char *password, size_t passwordsize );

	// Common functions

	bool Load   ( FILE *file );
	void Save   ( FILE *file );
	void Print  ();
	void Update ();

	char *GetID ();
	int   GetOBJECTID ();

};


#endif 
