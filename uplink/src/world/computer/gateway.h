
/*

  Gateway class object

	Represents the player's Gateway computer

  */


#ifndef _included_gateway_h
#define _included_gateway_h

// ============================================================================

#include "app/uplinkobject.h"

#include "world/computer/databank.h"
#include "world/computer/gatewaydef.h"
#include "reimagined/text/ristring.h"		// ReImagined: UTF-8 text fields


#define HUDUPGRADE_MAPSHOWSTRACE			1
#define HUDUPGRADE_CONNECTIONANALYSIS		2
#define HUDUPGRADE_IRCCLIENT                4
#define HUDUPGRADE_LANVIEW                  8

#define GATEWAYUPGRADETYPE_CPU				1
#define GATEWAYUPGRADETYPE_MODEM			2
#define GATEWAYUPGRADETYPE_COOLING			3
#define GATEWAYUPGRADETYPE_MEMORY			4
#define GATEWAYUPGRADETYPE_SECURITY			5
#define GATEWAYUPGRADETYPE_POWER			6
#define GATEWAYUPGRADETYPE_TASKMGR			7			// ReImagined (A7): value = Task Manager tier
//      8 = C1 gateway hardening (reimagined/defense/defense_ids.h)
#define GATEWAYUPGRADETYPE_GPU				9			// ReImagined (HW): graphics card, value = cracking power
#define GATEWAYUPGRADETYPE_RAM				10			// ReImagined (HW): RAM stick, value = GB
#define GATEWAYUPGRADETYPE_STORAGE			11			// ReImagined (HW): drive, value = 10 x speed factor

// ============================================================================


class Gateway : public UplinkObject
{

protected:

	unsigned char hudupgrades;						// Bitfield - see above

	void SetGatewayStart ();

public:

	DataBank databank;

	GatewayDef* curgatewaydef;				// GatewayDef of the current Gateway

	int id;									// Unique ID number
    GatewayDef* newgatewaydef;				// New gateway recently purchased, awaiting log out.  Or NULL.
	bool nuked;								// Has the player blown it up?
	int proximity;							// Number of people nearby
	
	RiString modemtype; 	// ReImagined: was char [64]

	int modemspeed;
	int memorysize;

	LList <char *> hardware;				// Names of all hardware items owned

public:

	Gateway ();
	~Gateway ();

	void GenerateNewID ();					// Call when gateway is changed
	void Nuke ();							// Call when gateway is nuked
	
	void IncrementProximity ( int n = 1 );				// Someone approaches
	void DecrementProximity ( int n = 1 );				// Someone leaves
	

	void SetGateway		  ( GatewayDef *newgd );
	void SetModemType     ( const char *newmodem, int newmodemspeed );		// ReImagined: const
	void SetMemorySize    ( int newsize );
	void ChangeMemorySize ( int amount );

	void ExchangeGateway ( GatewayDef *newgd );		// Call this when the gateway upgrade is ready
	void ExchangeGatewayComplete ();					// Does the actual upgrade

	void GiveHUDUpgrade ( char upgrade );
	bool HasHUDUpgrade  ( char upgrade );
	char GetHudUpgrades ();								// Returns the bitfield - be careful!
	bool HasAnyHUDUpgrade ();

	void GiveCPU ( const char *CPUName );		// ReImagined: const
	int GetNumCPUs ();
	int GetCPUSpeed ();
	int GetTaskManagerTier ();							// ReImagined (A7): 0 if none installed
	LList <char *> *GetCPUs ();

	int GetBandwidth ();								// Returns min ( modemspeed, gatewaydef.bandwidth )

	int GetNumSecurity ();
	LList <char *> *GetSecurity ();

	void GiveStartingHardware ();
	void GiveHardware  ( const char *newhardware );		// ReImagined: const
	bool IsHWInstalled ( char *name );

	void GiveStartingSoftware ();

	void GiveAllSoftware ();
	void GiveAllHardware ();

	// Common functions

	bool Load  ( FILE *file );
	void Save  ( FILE *file );
	void Print ();
	void Update ();
	
	char *GetID ();

};



#endif

