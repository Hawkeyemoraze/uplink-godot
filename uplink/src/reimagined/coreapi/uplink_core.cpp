// ReImagined (core API): see uplink_core.h.
#include "uplink_core.h"

#include <string>
#include <vector>
#ifdef _WIN32
#include <direct.h>
#include <stdlib.h>
#include <wchar.h>
#include <windows.h>
#define RI_CHDIR _chdir
#define getcwd _getcwd
#else
#include <unistd.h>
#define RI_CHDIR chdir
#endif

#include <SDL.h>

#include "gucci.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"

bool RiCoreInit ( const char *exePath, int argc, char **argv );   // uplink.cpp
void RiCoreShutdown ();
std::string RiBotExecute ( const std::string &line );                // reimagined/bot/bot.cpp
void RiSmokeMouse ( int button, int state, int x, int y );           // app/opengl.cpp
void RiSmokeMouseMove ( int x, int y );
void RiSmokeKey ( unsigned char key );
void RiSmokeSpecialKey ( int key );

namespace {
bool s_running = false;
std::string s_reply;
std::string s_cmdReply;
std::string s_eventsReply;
}

#ifdef _WIN32
// A host sets variables such as UPLINK_HIDDEN_WINDOW just before uc_init (Godot's
// OS.set_environment). That changes the process environment block, but the C runtime keeps
// its own copy for getenv, made when it started, so the game never saw them: on Windows the
// classic window opened visibly next to Godot's. Copy the game's variables into the runtime.
static void SyncHostEnvironment ()
{
	wchar_t *block = GetEnvironmentStringsW ();
	if ( !block ) return;
	for ( const wchar_t *p = block; *p; p += wcslen ( p ) + 1 ) {
		if ( wcsncmp ( p, L"UPLINK_", 7 ) == 0 || wcsncmp ( p, L"RI_", 3 ) == 0 || wcsncmp ( p, L"SDL_", 4 ) == 0 )
			_wputenv ( p );
	}
	FreeEnvironmentStringsW ( block );
}
#endif

UC_API int uc_init ( const char *gameDir, int argc, const char **argv )
{
	if ( s_running ) return 1;
#ifdef _WIN32
	SyncHostEnvironment ();
#endif
	std::string dir = gameDir && *gameDir ? gameDir : ".";
	if ( RI_CHDIR ( dir.c_str () ) != 0 ) return 0;   // the game reads data/ and locales/ relative to its folder
	char cwd [1024] = "";
	std::string exe = std::string ( getcwd ( cwd, sizeof ( cwd ) ) ? cwd : "." ) + "/uplink";
	std::vector<std::string> store;
	store.push_back ( exe );
	for ( int i = 0; i < argc; ++i ) store.push_back ( argv [i] ? argv [i] : "" );
	std::vector<char *> args;
	for ( size_t i = 0; i < store.size (); ++i ) args.push_back ( &store [i] [0] );
	args.push_back ( NULL );
	s_running = RiCoreInit ( exe.c_str (), (int) store.size (), &args [0] );
	return s_running ? 1 : 0;
}

UC_API void uc_step ( void )
{
	if ( s_running && !GciMainLoopFinished () ) { GciMakeContextCurrent (); GciMainLoopStep (); }
}

UC_API int uc_finished ( void )
{
	return ( !s_running || GciMainLoopFinished () ) ? 1 : 0;
}

UC_API const char *uc_execute ( const char *line )
{
	s_reply = s_running ? RiBotExecute ( line ? line : "" ) : std::string ( "error: not running\n" );
	return s_reply.c_str ();
}

UC_API const char *uc_command ( const char *request )
{
	s_cmdReply = RiCmdRunText ( request ? request : "" );
	return s_cmdReply.c_str ();
}

UC_API const char *uc_events ( long long since, int max )
{
	s_eventsReply = RiJsonWrite ( RiEventsSince ( since < 0 ? 0 : since, max <= 0 ? 256 : max ) );
	return s_eventsReply.c_str ();
}

UC_API void uc_set_capture ( int on ) { GciSetFrameCapture ( on != 0 ); }

UC_API const unsigned char *uc_frame ( int *width, int *height )
{
	int w = 0, h = 0;
	const unsigned char *p = GciGetCapturedFrame ( &w, &h );
	if ( width ) *width = w;
	if ( height ) *height = h;
	return p;
}

UC_API void uc_mouse ( int button, int state, int x, int y )
{
	if ( s_running ) RiSmokeMouse ( button, state, x, y );
}

UC_API void uc_mouse_move ( int x, int y ) { if ( s_running ) RiSmokeMouseMove ( x, y ); }
UC_API void uc_key ( unsigned char ascii ) { if ( s_running ) RiSmokeKey ( ascii ); }
UC_API void uc_special_key ( int key ) { if ( s_running ) RiSmokeSpecialKey ( key ); }

UC_API void uc_shutdown ( void )
{
	if ( !s_running ) return;
	RiCoreShutdown ();
	SDL_Quit ();   // audio, timer and helper-window threads must be gone before the host unloads SDL2
	s_running = false;
}
