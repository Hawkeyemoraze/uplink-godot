// ReImagined: C5 one-off puzzle hacks, game side and trigger API. See c5game.h.

#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "app/app.h"
#include "app/globals.h"
#include "app/serialise.h"

#include "options/options.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/connection.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/namegenerator.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/plotgenerator.h"
#include "world/company/mission.h"

#include "reimagined/core/saveext.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/localization/localization.h"
#include "reimagined/puzzles/c5game.h"
#include "reimagined/puzzles/c5ids.h"
#include "reimagined/puzzles/c5logic.h"
#include "reimagined/puzzles/c5screen.h"
#include "reimagined/security/securityv2.h"
#include "reimagined/stats/lifestats.h"

#include "mmgr.h"

#define C5_OPTION   "game_c5_classic_story"


// ---- Data ------------------------------------------------------------------------

static bool g_loaded = false;

static void PuzzleFileFn ( const RiJson &root, const std::string &source, int, void * )
{
	std::vector<std::string> warnings;
	RiC5DefsApplyFile ( root, source, warnings );
	for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "DATA : %s\n", warnings[i].c_str () );
}

void RiC5EnsureLoaded ()
{
	if ( g_loaded ) return;
	g_loaded = true;
	RiC5DefsClear ();
	int files = RiForEachDataFile ( "data/puzzles/", PuzzleFileFn, NULL );
	printf ( "DATA : loaded %d C5 puzzle(s) from %d file(s)\n", RiC5DefCount (), files );
}

const RiC5PuzzleDef *RiC5Def ( const char *puzzleid )
{
	RiC5EnsureLoaded ();
	return RiC5DefFind ( puzzleid );
}


// ---- Saved state -------------------------------------------------------------------

struct C5State
{
	int solved, failures, hinted, fallback, correct;
	std::string answer, progress;
	RiC5Kv vars;
	C5State () : solved ( 0 ), failures ( 0 ), hinted ( 0 ), fallback ( 0 ), correct ( 0 ) {}
};

static std::map<std::string, C5State> g_states;
static int          g_classic = 0;      // classic-mission puzzles for this agent
static unsigned int g_salt = 0;
static std::vector<RiC5Listener> &Listeners ()
{
	static std::vector<RiC5Listener> l;
	return l;
}

static C5State &State ( const char *id ) { return g_states[id ? id : ""]; }

static void WriteInt ( FILE *f, int v ) { fwrite ( &v, sizeof ( v ), 1, f ); }

static void WriteStr ( FILE *f, const std::string &s )
{
	int n = (int) s.size ();
	WriteInt ( f, n );
	if ( n ) fwrite ( s.data (), 1, n, f );
}

static bool ReadInt ( FILE *f, int &v ) { return FileReadData ( &v, sizeof ( v ), 1, f ); }

static bool ReadStr ( FILE *f, std::string &s )
{
	int n = 0;
	if ( !ReadInt ( f, n ) || n < 0 || n > 65536 ) return false;
	s.assign ( n, '\0' );
	return n == 0 || FileReadData ( &s[0], 1, n, f );
}

static void C5_Save ( FILE *f )
{
	WriteInt ( f, g_classic );
	WriteInt ( f, (int) g_salt );
	WriteInt ( f, (int) g_states.size () );
	for ( std::map<std::string, C5State>::const_iterator it = g_states.begin (); it != g_states.end (); ++it ) {
		const C5State &s = it->second;
		WriteStr ( f, it->first );
		WriteInt ( f, s.solved );
		WriteInt ( f, s.failures );
		WriteInt ( f, s.hinted );
		WriteInt ( f, s.fallback );
		WriteInt ( f, s.correct );
		WriteStr ( f, s.answer );
		WriteStr ( f, s.progress );
		WriteInt ( f, (int) s.vars.size () );
		for ( RiC5Kv::const_iterator v = s.vars.begin (); v != s.vars.end (); ++v ) {
			WriteStr ( f, v->first );
			WriteStr ( f, v->second );
		}
	}
}

