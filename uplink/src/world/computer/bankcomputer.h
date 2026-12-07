
#ifndef _included_bankcomputer_h
#define _included_bankcomputer_h


#include "world/computer/computer.h"
#include "world/computer/bankaccount.h"


class BankComputer : public Computer
{

protected:

	int previousaccno;

public:

	BTree <BankAccount *> accounts;

public:

	BankComputer ();
	~BankComputer ();

	int GenerateUniqueAccountNumber ();
	int  RiPreviousAccNo () const { return previousaccno; }				// ReImagined (phase 2, people parity): undo an account
	void RiSetPreviousAccNo ( int n ) { previousaccno = n; }

	int CreateBankAccount ( BankAccount *newaccount );						//  These return the account 
	int CreateBankAccount ( char *name, char *password, int security,		//	number assigned
							 int balance, int loan );

    void CloseAccount ( int accno );

	BankAccount *GetRandomAccount ();

	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	void Update ();
	
	char *GetID ();
	int   GetOBJECTID ();

};


#endif

