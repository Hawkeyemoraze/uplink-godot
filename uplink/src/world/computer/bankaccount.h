
/*

  Bank Account class object

	A specific version of Company	
	Part of the World Sub-system

  */


#ifndef _included_bankaccount_h
#define _included_bankaccount_h


#include "app/uplinkobject.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields

#include "world/person.h"
#include "world/computer/logbank.h"

class Person;


class BankAccount : public UplinkObject
{

public:
	
	RiString name;					// ReImagined: was char [SIZE_PERSON_NAME]
	RiString password;					// ReImagined: was char [64]
	int security;
	int accountnumber;
	int balance;
	int loan;

	LogBank log;

public:

	BankAccount ();
	~BankAccount ();

	void SetOwner		 ( const char *newname );		// ReImagined: const
	void SetSecurity	 ( const char *newpassword, int newsecurity );		// ReImagined: const
	void SetAccNumber	 ( int newaccnumber );	
	void SetBalance		 ( int newbalance, int newloan );

	void ChangeBalance	 ( int amount, char *description = NULL );	
	
	// Has this account sent money to target account
	// If partial is true,  it return true if there is a log of the transaction on the target _or_ source account
	// If partial is false, it return true if there is a log of the transaction on the target _and_ source account
	bool HasTransferOccured ( const char *s_ip, const char *t_ip, int t_accno, int amount, bool partial = false );		// ReImagined: const
	bool HasTransferOccured ( const char *person, int amount );								// Has this account received payment from person   ReImagined: const

	Person *GetPerson ();

	static BankAccount *GetAccount ( const char *bankip, const char *accno );		// ReImagined: const
	static bool	TransferMoney ( const char *source_ip, char *source_accno,		// ReImagined: const ips
								const char *target_ip, char *target_accno,
								int amount, Person *person );

	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	
	char *GetID ();
	int   GetOBJECTID ();

};

#endif 
