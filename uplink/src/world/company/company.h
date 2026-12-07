
/*

  Company class object
  Part of the World sub-system

	Represents a company in the game world.  The company could be
	a corporation, military, government, academic etc.

  */


#ifndef _included_company_h
#define _included_company_h

// ============================================================================

#include "tosser.h"

#include "app/uplinkobject.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields

#include "world/person.h"

#define COMPANYTYPE_UNKNOWN     0

#define COMPANYTYPE_INDUSTRIAL  1
#define COMPANYTYPE_COMMERCIAL  2
#define COMPANYTYPE_FINANCIAL   3
#define COMPANYTYPE_ACADEMIC    4
#define COMPANYTYPE_GOVERNMENT  6


#define SIZE_COMPANY_NAME   64

// ============================================================================


class Company : public UplinkObject  
{

protected:

	int sharehistory [12];						// indexed on month
	int lastmonthset;							// Most recently set value index in sharehistory

public:

	RiString name; 		// ReImagined: was char [SIZE_COMPANY_NAME]
	RiString boss; 		// ReImagined: was char [SIZE_PERSON_NAME]
	RiString administrator; 		// ReImagined: was char [SIZE_PERSON_NAME]

	int size;
	int TYPE;
	int growth;									// Percentage
	int alignment;								// eg -100 = Satanic ... 0 = Neutral ... +100 = Angelic

public:

	Company();
	virtual ~Company();

	void SetName ( const char *newname );		// ReImagined: const

	void SetSize ( int newsize );
	void SetTYPE ( int newTYPE );
	void SetGrowth ( int newgrowth );
	void SetAlignment ( int newalignment );

	void SetBoss ( const char *bossname );		// ReImagined: const
	void SetAdmin ( const char *adminname );		// ReImagined: const

	void Grow ( int dayspast );					// Applies growth
	void VaryGrowth ();

	int GetSharePrice ( int month = -1 );		// If -1, returns price of share now
	int GetShareChange ();						// From previous month, in percent
	int GetShareLastMonthSet ();				// Index of recently set share price

	// ReImagined: used by the living market (reimagined/market/market_game.cpp)
	int  RiRawSharePrice ();					// vanilla monthly figure, ignoring the live market
	void RiSetShareHistory ( int month, int price );	// month 0..11, also becomes the last month set
	void RiScaleShareHistory ( int factor );
	
	// Common functions

	virtual bool Load  ( FILE *file );
	virtual void Save  ( FILE *file );
	virtual void Print ();
	virtual void Update ();
	
	virtual char *GetID ();
	virtual int   GetOBJECTID ();

};


#endif 
