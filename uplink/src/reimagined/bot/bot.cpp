// ReImagined: bot control mode. See bot.h and docs/reimagined/BOT.md.
// Each poll reads <dir>/cmd.txt (one command per line), runs it through the same
// input handlers a real mouse and keyboard use, and writes <dir>/reply.txt.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <map>
#include <vector>

#include "eclipse.h"
#include "gucci.h"

#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/company/mission.h"
#include "interface/interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "reimagined/heat/heat.h"
#include "reimagined/cmd/agent_ops.h"
#include "reimagined/cmd/cmd.h"

#include "reimagined/bot/bot.h"
#include "reimagined/bot/filerows.h"
#include "interface/remoteinterface/fileserverscreen_interface.h"	// ReImagined: scroll offset for files
#include "reimagined/pursuit/pursuit_game.h"

// Input handlers defined in app/opengl.cpp
void RiSmokeKey ( unsigned char key );
void RiSmokeSpecialKey ( int key );
void RiSmokeMouse ( int button, int state, int x, int y );
void RiSmokePassiveMouse ( int x, int y );

namespace {

std::string s_dir;

std::map<std::string, RiBotCommandFunc> &Commands ()
{
	static std::map<std::string, RiBotCommandFunc> commands;
	return commands;
}

std::string OneLine ( const char *text )
{
	std::string s = text ? text : "";
	for ( size_t i = 0; i < s.size (); ++i )
		if ( s [i] == '\n' || s [i] == '\r' || s [i] == '|' ) s [i] = ' ';
	return s;
}

// name|x,y,w,h|caption|tooltip, front-most first. Optional filter on name or caption.
std::string CmdList ( const std::string &filter )
{
	std::string out;
	for ( int i = 0; i < EclGetNumButtons (); ++i ) {
		Button *b = EclGetButtonAtIndex ( i );
		if ( !b || !b->name ) continue;
		std::string name = OneLine ( b->name ), caption = OneLine ( b->caption );
		if ( !filter.empty () && name.find ( filter ) == std::string::npos && caption.find ( filter ) == std::string::npos ) continue;
		char box [64];
		snprintf ( box, sizeof ( box ), "|%d,%d,%d,%d|", b->x, b->y, b->width, b->height );
		out += name + box + caption + "|" + OneLine ( b->tooltip ) + "\n";
	}
	return out;
}

void ClickAt ( int x, int y )
{
	RiSmokePassiveMouse ( x, y );
	RiSmokeMouse ( GCI_LEFT_BUTTON, GCI_DOWN, x, y );
	RiSmokeMouse ( GCI_LEFT_BUTTON, GCI_UP, x, y );
}

std::string CmdClick ( const std::string &name )
{
	Button *b = EclGetButton ( (char *) name.c_str () );
	if ( !b ) return "error: no button '" + name + "'\n";
	int x = b->x + b->width / 2, y = b->y + b->height / 2;
	char *top = EclGetButtonAtCoord ( x, y );
	if ( !top || name != top ) return std::string ( "error: covered by '" ) + ( top ? top : "" ) + "'\n";
	ClickAt ( x, y );
	return "ok\n";
}

std::string CmdClickAt ( const std::string &args )
{
	int x, y;
	if ( sscanf ( args.c_str (), "%d %d", &x, &y ) != 2 ) return "error: usage clickat x y\n";
	ClickAt ( x, y );
	return "ok\n";
}

// Types into the text field under the pointer (click it first).
std::string CmdType ( const std::string &text )
{
	for ( size_t i = 0; i < text.size (); ++i ) RiSmokeKey ( (unsigned char) text [i] );
	return "ok\n";
}

std::string CmdKey ( const std::string &key )
{
	if      ( key == "enter" )     RiSmokeKey ( 13 );
	else if ( key == "esc" )       RiSmokeKey ( 27 );
	else if ( key == "tab" )       RiSmokeKey ( 9 );
	else if ( key == "backspace" ) RiSmokeKey ( 8 );
	else return "error: key is enter, esc, tab or backspace\n";
	return "ok\n";
}

std::string CmdShot ( const std::string & )
{
	RiSmokeSpecialKey ( GCI_KEY_F12 );
	return "ok: saved to the screenshots folder in the user folder\n";
}

// ReImagined (command layer step 3, COMMANDS.md): text commands that read the game are formatters over the
// shared game commands, so the bot text, the Godot apps and the command API share one implementation.
// Ask runs a command; Refused turns a failed reply into the bot's error line.
RiJson Ask ( const char *name, const RiJson &args = RiJson::Object () )
{
	return RiCmdRun ( name, args );
}

bool Refused ( const RiJson &reply, std::string &text )
{
	if ( reply.GetBool ( "ok", false ) ) return false;
	const RiJson *e = reply.Get ( "error" );
	std::string code = e ? e->GetString ( "code", "" ) : "";
	text = code == "no_game" ? std::string ( "error: no game running\n" ) : "error: " + ( e ? e->GetString ( "message", "" ) : code ) + "\n";
	return true;
}

const RiJson &Result ( const RiJson &reply )
{
	static const RiJson none = RiJson::Object ();
	const RiJson *r = reply.Get ( "result" );
	return r ? *r : none;
}

double Number ( const RiJson &j, const char *key )
{
	const RiJson *v = j.Get ( key );
	return v && v->type == RiJson::NUMBER ? v->number : 0;
}

const std::vector<RiJson> &Items ( const RiJson &j, const char *key )
{
	static const std::vector<RiJson> none;
	const RiJson *v = j.Get ( key );
	return v && v->type == RiJson::ARRAY ? v->items : none;
}

std::string CmdState ( const std::string & )
{
	RiJson reply = Ask ( "game.state" );
	const RiJson &r = Result ( reply );
	if ( !r.GetBool ( "running", false ) ) return "running=0\n";
	char buf [512];
	snprintf ( buf, sizeof ( buf ), "running=1\nhandle=%s\ndate=%s\nbalance=%d\nrating=%d\nmissions=%d\nmessages=%d\n",
	           r.GetString ( "handle", "" ).c_str (), r.GetString ( "date", "" ).c_str (), r.GetInt ( "balance", 0 ),
	           r.GetInt ( "rating", 0 ), r.GetInt ( "missions", 0 ), r.GetInt ( "messages", 0 ) );
	return buf;
}

// ---- reading the game, so a player-bot does not depend on what is drawn ----

Player *ThePlayer ()
{
	return game && game->IsRunning () ? game->GetWorld ()->GetPlayer () : NULL;
}

const char *NOT_RUNNING = "error: no game running\n";

std::string Format ( const char *fmt, ... )
{
	char buf [1024];
	va_list args;
	va_start ( args, fmt );
	vsnprintf ( buf, sizeof ( buf ), fmt, args );
	va_end ( args );
	return buf;
}

std::string ListData ( DataBank *bank )
{
	std::string out = Format ( "size=%d\n", bank->GetSize () );
	for ( int i = 0; i < bank->GetSize (); ++i ) {
		Data *data = bank->GetDataFile ( i );
		if ( data )
			out += Format ( "%d|%s|%s|v%.1f|size=%d|enc=%d|memory=%d\n", i, data->title.c_str (),
			                data->TYPE == DATATYPE_PROGRAM ? "program" : "data", data->version, data->size,
			                data->encrypted, bank->GetMemoryIndex ( i ) );
	}
	return out;
}

Computer *RemoteComputer ()
{
	Player *player = ThePlayer ();
	VLocation *host = player ? player->GetRemoteHost () : NULL;
	return host ? host->GetComputer () : NULL;
}

std::string CmdWhere ( const std::string & )
{
	RiJson reply = Ask ( "game.state" );
	const RiJson &r = Result ( reply );
	const RiJson *remote = r.Get ( "remote" );
	const RiJson *trace = r.Get ( "trace" );
	if ( !r.GetBool ( "running", false ) || !remote || remote->GetString ( "computer", "" ).empty () ) return NOT_RUNNING;
	return Format ( "ip=%s\ncomputer=%s\ncompany=%s\ntrace=%d\n", remote->GetString ( "ip", "" ).c_str (), remote->GetString ( "computer", "" ).c_str (),
	                remote->GetString ( "company", "" ).c_str (), trace && trace->GetBool ( "active", false ) ? 1 : 0 );
}

// ReImagined: on the file server screen the buttons ("fileserverscreen_file <row>") count free-space rows too, so
// the data index is not the button number. 'row' is the number to click; free-space rows are listed as "free".
// Same walk as FileServerScreenInterface::GetInfoRowDisplayDataBank.
std::string CmdFiles ( const std::string & )
{
	if ( !RemoteComputer () ) return NOT_RUNNING;
	RiJson reply = Ask ( "remote.files" );
	std::string out;
	if ( Refused ( reply, out ) ) return out;
	const RiJson &r = Result ( reply );
	out = Format ( "size=%d\noffset=%d\n", r.GetInt ( "memory", 0 ), r.GetInt ( "offset", 0 ) );   // offset = rows scrolled off the top; button = row - offset
	const std::vector<RiJson> &rows = Items ( r, "rows" );
	for ( size_t i = 0; i < rows.size (); ++i ) {
		const RiJson &w = rows [i];
		if ( w.GetBool ( "free", false ) ) out += Format ( "row=%d|free|size=%d|memory=%d\n", w.GetInt ( "row", 0 ), w.GetInt ( "size", 0 ), w.GetInt ( "memory", 0 ) );
		else out += Format ( "row=%d|%d|%s|%s|v%.1f|size=%d|enc=%d|memory=%d\n", w.GetInt ( "row", 0 ), w.GetInt ( "index", 0 ), w.GetString ( "title", "" ).c_str (),
		                     w.GetString ( "type", "" ).c_str (), Number ( w, "version" ), w.GetInt ( "size", 0 ), w.GetInt ( "encrypted", 0 ), w.GetInt ( "memory", 0 ) );
	}
	return out;
}

std::string CmdSoftware ( const std::string & )
{
	Player *player = ThePlayer ();
	return player ? ListData ( &player->gateway.databank ) : NOT_RUNNING;
}

std::string CmdLogs ( const std::string & )
{
	if ( !RemoteComputer () ) return NOT_RUNNING;
	RiJson reply = Ask ( "remote.logs" );
	std::string out;
	if ( Refused ( reply, out ) ) return out;
	const std::vector<RiJson> &logs = Items ( Result ( reply ), "logs" );
	for ( size_t i = 0; i < logs.size (); ++i )
		out += Format ( "%d|type=%d|from=%s|", logs [i].GetInt ( "index", 0 ), logs [i].GetInt ( "type", 0 ), logs [i].GetString ( "from_ip", "" ).c_str () ) +
		       OneLine ( logs [i].GetString ( "text", "" ).c_str () ) + "\n";
	return out;
}

std::string CmdMissions ( const std::string & )
{
	Player *player = ThePlayer ();
	if ( !player ) return NOT_RUNNING;
	std::string out;
	for ( int i = 0; i < player->missions.Size (); ++i ) {
		Mission *m = player->missions.GetData ( i );
		if ( m ) out += Format ( "%d|%s|pay=%d|", i, m->employer.c_str (), m->payment ) + OneLine ( m->description ) + "|" +		// ReImagined: RiString
		                OneLine ( m->GetFullDetails () ) + "\n";
	}
	return out;
}

std::string CmdMessages ( const std::string & )
{
	Player *player = ThePlayer ();
	if ( !player ) return NOT_RUNNING;
	std::string out;
	for ( int i = 0; i < player->messages.Size (); ++i ) {
		Message *m = player->messages.GetData ( i );
		if ( m ) out += Format ( "%d|%s|", i, m->from.c_str () ) + OneLine ( m->GetSubject () ) + "|" + OneLine ( m->GetBody () ) + "\n";
	}
	return out;
}

std::string CmdLinks ( const std::string &filter )
{
	RiJson reply = Ask ( "links.list" );
	std::string out;
	if ( Refused ( reply, out ) ) return out;
	const std::vector<RiJson> &links = Items ( Result ( reply ), "links" );
	for ( size_t i = 0; i < links.size (); ++i ) {
		std::string line = links [i].GetString ( "ip", "" ) + "|" + OneLine ( links [i].GetString ( "computer", "" ).c_str () ) + "\n";
		if ( filter.empty () || line.find ( filter ) != std::string::npos ) out += line;     // the filter matches the whole line, as before
	}
	return out;
}

std::string CmdHeat ( const std::string & )
{
	RiJson reply = Ask ( "agent.heat", RiJson::Object ().Set ( "top", RiJson::Num ( 20 ) ) );
	std::string out;
	if ( Refused ( reply, out ) ) return out;
	const RiJson &r = Result ( reply );
	out = Format ( "total=%d\n", r.GetInt ( "total", 0 ) );
	const std::vector<RiJson> &top = Items ( r, "top" );
	for ( size_t i = 0; i < top.size (); ++i ) out += Format ( "%s|%.1f\n", top [i].GetString ( "key", "" ).c_str (), Number ( top [i], "heat" ) );
	return out;
}

// Starts a program from the gateway memory, as the software menu does. Click its target next.
// run <title> [version]; the same path as the software.run command (cmd/agent_ops.h).
std::string CmdRun ( const std::string &args )
{
	if ( !ThePlayer () ) return NOT_RUNNING;
	size_t sp = args.find ( ' ' );
	std::string title = args.substr ( 0, sp );
	float version = sp == std::string::npos ? 0.0f : (float) atof ( args.c_str () + sp + 1 ), ran = 0;
	switch ( RiAgentRunSoftware ( title, version, ran ) ) {
		case RI_RUN_OK:          return "ok\n";
		case RI_RUN_NOT_PROGRAM: return "error: '" + title + "' is data, not a program\n";
		case RI_RUN_REFUSED:     return "error: the task manager did not start '" + title + "'\n";
		default:                 return "error: you do not own '" + title + "' (see software)\n";
	}
}

std::string Run ( const std::string &line )
{
	size_t space = line.find ( ' ' );
	std::string name = line.substr ( 0, space );
	std::string args = space == std::string::npos ? "" : line.substr ( space + 1 );
	std::map<std::string, RiBotCommandFunc>::iterator it = Commands ().find ( name );
	if ( it == Commands ().end () ) return "error: unknown command '" + name + "'\n";
	return it->second ( args );
}

// One command per timer tick, so the game updates and redraws between them.
std::vector<std::string> s_queue;
size_t s_next = 0;
std::string s_reply;

void Poll ( int )
{
	if ( app->Closed () ) return;

	if ( s_next >= s_queue.size () ) {
		std::string path = s_dir + "/cmd.txt";
		FILE *file = fopen ( path.c_str (), "rb" );
		if ( file ) {
			std::string text;
			int c;
			while ( ( c = fgetc ( file ) ) != EOF ) if ( c != '\r' ) text += (char) c;
			fclose ( file );
			remove ( path.c_str () );
			s_queue.clear ();
			s_next = 0;
			s_reply.clear ();
			size_t start = 0;
			while ( start < text.size () ) {
				size_t end = text.find ( '\n', start );
				if ( end == std::string::npos ) end = text.size ();
				if ( end > start ) s_queue.push_back ( text.substr ( start, end - start ) );
				start = end + 1;
			}
		}
	}

	if ( s_next < s_queue.size () ) {
		const std::string line = s_queue [s_next++];
		s_reply += "> " + line + "\n" + Run ( line );
		if ( s_next >= s_queue.size () ) {
			// written aside and renamed, so the reader never sees half a reply
			std::string tmp = s_dir + "/reply.tmp", done = s_dir + "/reply.txt";
			FILE *file = fopen ( tmp.c_str (), "wb" );
			if ( file ) {
				fwrite ( s_reply.data (), 1, s_reply.size (), file );
				fclose ( file );
				remove ( done.c_str () );
				rename ( tmp.c_str (), done.c_str () );
			}
		}
	}

	GciTimerFunc ( 200, Poll, 0 );
}

} // namespace

