
/*

  Player class object

	Player ISA Agent ISA Person

  */


#ifndef _included_player_h
#define _included_player_h

// ============================================================================

#include "world/agent.h"
#include "world/computer/gateway.h"

// ============================================================================


class Player : public Agent
{

protected:

	BTree <char *> shares;															// Indexed on company name, values are "numowned totalpricepaid"

public:

	Gateway gateway;	

	int score_peoplefucked;
	int score_systemsfucked;
	int score_highsecurityhacks;

public:

	Player ();
	~Player ();

	bool IsPlayerAccount   ( const char *bankip, char *accno );							// True if this account is owned by the player		// ReImagined: const
	
	void GiveAllLinks ();
	void GiveMessage ( Message *message );

	int NumSharesOwned	( const char *companyname );		// ReImagined: const
	int SharesPricePaid ( const char *companyname );		// ReImagined: const
	void TradeShares	( const char *companyname, int howmany );		// ReImagined: const

    static int TimeToTrace ( const char *tracerIP, const char *routerIP );                     // How long for the people at tracerIP to trace through routerIP   ReImagined: const
    int TimeRemaining ();                                                          // How long remaining in this trace?

	// Common functions

	bool Load   ( FILE *file );
	void Save   ( FILE *file );
	void Print  ();
	void Update ();

	char *GetID ();
	int   GetOBJECTID ();

};


#endif

