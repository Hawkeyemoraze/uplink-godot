// ReImagined (A9): main menu "Music & Sound" screen.
// Volume sliders, music on/off, shuffle, transport (prev / pause / next),
// per-track on/off + click-to-play, and a rescan button for custom tracks.

#ifndef _included_musicoptionsinterface_h
#define _included_musicoptionsinterface_h

#include "eclipse.h"

#include "mainmenu/mainmenuscreen.h"

class MusicOptionsInterface : public MainMenuScreen
{

protected:

	static int scrolloffset;

	static void ReturnClick ( Button *button );
	static void MusicSliderDraw ( Button *button, bool highlighted, bool clicked );
	static void MusicSliderClick ( Button *button );
	static void EffectsSliderDraw ( Button *button, bool highlighted, bool clicked );
	static void EffectsSliderClick ( Button *button );
	static void ToggleDraw ( Button *button, bool highlighted, bool clicked );
	static void MusicEnabledClick ( Button *button );
	static void ShuffleClick ( Button *button );
	static void PreviousClick ( Button *button );
	static void PauseClick ( Button *button );
	static void NextClick ( Button *button );
	static void TrackToggleClick ( Button *button );
	static void TrackPlayClick ( Button *button );
	static void ScrollUpClick ( Button *button );
	static void ScrollDownClick ( Button *button );
	static void RescanClick ( Button *button );

	void BuildTrackRows ();
	void RefreshText ();

public:

	MusicOptionsInterface ();
	~MusicOptionsInterface ();

	void Create ();
	void Remove ();
	void Update ();
	bool IsVisible ();

	int  ScreenID ();

};

#endif
