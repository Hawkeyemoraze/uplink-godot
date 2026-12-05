/*

  ReImagined: C5 puzzle kind "memdump" (Memory Dump Search). Rules: RiC5Dump.

  A hex/ASCII view of a crashed process with Search (text, or hex: 4B 45 59),
  Go to (an offset such as 0x0C80) and a key box. The player follows the
  pointer chain from the header to the live key slot; several slots look
  alike. A wrong key is a failed attempt (trace penalty).

  */

#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>
#include <GL/glu.h>

#include <stdio.h>
#include <string.h>
#include <ctype.h>
#include <stdlib.h>

#include <string>
#include <vector>

#include "eclipse.h"
#include "gucci.h"
#include "soundgarden.h"
#include "redshirt.h"

#include "app/app.h"
#include "app/globals.h"
#include "app/opengl_interface.h"

#include "reimagined/localization/localization.h"
#include "reimagined/puzzles/c5game.h"
#include "reimagined/puzzles/c5logic.h"
#include "reimagined/puzzles/c5screen_interface.h"

#include "mmgr.h"

#define VIEW_ROWS   15
#define ROW_H       13
#define PER_ROW     16

class MemDumpKind : public RiC5Kind
{
public:
	MemDumpKind () : host ( NULL ), def ( NULL ), top ( 0 ), hit ( -1 ), hitlen ( 0 ), lastsearch ( 0 ), solved ( false ), marklevel ( -1 ) {}

	bool Init ( const RiC5PuzzleDef &d, unsigned int seed, int, const std::string &progress, std::string &error )
	{
		def = &d;
		RiRng rng ( seed );
		if ( !dump.Build ( *d.layout, rng, error ) ) return false;
		RiC5Kv kv = RiC5KvRead ( progress );
		top = atoi ( kv["top"].c_str () );
		ClampTop ();
		solved = kv["solved"] == "1";
		return true;
	}

	static MemDumpKind *Current ()
	{
		PuzzleHackScreenInterface *si = PuzzleHackScreenInterface::Current ();
		if ( !si || !si->GetDef () || si->GetDef ()->kind != "memdump" || !si->IsPlaying () ) return NULL;
		return (MemDumpKind *) si->GetKind ();
	}

	int Rows () const { return ( dump.Size () + PER_ROW - 1 ) / PER_ROW; }

	void ClampTop ()
	{
		if ( top > Rows () - VIEW_ROWS ) top = Rows () - VIEW_ROWS;
		if ( top < 0 ) top = 0;
	}

