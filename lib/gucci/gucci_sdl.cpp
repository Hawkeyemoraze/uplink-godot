#ifdef USE_SDL

#ifdef WIN32
#include <windows.h>
#else
#include <sys/time.h>
#include <sys/resource.h>
#endif

#include <list>
#include <iostream>

#include <SDL.h>   // ReImagined: SDL2 (was SDL 1.2)
#include <GL/gl.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "gucci.h"
#include "gucci_internal.h"

using namespace std;

#include "mmgr.h"

#define GciAbs(num) (((num)>0)?(num):-(num))


static SDL_Window   *window   = NULL;   // ReImagined: SDL2 window + GL context
static SDL_GLContext glcontext = NULL;
static int screenW = 0, screenH = 0;

static unsigned _GciGetAccurateTime ();

static bool _GciIsInitGraphicsLibrary = false;

static int sdlKeyToGucci(int key)
{
  switch (key) {
  case SDLK_F1: return GCI_KEY_F1;
  case SDLK_F2: return GCI_KEY_F2;
  case SDLK_F3: return GCI_KEY_F3;
  case SDLK_F4: return GCI_KEY_F4;
  case SDLK_F5: return GCI_KEY_F5;
  case SDLK_F6: return GCI_KEY_F6;
  case SDLK_F7: return GCI_KEY_F7;
  case SDLK_F8: return GCI_KEY_F8;
  case SDLK_F9: return GCI_KEY_F9;
  case SDLK_F10: return GCI_KEY_F10;
  case SDLK_F11: return GCI_KEY_F11;
  case SDLK_F12: return GCI_KEY_F12;
  default: return 1000 + key;
  }
}

static int sdlButtonToGucci(int button)
{
  switch (button) {
  case SDL_BUTTON_LEFT: return GCI_LEFT_BUTTON;
  case SDL_BUTTON_MIDDLE: return GCI_MIDDLE_BUTTON;
  case SDL_BUTTON_RIGHT: return GCI_RIGHT_BUTTON;
  default: return GCI_UNKNOWN;
  }
}

static int sdlMouseEventToGucci(int eventType)
{
  switch (eventType) {
  case SDL_MOUSEBUTTONDOWN: return GCI_DOWN;
  case SDL_MOUSEBUTTONUP: return GCI_UP;
  default: return GCI_UNKNOWN;
  }
}