static bool C5_Load ( FILE *f, int )
{
	int salt = 0, count = 0;
	if ( !ReadInt ( f, g_classic ) || !ReadInt ( f, salt ) || !ReadInt ( f, count ) ) return false;
	g_salt = (unsigned int) salt;
	if ( count < 0 || count > 4096 ) return false;
	for ( int i = 0; i < count; ++i ) {
		std::string id;
		C5State s;
		int nvars = 0;
		if ( !ReadStr ( f, id ) ) return false;
		if ( !ReadInt ( f, s.solved ) || !ReadInt ( f, s.failures ) || !ReadInt ( f, s.hinted ) ||
		     !ReadInt ( f, s.fallback ) || !ReadInt ( f, s.correct ) ) return false;
		if ( !ReadStr ( f, s.answer ) || !ReadStr ( f, s.progress ) ) return false;
		if ( !ReadInt ( f, nvars ) || nvars < 0 || nvars > 256 ) return false;
		for ( int v = 0; v < nvars; ++v ) {
			std::string k, val;
			if ( !ReadStr ( f, k ) || !ReadStr ( f, val ) ) return false;
			s.vars[k] = val;
		}
		g_states[id] = s;
	}
	return true;
}

static void C5_Reset ()
{
	g_states.clear ();
	g_classic = 0;          // agents created before C5 keep their vanilla missions
	g_salt = 0x0C5u;
}

RI_REGISTER_SAVE_EXTENSION ( "C5.puzzles", 1, C5_Save, C5_Load, C5_Reset );

void RiC5OnNewGame ()
{
	C5_Reset ();
	Option *opt = app->GetOptions ()->GetOption ( (char *) C5_OPTION );
	g_classic = opt ? ( opt->value != 0 ) : 1;
	g_salt = 0;
	for ( int i = 0; i < 4; ++i )
		g_salt = ( g_salt << 8 ) | (unsigned int) NumberGenerator::RandomNumber ( 256 );
	if ( !g_salt ) g_salt = 0xC5C5u;
}

bool RiC5ClassicStoryOn () { return g_classic != 0; }

unsigned int RiC5Seed ( const char *puzzleid ) { return RiC5Hash ( puzzleid, g_salt ); }

std::string RiC5Progress ( const char *puzzleid ) { return State ( puzzleid ).progress; }

void RiC5SetProgress ( const char *puzzleid, const std::string &progress ) { State ( puzzleid ).progress = progress; }

RiC5VarsGuard::RiC5VarsGuard ( const char *puzzleid )
{
	C5State &s = State ( puzzleid );
	RiC5SetLoadVariables ( s.vars.empty () ? NULL : &s.vars );
}

RiC5VarsGuard::~RiC5VarsGuard ()
{
	RiC5SetLoadVariables ( NULL );
}


// ---- Trigger API -------------------------------------------------------------------

static Computer *FindComputer ( const char *nameorip )
{
	if ( !nameorip || !*nameorip || !game || !game->GetWorld () ) return NULL;
	Computer *comp = game->GetWorld ()->GetComputer ( (char *) nameorip );
	if ( comp ) return comp;
	VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) nameorip );
	return vl ? vl->GetComputer () : NULL;
}

static int FindPlaced ( Computer *comp, const char *puzzleid, int node )
{
	for ( int i = 0; i < comp->screens.Size (); ++i ) {
		if ( !comp->screens.ValidIndex ( i ) ) continue;
		ComputerScreen *cs = comp->screens.GetData ( i );
		if ( !cs || cs->GetOBJECTID () != OID_RI_C5_PUZZLESCREEN ) continue;
		PuzzleHackScreen *ps = (PuzzleHackScreen *) cs;
		if ( strcmp ( ps->puzzleid, puzzleid ) == 0 && ps->node == node ) return i;
	}
	return -1;
}

static int FirstFileServer ( Computer *comp )
{
	for ( int i = 0; i < comp->screens.Size (); ++i ) {
		if ( !comp->screens.ValidIndex ( i ) ) continue;
		ComputerScreen *cs = comp->screens.GetData ( i );
		if ( cs && cs->GetOBJECTID () == OID_GENERICSCREEN && ((GenericScreen *) cs)->SCREEN_TYPE == SCREEN_FILESERVERSCREEN )
			return i;
	}
	return -1;
}

