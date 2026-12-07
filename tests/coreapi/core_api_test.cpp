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

	// at the login menu, before any game exists, the command layer must answer (not assert)
	std::string menu = uc_command ( "{\"cmd\":\"game.state\"}" );
	Check ( menu.find ( "\"running\":false" ) != std::string::npos, "game.state at the menu", menu );
	menu = uc_events ( 0, 0 );
	Check ( menu.find ( "\"events\":" ) != std::string::npos, "uc_events at the menu", menu );
	menu = uc_command ( "{\"cmd\":\"links.list\"}" );
	Check ( menu.find ( "\"no_game\"" ) != std::string::npos, "in-game command at the menu is no_game", menu );

	// session.* at the menu, before the first game (no world: Game::GetWorld would assert)
	menu = uc_command ( "{\"cmd\":\"session.list\"}" );
	Check ( menu.find ( "\"running\":false" ) != std::string::npos && menu.find ( "\"cities\":[\"" ) != std::string::npos, "session.list at the menu", menu.substr ( 0, 300 ) );
	menu = uc_command ( "{\"cmd\":\"session.end\"}" );
	Check ( menu.find ( "\"no_agent\"" ) != std::string::npos, "session.end at the menu is no_agent", menu );

	// At the menu (no world yet) probes that need a game report a skip; none may crash or report CHANGED.
	std::string reply = uc_execute ( "text roundtrip" );
	Check ( reply.find ( "probes=" ) != std::string::npos && reply.find ( "CHANGED" ) == std::string::npos, "text probes at the menu", reply );

	reply = uc_execute ( "newagent coretest" );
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

	// UTF-8 strings phase (docs/reimagined/TEXT.md): every converted text field keeps long UTF-8 through save/load.
	reply = uc_execute ( "text roundtrip" );
	Check ( reply.find ( "skipped=0" ) != std::string::npos && reply.find ( "CHANGED" ) == std::string::npos, "text fields keep long UTF-8", reply );

	reply = uc_execute ( "nosuchcommand" );
	Check ( reply.find ( "unknown command" ) != std::string::npos, "unknown command is reported", reply );

	// the command layer (docs/reimagined/COMMANDS.md)
	reply = uc_command ( "{\"cmd\":\"game.state\",\"id\":7}" );
	Check ( reply.find ( "\"ok\":true" ) != std::string::npos && reply.find ( "\"handle\":\"coretest\"" ) != std::string::npos
	        && reply.find ( "\"id\":7" ) != std::string::npos, "uc_command game.state", reply );
	reply = uc_command ( "{\"cmd\":\"cmd.list\"}" );
	Check ( reply.find ( "\"name\":\"events.since\"" ) != std::string::npos, "uc_command cmd.list", reply.substr ( 0, 300 ) );
	reply = uc_command ( "{\"cmd\":\"no.such\"}" );
	Check ( reply.find ( "\"code\":\"unknown_command\"" ) != std::string::npos, "uc_command unknown command", reply );
	reply = uc_command ( "{oops" );
	Check ( reply.find ( "\"code\":\"bad_request\"" ) != std::string::npos, "uc_command bad JSON", reply );
	reply = uc_events ( 0, 0 );
	Check ( reply.find ( "\"type\":\"session.started\"" ) != std::string::npos && reply.find ( "coretest" ) != std::string::npos,
	        "uc_events has session.started", reply.substr ( 0, 400 ) );

	// Text bot commands are formatters over the game commands (COMMANDS.md, step 3): same facts, one implementation.
	{
		std::string links = uc_execute ( "links" ), json = uc_command ( "{\"cmd\":\"links.list\"}" );
		size_t lines = 0;
		for ( size_t i = 0; i < links.size (); ++i ) if ( links [i] == '\n' ) ++lines;
		char want [32]; snprintf ( want, sizeof want, "\"count\":%d", (int) lines );
		Check ( lines > 0 && json.find ( want ) != std::string::npos, "bot links = links.list", links + json.substr ( 0, 200 ) );
		std::string where = uc_execute ( "where" ), state = uc_command ( "{\"cmd\":\"game.state\"}" );
		size_t at = where.find ( "computer=" ), end = where.find ( '\n', at );
		std::string comp = at == std::string::npos ? "" : where.substr ( at + 9, end - at - 9 );
		Check ( !comp.empty () && state.find ( "\"computer\":\"" + comp + "\"" ) != std::string::npos, "bot where = game.state remote", where );
		// software and mail: one text line per item of software.list / messages.list
		std::string sw = uc_execute ( "software" ), swj = uc_command ( "{\"cmd\":\"software.list\"}" );
		size_t swLines = 0, from = 0;
		for ( size_t i = 0; i < sw.size (); ++i ) if ( sw [i] == '\n' ) ++swLines;
		size_t swItems = 0;
		while ( ( from = swj.find ( "\"slot\":", from ) ) != std::string::npos ) { ++swItems; ++from; }
		Check ( swItems > 0 && swLines == swItems + 1, "bot software = software.list", sw );
		std::string mail = uc_execute ( "messages" ), mailj = uc_command ( "{\"cmd\":\"message.read\",\"args\":{\"index\":0}}" );
		size_t subj = mailj.find ( "\"subject\":\"" );
		std::string subject = subj == std::string::npos ? "" : mailj.substr ( subj + 11, mailj.find ( '"', subj + 11 ) - subj - 11 );
		Check ( !subject.empty () && mail.find ( "|" + subject + "|" ) != std::string::npos, "bot messages = message.read", mail.substr ( 0, 200 ) );
		// a paused game is still a session for the text bot too (it reads game.state)
		uc_command ( "{\"cmd\":\"game.speed\",\"args\":{\"speed\":0}}" );
		reply = uc_execute ( "state" );
		Check ( reply.find ( "running=1" ) != std::string::npos && reply.find ( "handle=coretest" ) != std::string::npos, "bot state while paused", reply );
		uc_command ( "{\"cmd\":\"game.speed\",\"args\":{\"speed\":1}}" );
	}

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
