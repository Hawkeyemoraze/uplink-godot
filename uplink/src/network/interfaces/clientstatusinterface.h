
/*

  Client Status Interface

	Shows info on the world, the player and the gateway

  */

#ifndef _included_statusinterface_h
#define _included_statusinterface_h


#include "network/interfaces/networkscreen.h"
#include "reimagined/text/ristring.h"	// ReImagined



class ClientStatusInterface : public NetworkScreen
{

protected:

	static void BackgroundDraw ( Button *button, bool highlighted, bool clicked );

	static void GatewayPanelDraw ( Button *button, bool highlighted, bool clicked );
	static void PersonalPanelDraw ( Button *button, bool highlighted, bool clicked );
	static void WorldPanelDraw ( Button *button, bool highlighted, bool clicked );

	static void MainMenuClick ( Button *button );

protected:

	RiString hardware;						// 				// ReImagined: was char [256]
	RiString hudupgrades;					// Gateway data	// ReImagined: was char [256]
	RiString connection;					//				// ReImagined: was char [128]
	RiString ratings;						//				// ReImagined: was char [256]
	RiString criminal;						// Personal data	// ReImagined: was char [256]
	RiString financial;						//				// ReImagined: was char [256]


	LList <char *> news;					// World data

public:

	ClientStatusInterface();
	virtual ~ClientStatusInterface();

	void SetHardware	( char *newhw );
	void SetHUDUpgrades ( char *newhud );
	void SetConnection	( char *newconnection );

	void SetRating      ( char *newrating );
	void SetFinancial   ( char *newfinancial );
	void SetCriminal    ( char *newcriminal );
	
	void AddNewsStory   ( char *news );

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible ();

	int  ScreenID ();	

};



#endif