int RiC5Place ( const char *computer, const char *puzzleid, int node, int gatescreen )
{
	const RiC5PuzzleDef *def = RiC5Def ( puzzleid );
	Computer *comp = FindComputer ( computer );
	if ( !def || !comp ) {
		printf ( "C5: cannot place \"%s\" on \"%s\" (%s)\n", puzzleid ? puzzleid : "", computer ? computer : "",
		         def ? "no such computer" : "no such puzzle" );
		return -1;
	}
	int existing = FindPlaced ( comp, puzzleid, node );
	if ( existing >= 0 ) return existing;

	PuzzleHackScreen *ps = new PuzzleHackScreen ();
	ps->SetMainTitle ( comp->companyname );
	char key [128];
	char title [SIZE_COMPUTERSCREEN_SUBTITLE];
	snprintf ( key, sizeof ( key ), "puzzles.%s.title", def->id.c_str () );
	snprintf ( title, sizeof ( title ), "%s", UT ( key, def->title.c_str () ) );
	ps->SetSubTitle ( title );
	ps->SetPuzzle ( puzzleid );
	ps->SetNode ( node );

	int gate = gatescreen >= 0 ? gatescreen : FirstFileServer ( comp );
	int index;
	if ( gate >= 0 && comp->screens.ValidIndex ( gate ) && comp->screens.GetData ( gate ) ) {
		// Move the gated screen aside and take its index.
		ComputerScreen *original = comp->screens.GetData ( gate );
		int aside = comp->screens.PutData ( original );
		ps->SetComputer ( comp->name );
		ps->SetGate ( gate, aside );
		ps->SetNextPage ( gate );
		comp->screens.ChangeData ( ps, gate );
		if ( original->GetOBJECTID () == OID_GENERICSCREEN ) {
			// Keep the moved screen's own title on the puzzle (players recognise the place).
			ps->SetMainTitle ( original->maintitle );
		}
		index = gate;
	}
	else {
		index = comp->AddComputerScreen ( ps );
	}
	printf ( "C5: placed \"%s\" node %d on %s (%s) at screen %d%s\n", puzzleid, node, comp->name.c_str (), comp->ip.c_str (), index,
	         ps->gateindex >= 0 ? " (gate)" : "" );
	return index;
}

bool RiC5PlaceBreach ( const char *puzzleid, const char * const *computers, int count )
{
	bool ok = count > 0;
	for ( int i = 0; i < count; ++i )
		if ( RiC5Place ( computers[i], puzzleid, i, -1 ) < 0 ) ok = false;
	return ok;
}

void RiC5SetVariable ( const char *puzzleid, const char *name, const char *value )
{
	if ( !puzzleid || !name ) return;
	State ( puzzleid ).vars[name] = value ? value : "";
}

static const C5State *Peek ( const char *id )
{
	std::map<std::string, C5State>::const_iterator it = g_states.find ( id ? id : "" );
	return it == g_states.end () ? NULL : &it->second;
}

bool RiC5IsSolved ( const char *puzzleid )        { const C5State *s = Peek ( puzzleid ); return s && s->solved; }
int  RiC5Failures ( const char *puzzleid )        { const C5State *s = Peek ( puzzleid ); return s ? s->failures : 0; }
bool RiC5FallbackOffered ( const char *puzzleid ) { const C5State *s = Peek ( puzzleid ); return s && s->fallback; }
bool RiC5AnswerCorrect ( const char *puzzleid )   { const C5State *s = Peek ( puzzleid ); return s && s->correct; }

const char *RiC5Answer ( const char *puzzleid )
{
	const C5State *s = Peek ( puzzleid );
	return s ? s->answer.c_str () : "";
}

