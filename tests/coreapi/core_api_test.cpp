// ReImagined (core API): drives the game through uplink_core with no window shown and only
// bot commands, the way the Godot front end does. Run under xvfb-run with the bin folder as
// the first argument (tools/ci/coreapi-linux.sh). Exit code 0 = pass.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

#include "reimagined/coreapi/uplink_core.h"

static int fails = 0;
static void Check ( bool ok, const char *what, const std::string &detail = "" )
{
	printf ( "%s  %s%s%s\n", ok ? "ok  " : "FAIL", what, detail.empty () ? "" : ": ", detail.c_str () );
	if ( !ok ) ++fails;
}

static void Steps ( int n ) { for ( int i = 0; i < n && !uc_finished (); ++i ) uc_step (); }

int main ( int argc, char **argv )
{
	const char *bin = argc > 1 ? argv [1] : ".";
	const char *args [] = { "-graphics_fullscreen" };
	time_t start = time ( NULL );
	Check ( uc_init ( bin, 1, args ) == 1, "init" );
	if ( fails ) return 1;

	Steps ( 30 );
	Check ( !uc_finished (), "running after 30 frames" );

	std::string reply = uc_execute ( "newagent coretest" );
	Check ( reply.find ( "error" ) == std::string::npos, "newagent", reply );
	Steps ( 60 );

	reply = uc_execute ( "state" );
	Check ( reply.find ( "coretest" ) != std::string::npos, "state names the new agent", reply );

	// A fresh profile plays the first-run intro on timers; it used to end in its own NewGame
	// about 20 seconds after start-up and replace the agent just registered.
	time_t until = start + 30;
	while ( time ( NULL ) < until && !uc_finished () ) uc_step ();
	reply = uc_execute ( "state" );
	Check ( reply.find ( "coretest" ) != std::string::npos, "agent still playing after the first-run intro's timers", reply );
	// ... and the next launch must show the login screen, not the intro again.
	reply = uc_execute ( "option game_firsttime" );
	Check ( reply.find ( "game_firsttime=0" ) != std::string::npos, "first-run intro is done once an agent exists", reply );

	reply = uc_execute ( "nosuchcommand" );
	Check ( reply.find ( "unknown command" ) != std::string::npos, "unknown command is reported", reply );

	uc_set_capture ( 1 );
	Steps ( 5 );
	int w = 0, h = 0;
	const unsigned char *px = uc_frame ( &w, &h );
	Check ( px != NULL && w > 0 && h > 0, "frame captured" );
	if ( px ) {
		long lit = 0;
		for ( long i = 0; i < (long) w * h; ++i ) if ( px [i * 4] | px [i * 4 + 1] | px [i * 4 + 2] ) ++lit;
		char buf [64]; snprintf ( buf, sizeof buf, "%dx%d, %ld lit pixels", w, h, lit );
		Check ( lit > (long) w * h / 100, "frame has content", buf );
	}

	printf ( "%s\n", fails ? "CORE API TEST FAILED" : "CORE API TEST PASSED" );
	fflush ( stdout );
	std::_Exit ( fails ? 1 : 0 );   // the game's own shutdown is not part of this test
}
