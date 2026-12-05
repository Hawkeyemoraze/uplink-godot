// ReImagined: the options screens appear in place instead of sliding across the screen.
//
// The original menus move every row from the bottom corner to its position over
// 0.5 to 2 seconds, which makes changing a setting slow. RiMenuMovement is a drop-in
// for EclRegisterMovement on those screens: the buttons jump straight to the target
// unless the player turns "graphics_menuslide" on (Options > Graphics).

#ifndef _included_reimagined_menumotion_h
#define _included_reimagined_menumotion_h

#include "eclipse.h"

#include "app/app.h"
#include "options/options.h"

static inline int RiMenuMovement ( char *bname, int targetX, int targetY, int time_ms )
{
	bool slide = app->GetOptions ()->IsOptionEqualTo ( "graphics_menuslide", 1 );
	return EclRegisterMovement ( bname, targetX, targetY, slide ? time_ms : 0 );
}

#endif