void RiC5ResetPuzzle ( const char *puzzleid )
{
	std::map<std::string, C5State>::iterator it = g_states.find ( puzzleid ? puzzleid : "" );
	if ( it == g_states.end () ) return;
	RiC5Kv vars = it->second.vars;
	it->second = C5State ();
	it->second.vars = vars;
}

void RiC5AddListener ( RiC5Listener fn )
{
	if ( fn ) Listeners ().push_back ( fn );
}

static void Notify ( const char *id, int event, const char *answer )
{
	for ( size_t i = 0; i < Listeners ().size (); ++i ) Listeners ()[i] ( id, event, answer ? answer : "" );
}


// ---- Failures, hints, solving ---------------------------------------------------------

static void SendHint ( const RiC5PuzzleDef &def )
{
	char key [128];
	snprintf ( key, sizeof ( key ), "puzzles.%s.hint", def.id.c_str () );
	std::string body = UT ( key, def.hint.c_str () );
	if ( body.empty () ) return;
	snprintf ( key, sizeof ( key ), "puzzles.%s.title", def.id.c_str () );
	char subject [128];
	UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c5.hint_subject", "A hint: {1}" ), UT ( key, def.title.c_str () ) );

	Message *msg = new Message ();
	msg->SetTo ( (char *) "PLAYER" );
	msg->SetFrom ( (char *) ( def.contact.empty () ? "internal@Uplink.net" : def.contact.c_str () ) );
	msg->SetSubject ( subject );
	msg->SetBody ( (char *) body.c_str () );
	msg->Send ();
}

void RiC5RecordFailure ( const char *puzzleid, Computer *comp )
{
	const RiC5PuzzleDef *def = RiC5Def ( puzzleid );
	C5State &s = State ( puzzleid );
	++s.failures;
	RiStatAdd ( "c5.failures", 1 );
	if ( def && def->lockoutseconds > 0 ) RiSecurityV2TracePenalty ( comp, def->lockoutseconds );
	Notify ( puzzleid, RI_C5_EVENT_FAILED, NULL );

	if ( def && !s.hinted && def->hintafter > 0 && s.failures >= def->hintafter ) {
		s.hinted = 1;
		RiStatAdd ( "c5.hints", 1 );
		SendHint ( *def );
	}
	if ( def && !s.fallback && def->fallback != "none" && def->fallbackafter > 0 && s.failures >= def->fallbackafter ) {
		s.fallback = 1;
		RiStatAdd ( "c5.fallbacks", 1 );
		Notify ( puzzleid, RI_C5_EVENT_FALLBACK, NULL );
	}
}

void RiC5RecordSolved ( const char *puzzleid, const char *answer, bool correct, bool perfect )
{
	C5State &s = State ( puzzleid );
	if ( s.solved ) return;
	s.solved = 1;
	s.answer = answer ? answer : "";
	s.correct = correct ? 1 : 0;
	RiStatAdd ( "c5.solved", 1 );
	if ( perfect ) RiStatAdd ( "c5.breach_perfect", 1 );

	// "No hints needed": each kind solved at least once without a hint mail.
	const RiC5PuzzleDef *def = RiC5Def ( puzzleid );
	if ( def && !s.hinted ) {
		RiStatMax ( ( "c5.nohint." + def->kind ).c_str (), 1 );
		const char *kinds [] = { "fsmaze", "memdump", "breach", "switchboard", "forensics" };
		long long n = 0;
		for ( int i = 0; i < 5; ++i ) n += RiStatGet ( ( std::string ( "c5.nohint." ) + kinds[i] ).c_str () ) > 0 ? 1 : 0;
		RiStatMax ( "c5.nohint_kinds", n );
	}
	printf ( "C5: puzzle \"%s\" solved%s%s\n", puzzleid, s.answer.empty () ? "" : ", answer ", s.answer.c_str () );
	Notify ( puzzleid, RI_C5_EVENT_SOLVED, s.answer.c_str () );
}

int RiC5Now ()
{
	Date &d = game->GetWorld ()->date;
	long t = ( ( ( (long) ( d.GetYear () - 2000 ) * 12 + d.GetMonth () ) * 31 + d.GetDay () ) * 24 + d.GetHour () );
	t = ( t * 60 + d.GetMinute () ) * 60 + d.GetSecond ();
	return (int) t;
}

