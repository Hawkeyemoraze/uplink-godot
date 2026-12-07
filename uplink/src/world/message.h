
/*

  Message class object

	Stores the data representing a message (system message, email)

  */


#ifndef _included_message_h
#define _included_message_h

// ============================================================================

#include "app/uplinkobject.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields

#include "world/person.h"
#include "world/date.h"

class Data;

// ============================================================================


class Message : public UplinkObject  
{

protected:

	char *subject;
	char *body;

	Data *data;							// An attached file/program

public:

	RiString to;					// ReImagined: was char [SIZE_PERSON_NAME]
	RiString from;					// ReImagined: was char [SIZE_PERSON_NAME]

	LList <char *> links;				// All useful ip addresses (to be added to links)
	BTree <char *> codes;				// Access codes, indexed on ip

	Date date;							// Date of send

public:

	Message();
	virtual ~Message();

	void SetTo		( const char *newto );		// ReImagined: const
	void SetFrom	( const char *newfrom );	// ReImagined: const
	void SetSubject ( const char *newsubject );		// ReImagined: const
	void SetBody	( const char *newbody );		// ReImagined: const
	void SetDate    ( Date *newdate );

	void GiveLink ( const char *ip );		// ReImagined: const
	void GiveCode ( const char *ip, char *code );		// ReImagined: const

	void AttachData ( Data *newdata );
	Data *GetData ();

	char *GetSubject ();
	char *GetBody	 ();

	void Send ();


	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	
	char *GetID ();
	int   GetOBJECTID ();

};

#endif