char *GciInitGraphicsLibrary ( int graphics_flags )
{
  bool debugging = (graphics_flags & GCI_DEBUGSTART) != 0;

  if ( debugging ) printf ( "Initialising SDL..." );
  //if ((SDL_Init(SDL_INIT_VIDEO|SDL_INIT_TIMER)==-1)) { 
#ifdef _DEBUG
  if ((SDL_Init(SDL_INIT_VIDEO|SDL_INIT_NOPARACHUTE)==-1)) { 
#else
  if ((SDL_Init(SDL_INIT_VIDEO)==-1)) { 
#endif
    //printf("Could not initialize SDL: %s.\n", SDL_GetError());
    //exit(-1);
    char message[] = "Could not initialize SDL: %s.";
    char *errorMessage = NULL;
    const char *sdlErrorMessage = SDL_GetError ();
	size_t sizeErrorMessage = sizeof ( message ) + strlen ( sdlErrorMessage ) + 1;
    errorMessage = new char [ sizeErrorMessage ];
	snprintf ( errorMessage, sizeErrorMessage, message, sdlErrorMessage );
	errorMessage [ sizeErrorMessage - 1 ] = '\0';
	return errorMessage;
  }
  if ( debugging ) printf ( "done\n ");

  _GciIsInitGraphicsLibrary = true;
  return NULL;
}

char *GciInitGraphics( const char *caption, int graphics_flags, int screenWidth, int screenHeight, 
		      int screenDepth, int screenRefresh, int argc, char *argv[] )
{
  bool debugging = (graphics_flags & GCI_DEBUGSTART) != 0;
  bool runFullScreen = (graphics_flags & GCI_FULLSCREEN) != 0;

  if (graphics_flags & GCI_DOUBLE) {
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    //sdlFlags |= SDL_DOUBLEBUF;
  }

  SDL_DisplayMode desktop;
  if ( SDL_GetDesktopDisplayMode ( 0, &desktop ) != 0 ) {
    desktop.format = SDL_PIXELFORMAT_RGB888;
  }

  if (screenDepth == -1)
    screenDepth = SDL_BITSPERPIXEL ( desktop.format );

  if (graphics_flags & GCI_RGB) {
    switch(screenDepth) {
    case 16:
      SDL_GL_SetAttribute( SDL_GL_RED_SIZE, 5 );
      SDL_GL_SetAttribute( SDL_GL_GREEN_SIZE, 5 );
      SDL_GL_SetAttribute( SDL_GL_BLUE_SIZE, 5 );
      break;
    default:
      SDL_GL_SetAttribute( SDL_GL_RED_SIZE, 8 );
      SDL_GL_SetAttribute( SDL_GL_GREEN_SIZE, 8 );
      SDL_GL_SetAttribute( SDL_GL_BLUE_SIZE, 8 );
      screenDepth = 32;
      break;
    }
    SDL_GL_SetAttribute( SDL_GL_DEPTH_SIZE, 16 );
  }

  // Uplink renders with the fixed-function pipeline (glBegin/glBitmap/glDrawPixels),
  // so ask for a compatibility context.
  SDL_GL_SetAttribute( SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_COMPATIBILITY );

  Uint32 winFlags = SDL_WINDOW_OPENGL;
  // ReImagined: borderless "desktop fullscreen" keeps the desktop mode (fast alt-tab, no
  // monitor resync on Windows 11); the caller passes the desktop size as the screen size.
  if (runFullScreen) winFlags |= ( graphics_flags & GCI_BORDERLESS ) ? SDL_WINDOW_FULLSCREEN_DESKTOP : SDL_WINDOW_FULLSCREEN;

  if ( debugging ) printf ( "SDL is now opening a %dx%d window in %d depth ...", screenWidth, screenHeight, screenDepth );
  window = SDL_CreateWindow ( caption, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                              screenWidth, screenHeight, winFlags );
  if (window != NULL) {
    glcontext = SDL_GL_CreateContext ( window );
    if (glcontext == NULL) {
      SDL_DestroyWindow ( window );
      window = NULL;
    }
  }
  if (window == NULL) {
    char message[] = "Could not initialize SDL Video: %s.";
    char *errorMessage = NULL;
    const char *sdlErrorMessage = SDL_GetError ();
	size_t sizeErrorMessage = sizeof ( message ) + strlen ( sdlErrorMessage ) + 1;
    errorMessage = new char [ sizeErrorMessage ];
	snprintf ( errorMessage, sizeErrorMessage, message, sdlErrorMessage );
	errorMessage [ sizeErrorMessage - 1 ] = '\0';
	return errorMessage;
  }
  screenW = screenWidth;
  screenH = screenHeight;
  SDL_GL_SetSwapInterval ( 1 );
  if ( debugging ) printf ( "done\n ");

  if ( debugging ) printf ( "SDL is now changing the window caption and diverse settings ...");

  // SDL2 delivers printable characters through SDL_TEXTINPUT; key repeat is on by default.
  SDL_StartTextInput ();

  if ( debugging ) printf ( "done\n ");

  return NULL;
}


extern int gci_defaultfont; // The default Gucci style

void GciFallbackDrawText ( int x, int y, char *text, int STYLE )
{
  static bool inside = false;

  if (!inside) {
    inside = true;
    GciDrawText(x, y, text, gci_defaultfont);
    inside = false;
  }
  else {
    // We recursed back here, not even the
    // default font is supported!
    abort();
  }
}

int GciFallbackTextWidth ( char *text, int STYLE )
{
  static bool inside = false;

  if (!inside) {
    inside = true;
    int result = GciTextWidth(text, gci_defaultfont);
    inside = false;
	return inside;
  }
  else {
    // We recursed back here, not even the 
    // default font is supported!
    abort();
    return 0;
  }
}

#define GUCCI_FUNC(Function) \
static Gci##Function##FuncT *gci##Function##HandlerP = 0; \
void Gci##Function##Func( Gci##Function##FuncT * f) \
{ \
    gci##Function##HandlerP = f; \
}

GUCCI_FUNC(Display);
GUCCI_FUNC(Motion);
GUCCI_FUNC(PassiveMotion);
GUCCI_FUNC(Keyboard);
GUCCI_FUNC(Idle);
GUCCI_FUNC(Reshape);
GUCCI_FUNC(Mouse);
GUCCI_FUNC(Special);

static bool gciRedisplay = true;
static bool displayDamaged = false;
static bool finished = false;

bool GciLayerDamaged()
{
  return displayDamaged;
}

void GciSwapBuffers()
{
  SDL_GL_SwapWindow ( window );
  displayDamaged = false;
}

void GciPostRedisplay()
{
  gciRedisplay = displayDamaged = true;
}

class Callback {
public:
  Callback(unsigned duration, GciCallbackT *callback, int value)
    : callback(callback), value(value)
  {
    expiryTime = SDL_GetTicks() + duration;
  };

  bool expired() {
    return SDL_GetTicks() > expiryTime;
  };

  void invoke();

private:
  GciCallbackT *callback;
  int value;
  unsigned expiryTime;
};

typedef list<Callback *> TimerList;
static TimerList timerEvents;

static void GciProcessTimerEvents()
{
  for (TimerList::iterator i = timerEvents.begin(); i != timerEvents.end(); ) {
    Callback *c = *i;
    if (c->expired()) {
      i = timerEvents.erase(i);
      c->invoke();
      delete c;
    }
    else
      i++;
  }
}

void Callback::invoke()
{
  (*callback)(value);
};

void GciTimerFunc(unsigned int millis, GciCallbackT *callback, int value)
{
  timerEvents.push_back(new Callback(millis, callback, value));
}

void GciMainLoop()
{
  finished = false;

  unsigned lastFrameTime = _GciGetAccurateTime();
  unsigned frameRate = 35;
  unsigned framePeriod = 1000 / frameRate;

  while (!finished) {
//     unsigned now = _GciGetAccurateTime();
//     unsigned frameDuration = now - lastFrameTime;

//     if (frameDuration > framePeriod) {
//       lastFrameTime = now;
    if (gciDisplayHandlerP)
	(*gciDisplayHandlerP)();

    SDL_Event event;

    /* Check for events */
    while(SDL_PollEvent(&event) && !finished){  /* Loop until there are no events left on the queue */
      switch(event.type){  /* Process the appropiate event type */
      case SDL_TEXTINPUT: {
	// Printable characters. ReImagined (D1-core): text fields now hold UTF-8, so the
	// bytes of a multi-byte character are forwarded one by one (the field has a
	// complete character once the last byte arrives; backspace removes whole characters).
	int x, y;
	SDL_GetMouseState(&x, &y);
	const unsigned char *t = (const unsigned char *) event.text.text;
	while (*t) {
	  unsigned cp = 0; int extra = 0;
	  const unsigned char *start = t;
	  if (*t < 0x80)              { cp = *t; extra = 0; }
	  else if ((*t & 0xE0) == 0xC0) { cp = *t & 0x1F; extra = 1; }
	  else if ((*t & 0xF0) == 0xE0) { cp = *t & 0x0F; extra = 2; }
	  else                          { cp = *t & 0x07; extra = 3; }
	  ++t;
	  while (extra-- > 0 && (*t & 0xC0) == 0x80) { cp = (cp << 6) | (*t & 0x3F); ++t; }
	  if (cp >= 0x80 && cp != 0xFFFD && gciKeyboardHandlerP) {
	    for (const unsigned char *b = start; b < t; ++b)
	      (*gciKeyboardHandlerP)(*b, x, y);
	  }
	  else if (cp > 0 && cp < 0x80 && gciKeyboardHandlerP)
	    (*gciKeyboardHandlerP)((unsigned char) cp, x, y);
	}
      }
	break;
      case SDL_KEYDOWN: {
	// Control keys that SDL 1.2 used to report as "unicode" characters.
	int x, y;
	SDL_GetMouseState(&x, &y);
	int ascii = 0;
	switch (event.key.keysym.sym) {
	  case SDLK_RETURN: case SDLK_KP_ENTER: ascii = 13; break;
	  case SDLK_BACKSPACE: ascii = 8;   break;
	  case SDLK_TAB:       ascii = 9;   break;
	  case SDLK_ESCAPE:    ascii = 27;  break;
	  case SDLK_DELETE:    ascii = 127; break;
	  default: break;
	}
	if (ascii) {
	  if (gciKeyboardHandlerP)
	    (*gciKeyboardHandlerP)((unsigned char) ascii, x, y);
	}
	else if (event.key.keysym.sym >= SDLK_F1 && event.key.keysym.sym <= SDLK_F12) {
	  if (gciSpecialHandlerP)
	    (*gciSpecialHandlerP)(sdlKeyToGucci(event.key.keysym.sym), x, y);
	}
      }
	break;
      case SDL_MOUSEMOTION: 
	if (gciMotionHandlerP) {
	  /* I have a feeling we should only call this if 
	     a mouse button is depressed */
	  	  (*gciMotionHandlerP)(event.motion.x, event.motion.y);
	}
	if (gciPassiveMotionHandlerP) {
	  (*gciPassiveMotionHandlerP)(event.motion.x, event.motion.y);
	}
	break;
      case SDL_MOUSEBUTTONDOWN:
      case SDL_MOUSEBUTTONUP:
	if (gciMouseHandlerP) {
	  (*gciMouseHandlerP)(sdlButtonToGucci(event.button.button),
			      sdlMouseEventToGucci(event.button.type),
			      event.button.x,
			      event.button.y);
	}
	break;
      case SDL_QUIT:
	finished = true;
	break;
      case SDL_WINDOWEVENT:
	if (event.window.event == SDL_WINDOWEVENT_EXPOSED ||
	    event.window.event == SDL_WINDOWEVENT_RESIZED ||
	    event.window.event == SDL_WINDOWEVENT_RESTORED)
	  displayDamaged = true;
	break;
      default: /* Report an unhandled event */
	break;
      }
    }

	if ( !finished ) {
		/* Let other processes run */
		// SDL_Delay(1);

		GciProcessTimerEvents();

		if (gciIdleHandlerP)
		  (*gciIdleHandlerP)();

	//     if (!gciRedisplay) {
	// 	    SDL_WaitEvent(&event);
	// 	    SDL_PushEvent(&event);
	//     }
	}
  }
}

void GciRestoreScreenSize()
{
  if ( _GciIsInitGraphicsLibrary && SDL_WasInit(SDL_INIT_VIDEO) ) {
    // A try to remove some exit crashes
    int value = 0;
    if ( SDL_GL_GetAttribute(SDL_GL_DOUBLEBUFFER,&value) == 0 )
		if ( value != 0 && window )
			SDL_GL_SwapWindow ( window );

    if ( glcontext ) { SDL_GL_DeleteContext ( glcontext ); glcontext = NULL; }
    if ( window )    { SDL_DestroyWindow ( window ); window = NULL; }
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
  }
  _GciIsInitGraphicsLibrary = false;
  finished = true;
}

void GciStoreScreenSize ()
{
}

bool GciSetScreenSize ( int width, int height,
                        int bpp, int refresh )
{
  return true;
}

void GciResizeGlut ( int width, int height )
{
}

void GciRestoreGlut()
{
}

static unsigned _GciGetAccurateTime ()
{

#ifdef WIN32

	static bool supportsHighResTime = false;
	static bool initted = false;

	static LARGE_INTEGER frequency;
	static LARGE_INTEGER firstPerformanceCount;
	static DWORD firstTickCount = 0;

	if ( !initted ) {
		initted = true;

		if ( QueryPerformanceFrequency ( &frequency ) && 
		     QueryPerformanceCounter ( &firstPerformanceCount ) ) {

			supportsHighResTime = true;
		}
		else {
			firstTickCount = GetTickCount();
		}
	}

	if ( supportsHighResTime ) {
		LARGE_INTEGER performanceCount;
		QueryPerformanceCounter ( &performanceCount );

		return (unsigned) ( 1000 * ( performanceCount.QuadPart - firstPerformanceCount.QuadPart ) / frequency.QuadPart );
	}
	else {
		return GetTickCount() - firstTickCount;
	}

	/*
	//return 1000 * ( (float) clock () / (float) CLOCKS_PER_SEC );

	LARGE_INTEGER lpFrequency;
	LARGE_INTEGER lpPerformanceCount;
	if ( QueryPerformanceFrequency ( &lpFrequency ) != 0 && QueryPerformanceCounter ( &lpPerformanceCount ) != 0 ) {

		return (unsigned) ( ( lpPerformanceCount.QuadPart * 1000 ) / lpFrequency.QuadPart );

	}

	return GetTickCount ();
	*/

#else

	// Linux version

	static bool initted = false; 
	static struct timeval startTime; 
	struct timeval tv; 
  
	if (!initted) { 
		initted = true; 
		gettimeofday(&startTime, NULL); 
		return 0; 
	} 

	gettimeofday(&tv, NULL); 
  
	long diff_usec = tv.tv_usec - startTime.tv_usec; 
	if (diff_usec < 0) { 
		diff_usec += 1000000; 
		tv.tv_sec --; 
	} 
	long diff_sec = tv.tv_sec - startTime.tv_sec; 

	return 1000 * diff_sec + diff_usec / 1000; 

#endif

}


// ReImagined: desktop size of the primary display, for borderless fullscreen.
bool GciGetDesktopSize ( int *width, int *height )
{
	SDL_DisplayMode desktop;
	if ( SDL_GetDesktopDisplayMode ( 0, &desktop ) != 0 || desktop.w <= 0 || desktop.h <= 0 )
		return false;
	if ( width ) *width = desktop.w;
	if ( height ) *height = desktop.h;
	return true;
}

// ReImagined: SDL2 display-mode enumeration (replaces SDL_ListModes).
static void _GciCollectModes ( DArray<GciScreenMode *> *out )
{
	int n = SDL_GetNumDisplayModes ( 0 );
	for ( int i = 0; i < n; ++i ) {
		SDL_DisplayMode m;
		if ( SDL_GetDisplayMode ( 0, i, &m ) != 0 ) continue;
		bool dup = false;
		for ( int j = 0; j < out->Size (); ++j )
			if ( out->ValidIndex ( j ) && out->GetData ( j )->w == m.w && out->GetData ( j )->h == m.h ) { dup = true; break; }
		if ( dup ) continue;
		GciScreenMode *newMode = new GciScreenMode;
		newMode->w = m.w;
		newMode->h = m.h;
		out->PutData ( newMode );
	}
}

GciScreenModeList *GciListScreenModes() {

	GciScreenModeList *resolutions = new DArray<GciScreenMode *>;
	DArray<GciScreenMode *> all;
	_GciCollectModes ( &all );
	for ( int i = 0; i < all.Size (); ++i ) {
		if ( !all.ValidIndex ( i ) ) continue;
		GciScreenMode *m = all.GetData ( i );
		// We don't need the really small resolutions
		if ( m->w >= 640 && m->h >= 480 ) resolutions->PutData ( m );
		else delete m;
	}
	return resolutions;
}

GciScreenMode *GciGetClosestScreenMode ( int width, int height ) {

	GciScreenMode *newMode = new GciScreenMode;
	newMode->w = width;
	newMode->h = height;

	DArray<GciScreenMode *> all;
	_GciCollectModes ( &all );

	int curdeltaW = -1, curdeltaH = -1;
	for ( int i = 0; i < all.Size (); ++i ) {
		if ( !all.ValidIndex ( i ) ) continue;
		GciScreenMode *m = all.GetData ( i );
		int deltaW = GciAbs ( width - m->w );
		int deltaH = GciAbs ( height - m->h );
		if ( curdeltaW == -1 || curdeltaH == -1 || ( deltaW + deltaH ) < ( curdeltaW + curdeltaH ) ) {
			curdeltaW = deltaW;
			curdeltaH = deltaH;
			newMode->w = m->w;
			newMode->h = m->h;
		}
		delete m;
	}

	return newMode;
}

void GciDeleteScreenModeArrayData(GciScreenModeList *modes) {

	if (modes == NULL) return;

	for ( int i = 0; i < modes->Size(); ++i )
		if ( modes->ValidIndex( i ) )
			if ( modes->GetData( i ) )
				delete modes->GetData( i );
	modes->Empty();
}

void GciSaveScreenshot( const char * file ) {

	SDL_Surface *temp;
	unsigned char *pixels;
	int i;

	if ( !window ) return;
	int w = screenW;
	int h = screenH;

	temp = SDL_CreateRGBSurface(0, w, h, 24,
#if SDL_BYTEORDER == SDL_LIL_ENDIAN
	0x000000FF, 0x0000FF00, 0x00FF0000, 0
#else
	0x00FF0000, 0x0000FF00, 0x000000FF, 0
#endif
	);
	if (temp == NULL)
		return;

	pixels = (unsigned char *)malloc(3 * w * h);
	if (pixels == NULL)
	{
		SDL_FreeSurface(temp);
		return;
	}

	glReadPixels(0, 0, w, h, GL_RGB, GL_UNSIGNED_BYTE, pixels);

	for (i=0; i<h; i++)
		memcpy(((char *) temp->pixels) + temp->pitch * i, pixels + 3*w * (h-i-1), w*3);
	free(pixels);

	SDL_SaveBMP(temp, file);
	SDL_FreeSurface(temp);
	return;
}

bool GciAppVisible ()
{

	if ( !window ) return false;
	Uint32 flags = SDL_GetWindowFlags ( window );
	return ( flags & SDL_WINDOW_SHOWN ) && !( flags & SDL_WINDOW_MINIMIZED );

}

#endif // USE_SDL