bool RiC5CopyToGateway ( const char *title, int size )
{
	DataBank *db = &game->GetWorld ()->GetPlayer ()->gateway.databank;
	Data *data = new Data ();
	data->SetTitle ( (char *) title );
	data->SetDetails ( DATATYPE_DATA, size < 1 ? 1 : size, 0, 0 );
	if ( db->FindValidPlacement ( data ) == -1 ) {
		delete data;
		return false;
	}
	db->PutData ( data );
	return true;
}


// ---- Classic missions ----------------------------------------------------------------

struct ClassicRule
{
	const char *puzzle;
	const char *company;
	int mission;
};

static const ClassicRule kClassic [] = {
	{ "classic_arc_maze",    "ARC",                        SPECIALMISSION_ARCINFILTRATION },
	{ "classic_darwin_dump", "Darwin Research Associates", SPECIALMISSION_DARWIN },
};

static bool PlayerHasSpecialMission ( int mission )
{
	const char *desc = PlotGenerator::SpecialMissionDescription ( mission );
	if ( !desc ) return false;
	LList <Mission *> &missions = game->GetWorld ()->GetPlayer ()->missions;
	for ( int i = 0; i < missions.Size (); ++i ) {
		Mission *m = missions.GetData ( i );
		if ( m && strcmp ( m->description, desc ) == 0 ) return true;
	}
	return false;
}

// Puts the gated screens back on 'comp': behind every solved puzzle, or behind 'only' whatever its state.
static bool Ungate ( Computer *comp, const char *only )
{
	bool any = false;
	if ( !comp ) return false;
	for ( int i = 0; i < comp->screens.Size (); ++i ) {
		if ( !comp->screens.ValidIndex ( i ) ) continue;
		ComputerScreen *cs = comp->screens.GetData ( i );
		if ( !cs || cs->GetOBJECTID () != OID_RI_C5_PUZZLESCREEN ) continue;
		PuzzleHackScreen *ps = (PuzzleHackScreen *) cs;
		if ( ps->gateindex != i || ps->asideindex < 0 ) continue;
		if ( only ? strcmp ( ps->puzzleid, only ) != 0 : !RiC5IsSolved ( ps->puzzleid ) ) continue;
		if ( !comp->screens.ValidIndex ( ps->asideindex ) ) continue;
		ComputerScreen *original = comp->screens.GetData ( ps->asideindex );
		int gate = ps->gateindex, aside = ps->asideindex;
		comp->screens.ChangeData ( original, gate );
		comp->screens.ChangeData ( ps, aside );
		ps->SetGate ( -1, -1 );
		ps->SetNextPage ( gate );        // a bookmark to the old puzzle index now just passes through
		printf ( "C5: \"%s\" %s, screen %d of %s restored\n", ps->puzzleid, only ? "taken away" : "solved", gate, comp->name.c_str () );
		any = true;
	}
	return any;
}

void RiC5UngateSolved ( Computer *comp )
{
	Ungate ( comp, NULL );
}

bool RiC5Unplace ( const char *computer, const char *puzzleid )
{
	if ( !puzzleid || RiC5IsSolved ( puzzleid ) ) return false;
	return Ungate ( FindComputer ( computer ), puzzleid );
}

void RiC5OnPlayerConnect ( Computer *comp )
{
	RiC5UngateSolved ( comp );
	if ( !comp || !g_classic ) return;
	for ( size_t i = 0; i < sizeof ( kClassic ) / sizeof ( kClassic[0] ); ++i ) {
		const ClassicRule &r = kClassic[i];
		if ( RiC5IsSolved ( r.puzzle ) ) continue;
		if ( strcmp ( comp->name, NameGenerator::GenerateLANName ( (char *) r.company ) ) != 0 ) continue;
		if ( !PlayerHasSpecialMission ( r.mission ) ) continue;
		RiC5Place ( comp->name, r.puzzle, 0, -1 );
	}
}
