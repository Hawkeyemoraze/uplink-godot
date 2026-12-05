/*

  ReImagined: B2 Security v2, remote interface screen for SecurityPuzzleScreen.

  Draws the common frame (titles, instructions, status line, Cancel) and
  hosts the puzzle kind named by the system's data definition. When the
  puzzle is solved it grants access and moves on:

    high-security mode  SetSecurity ( grant_level ), back to the high-security
                        screen, which marks this system as bypassed
    after-login mode    on to the page the login used to lead to

  */

#ifndef _included_reimagined_puzzlescreen_interface_h
#define _included_reimagined_puzzlescreen_interface_h

#include "interface/remoteinterface/remoteinterfacescreen.h"

#include "reimagined/security/securityv2.h"

class SecurityPuzzleScreen;

class SecurityPuzzleScreenInterface : public RemoteInterfaceScreen, public RiPuzzleHost
{

protected:

	enum { STATE_PLAYING, STATE_GRANTED, STATE_OFFLINE, STATE_DONE };

	RiPuzzle             *puzzle;
	const RiSecSystemDef *def;
	int                   state;
	int                   grantedtime;
	int                   lockouts;

	static void StatusDraw   ( Button *button, bool highlighted, bool clicked );
	static void HelpDraw     ( Button *button, bool highlighted, bool clicked );
	static void CancelClick  ( Button *button );
	static void ProceedClick ( Button *button );
	static void BypassClick  ( Button *button );

	void Grant ();				// leaves this screen (deletes this object)

public:

	SecurityPuzzleScreenInterface ();
	~SecurityPuzzleScreenInterface ();

	// The interface on the remote screen right now, or NULL if it isn't one of these.
	static SecurityPuzzleScreenInterface *Current ();

	RiPuzzle             *GetPuzzle () { return puzzle; }
	const RiSecSystemDef *GetDef ()    { return def; }
	bool                  IsPlaying () { return state == STATE_PLAYING && puzzle != NULL; }

	// RiPuzzleHost
	bool OfferToTool ( const char *buttonname );
	void Lockout ();
	void CheckSolved ();

	// RemoteInterfaceScreen
	bool ReturnKeyPressed ();
	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible ();
	int  ScreenID ();

	SecurityPuzzleScreen *GetComputerScreen ();

};

#endif