	void CreateWidgets ( RiC5Host *newhost, int x, int y, int w, int h )
	{
		host = newhost;
		EclRegisterButton ( x, y, w - 20, VIEW_ROWS * ROW_H + 4, (char *) "", (char *) "", (char *) "ri_c5_md_view" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_md_view", ViewDraw, NULL, NULL, NULL );
		RiC5Ui::Command ( "ri_c5_md_up",   x + w - 15, y, 15, "^", UT ( "reimagined.c5.scroll_up", "Scroll up" ), ScrollClick );
		RiC5Ui::Command ( "ri_c5_md_down", x + w - 15, y + VIEW_ROWS * ROW_H - 11, 15, "v", UT ( "reimagined.c5.scroll_down", "Scroll down" ), ScrollClick );

		int cy = y + VIEW_ROWS * ROW_H + 10;
		EclRegisterButton ( x, cy, 50, 15, UT ( "reimagined.c5.memdump_search", "Search" ), (char *) "", (char *) "ri_c5_md_l1" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_md_l1", textbutton_draw, NULL, NULL, NULL );
		RiC5Ui::EditBox ( "ri_c5_md_search", x + 52, cy, 140, UT ( "reimagined.c5.memdump_search_tip", "Text to find, or hex: 4B 45 59. Press Return to find the next match" ) );
		RiC5Ui::Command ( "ri_c5_md_find", x + 196, cy, 40, UT ( "reimagined.c5.memdump_find", "Find" ), UT ( "reimagined.c5.memdump_find_tip", "Find the next match" ), FindClick );
		EclRegisterButton ( x + 246, cy, 45, 15, UT ( "reimagined.c5.memdump_goto", "Go to" ), (char *) "", (char *) "ri_c5_md_l2" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_md_l2", textbutton_draw, NULL, NULL, NULL );
		RiC5Ui::EditBox ( "ri_c5_md_goto", x + 293, cy, 80, UT ( "reimagined.c5.memdump_goto_tip", "An offset such as 0x0C80" ) );
		RiC5Ui::Command ( "ri_c5_md_go", x + 377, cy, 40, UT ( "reimagined.c5.memdump_go", "Go" ), UT ( "reimagined.c5.memdump_go_tip", "Jump to the offset" ), GoClick );

		cy += 22;
		EclRegisterButton ( x, cy, 50, 15, UT ( "reimagined.c5.memdump_key", "Key" ), (char *) "", (char *) "ri_c5_md_l3" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_md_l3", textbutton_draw, NULL, NULL, NULL );
		RiC5Ui::EditBox ( "ri_c5_md_key", x + 52, cy, 240, UT ( "reimagined.c5.memdump_key_tip", "Type the live key here" ) );
		RiC5Ui::Command ( "ri_c5_md_submit", x + 296, cy, 80, UT ( "reimagined.c5.memdump_submit", "Submit key" ), UT ( "reimagined.c5.memdump_submit_tip", "Try this key on the file server" ), SubmitClick );
	}

	void RemoveWidgets ()
	{
		const char *names [] = { "ri_c5_md_view", "ri_c5_md_up", "ri_c5_md_down", "ri_c5_md_l1", "ri_c5_md_search", "ri_c5_md_find",
		                         "ri_c5_md_l2", "ri_c5_md_goto", "ri_c5_md_go", "ri_c5_md_l3", "ri_c5_md_key", "ri_c5_md_submit" };
		for ( size_t i = 0; i < sizeof ( names ) / sizeof ( names[0] ); ++i ) EclRemoveButton ( (char *) names[i] );
	}

	bool Solved () const { return solved; }

	void StatusLine ( char *buf, size_t size ) const
	{
		char at [16];
		snprintf ( at, sizeof ( at ), "0x%04X", top * PER_ROW );
		UtFormat ( buf, size, UT ( "reimagined.c5.memdump_status", "CORE DUMP {1} BYTES   VIEW AT {2}" ), UtArg ( dump.Size () ), at );
	}

	std::string SaveProgress () const
	{
		RiC5Kv kv;
		char t [16];
		snprintf ( t, sizeof ( t ), "%d", top );
		kv["top"] = t;
		kv["solved"] = solved ? "1" : "0";
		return RiC5KvWrite ( kv );
	}

	void AutoSolve ()
	{
		Jump ( dump.Chain ().back () );
		TryKey ( dump.Key () );
	}

	// ---- actions ----

	void Jump ( int offset )
	{
		top = offset / PER_ROW - 2;
		ClampTop ();
		EclDirtyButton ( (char *) "ri_c5_md_view" );
		host->Changed ();
	}

	void Find ()
	{
		std::string q = RiC5Ui::Caption ( "ri_c5_md_search" );
		int at = dump.Search ( q, hit >= 0 ? hit + 1 : lastsearch );
		if ( at < 0 ) {
			host->Flash ( UT ( "reimagined.c5.memdump_notfound", "Not found" ), false );
			return;
		}
		hit = at;
		hitlen = q.compare ( 0, 4, "hex:" ) == 0 || ( !q.empty () && q[0] == '$' ) ? 0 : (int) q.size ();
		if ( hitlen == 0 ) {                       // hex: count the bytes
			std::string body = q.compare ( 0, 4, "hex:" ) == 0 ? q.substr ( 4 ) : q.substr ( 1 );
			int digits = 0;
			for ( size_t i = 0; i < body.size (); ++i ) if ( isxdigit ( (unsigned char) body[i] ) ) ++digits;
			hitlen = digits / 2;
		}
		lastsearch = at;
		char msg [96];
		char off [16];
		snprintf ( off, sizeof ( off ), "0x%04X", at );
		UtFormat ( msg, sizeof ( msg ), UT ( "reimagined.c5.memdump_found", "Found at {1}" ), off );
		host->Flash ( msg, true );
		Jump ( at );
	}

	void Go ()
	{
		int off = -1;
		if ( !RiC5Dump::ParseOffset ( RiC5Ui::Caption ( "ri_c5_md_goto" ), off ) || off >= dump.Size () ) {
			host->Flash ( UT ( "reimagined.c5.memdump_badoffset", "Not an offset inside this dump" ), false );
			return;
		}
		hit = off;
		hitlen = 1;
		Jump ( off );
	}

	void TryKey ( const std::string &key )
	{
		if ( key.empty () ) return;
		if ( dump.CheckKey ( key ) ) {
			solved = true;
			host->CheckSolved ();
			return;
		}
		RiC5Ui::SetCaption ( "ri_c5_md_key", "" );
		host->Failure ( UT ( "reimagined.c5.memdump_wrongkey", "Key rejected: the attempt was logged" ) );
	}

	bool ReturnKey ()
	{
		const char *focus = EclGetHighlightedButton ();
		if ( !focus ) return false;
		if ( strcmp ( focus, "ri_c5_md_search" ) == 0 ) { Find (); return true; }
		if ( strcmp ( focus, "ri_c5_md_goto" ) == 0 )   { Go (); return true; }
		if ( strcmp ( focus, "ri_c5_md_key" ) == 0 )    { TryKey ( RiC5Ui::Caption ( "ri_c5_md_key" ) ); return true; }
		return false;
	}

	// ---- callbacks ----

	// Marks from a running Dump_Analyser: 1 = inside a printable run of 4+, 2 = inside a "0xNNNN".
	void BuildMarks ( int level )
	{
		if ( level == marklevel ) return;
		marklevel = level;
		marks.assign ( dump.Size (), 0 );
		if ( level <= 0 ) return;
		int run = 0;
		for ( int i = 0; i <= dump.Size (); ++i ) {
			if ( i < dump.Size () && dump.IsPrintable ( i ) ) { ++run; continue; }
			if ( run >= 4 ) for ( int k = i - run; k < i; ++k ) marks[k] = 1;
			run = 0;
		}
		if ( level >= 2 ) {
			std::vector<int> spots = dump.PointerSpots ();
			for ( size_t s = 0; s < spots.size (); ++s )
				for ( int k = spots[s]; k < spots[s] + 6 && k < dump.Size (); ++k ) marks[k] = 2;
		}
	}

	static void ViewDraw ( Button *button, bool highlighted, bool clicked )
	{
		MemDumpKind *k = Current ();
		RiC5Ui::Panel ( button, highlighted, clicked );
		if ( !k ) return;
		PuzzleHackScreenInterface *si = PuzzleHackScreenInterface::Current ();
		k->BuildMarks ( RiC5DumpAnalyserLevel ( si ? si->GetComputerScreen () : NULL ) );
		const std::vector<unsigned char> &bytes = k->dump.Bytes ();
		int x = button->x + 4;
		for ( int r = 0; r < VIEW_ROWS; ++r ) {
			int row = k->top + r;
			int base = row * PER_ROW;
			if ( base >= (int) bytes.size () ) break;
			int y = button->y + 13 + r * ROW_H;
			char text [16];
			snprintf ( text, sizeof ( text ), "%04X", base );
			RiC5Ui::TextLine ( x, y, text, 0.4f, 0.45f, 0.7f );
			for ( int c = 0; c < PER_ROW && base + c < (int) bytes.size (); ++c ) {
				int at = base + c;
				unsigned char v = bytes[at];
				bool inhit = k->hit >= 0 && at >= k->hit && at < k->hit + ( k->hitlen > 0 ? k->hitlen : 1 );
				int mark = at < (int) k->marks.size () ? k->marks[at] : 0;
				int hx = x + 36 + c * 15, ax = x + 282 + c * 7;
				if ( inhit ) {
					RiC5Ui::Box ( hx - 1, y - 10, 14, 12, 0.45f, 0.4f, 0.05f, 1.0f );
					RiC5Ui::Box ( ax - 1, y - 10, 7, 12, 0.45f, 0.4f, 0.05f, 1.0f );
				}
				else if ( mark == 2 ) {
					RiC5Ui::Frame ( hx - 1, y - 10, 14, 12, 0.9f, 0.5f, 0.9f );
					RiC5Ui::Frame ( ax - 1, y - 10, 7, 12, 0.9f, 0.5f, 0.9f );
				}
				// Without the analyser every byte looks alike; marked strings stand out.
				float hr = 0.5f, hg = 0.55f, hb = 0.75f;
				float ar = 0.55f, ag = 0.6f, ab = 0.8f;
				if ( v == 0 )        { hr = 0.3f; hg = 0.3f; hb = 0.45f; }
				if ( mark == 1 )     { hr = 0.5f; hg = 1.0f; hb = 0.5f; ar = 0.7f; ag = 1.0f; ab = 0.7f; }
				else if ( mark == 2 ){ hr = 1.0f; hg = 0.7f; hb = 1.0f; ar = 1.0f; ag = 0.75f; ab = 1.0f; }
				snprintf ( text, sizeof ( text ), "%02X", v );
				RiC5Ui::TextLine ( hx, y, text, hr, hg, hb );
				text[0] = k->dump.IsPrintable ( at ) ? (char) v : '.';
				text[1] = '\0';
				RiC5Ui::TextLine ( ax, y, text, ar, ag, ab );
			}
		}
	}

	static void ScrollClick ( Button *button )
	{
		MemDumpKind *k = Current ();
		if ( !k ) return;
		k->top += strcmp ( button->name, "ri_c5_md_up" ) == 0 ? -( VIEW_ROWS - 1 ) : VIEW_ROWS - 1;
		k->ClampTop ();
		EclDirtyButton ( (char *) "ri_c5_md_view" );
		k->host->Changed ();
	}

	static void FindClick ( Button * )   { MemDumpKind *k = Current (); if ( k ) k->Find (); }
	static void GoClick ( Button * )     { MemDumpKind *k = Current (); if ( k ) k->Go (); }
	static void SubmitClick ( Button * ) { MemDumpKind *k = Current (); if ( k ) k->TryKey ( RiC5Ui::Caption ( "ri_c5_md_key" ) ); }

private:
	RiC5Host *host;
	const RiC5PuzzleDef *def;
	RiC5Dump dump;
	int top, hit, hitlen, lastsearch;
	bool solved;
	int marklevel;
	std::vector<unsigned char> marks;
};

RI_REGISTER_C5_KIND ( "memdump", MemDumpKind );