void RiBotRegisterCommand ( const char *name, RiBotCommandFunc func )
{
	Commands () [name] = func;
}

static void RegisterBuiltins ();

std::string RiBotExecute ( const std::string &line )     // ReImagined: lets the player-bot (bot_play.cpp) reuse the commands
{
	RegisterBuiltins ();
	return Run ( line );
}

// ReImagined: the built-in commands, also registered on first use by RiBotExecute so smoke modes can drive the game without a bot folder
static void RegisterBuiltins ()
{
	if ( Commands ().count ( "click" ) ) return;
	RiBotRegisterCommand ( "list", CmdList );
	RiBotRegisterCommand ( "click", CmdClick );
	RiBotRegisterCommand ( "clickat", CmdClickAt );
	RiBotRegisterCommand ( "type", CmdType );
	RiBotRegisterCommand ( "key", CmdKey );
	RiBotRegisterCommand ( "shot", CmdShot );
	RiBotRegisterCommand ( "state", CmdState );
	RiBotRegisterCommand ( "where", CmdWhere );
	RiBotRegisterCommand ( "files", CmdFiles );
	RiBotRegisterCommand ( "software", CmdSoftware );
	RiBotRegisterCommand ( "logs", CmdLogs );
	RiBotRegisterCommand ( "missions", CmdMissions );
	RiBotRegisterCommand ( "messages", CmdMessages );
	RiBotRegisterCommand ( "links", CmdLinks );
	RiBotRegisterCommand ( "heat", CmdHeat );
	RiBotRegisterCommand ( "run", CmdRun );
	RiPursuit_RegisterBot ();	// ReImagined: trace command
}

void RiBot_Start ()
{
	const char *dir = getenv ( "UPLINK_BOT_DIR" );
	if ( !dir || !*dir ) return;
	s_dir = dir;
	RegisterBuiltins ();
	printf ( "[bot] listening in %s\n", s_dir.c_str () );
	GciTimerFunc ( 500, Poll, 0 );
}
