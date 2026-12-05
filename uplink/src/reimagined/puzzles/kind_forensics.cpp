/*

  ReImagined: C5 puzzle kind "forensics" (Log Forensics). Rules: RiC5Forensics.

  Log lines from several systems, each in its own time zone, shown shuffled.
  Select a line and move it with Up / Down (no dragging needed), tag the line
  that cannot be true, then name a suspect. A wrong timeline is a failed
  attempt; a right timeline accepts whichever name is submitted (the story
  decides what naming each person does).

  */

#include "stdafx.h"

#ifdef WIN32
#include <windows.h>
#endif

#include <GL/gl.h>
#include <GL/glu.h>

#include <stdio.h>
#include <string.h>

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

#define ROW_H       13
#define MAX_ROWS    14

class ForensicsKind : public RiC5Kind
{
public:
	ForensicsKind () : host ( NULL ), def ( NULL ), selected ( -1 ) {}

	bool Init ( const RiC5PuzzleDef &d, unsigned int seed, int, const std::string &progress, std::string &error )
	{
		def = &d;
		RiRng rng ( seed );
		if ( !f.Load ( *d.layout, rng, error ) ) return false;
		if ( !progress.empty () ) f.LoadProgress ( progress );
		return true;
	}

	static ForensicsKind *Current ()
	{
		PuzzleHackScreenInterface *si = PuzzleHackScreenInterface::Current ();
		if ( !si || !si->GetDef () || si->GetDef ()->kind != "forensics" || !si->IsPlaying () ) return NULL;
		return (ForensicsKind *) si->GetKind ();
	}

	int Rows () const { return f.EventCount () < MAX_ROWS ? f.EventCount () : MAX_ROWS; }

	void CreateWidgets ( RiC5Host *newhost, int x, int y, int w, int h )
	{
		host = newhost;
		for ( int i = 0; i < Rows (); ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fo_row %d", i );
			EclRegisterButton ( x, y + i * ROW_H, w, ROW_H - 1, (char *) "", UT ( "reimagined.c5.forensics_row_tip", "Select this line" ), name );
			EclRegisterButtonCallbacks ( name, RowDraw, RowClick, button_click, button_highlight );
		}
		int by = y + Rows () * ROW_H + 6;
		RiC5Ui::Command ( "ri_c5_fo_up",   x,       by, 60, UT ( "reimagined.c5.forensics_up", "Up" ),   UT ( "reimagined.c5.forensics_up_tip", "Move the selected line earlier" ), MoveClick );
		RiC5Ui::Command ( "ri_c5_fo_down", x + 65,  by, 60, UT ( "reimagined.c5.forensics_down", "Down" ), UT ( "reimagined.c5.forensics_down_tip", "Move the selected line later" ), MoveClick );
		RiC5Ui::Command ( "ri_c5_fo_tag",  x + 130, by, 120, UT ( "reimagined.c5.forensics_tag", "Tag as forged" ), UT ( "reimagined.c5.forensics_tag_tip", "Mark the selected line as the one that cannot be true" ), TagClick );

		by += 22;
		EclRegisterButton ( x, by, 90, 15, UT ( "reimagined.c5.forensics_suspect", "Name suspect:" ), (char *) "", (char *) "ri_c5_fo_label" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_fo_label", textbutton_draw, NULL, NULL, NULL );
		int n = (int) f.Suspects ().size ();
		int bw = n > 0 ? ( w - 95 ) / n - 5 : 0;
		for ( int i = 0; i < n && i < 4; ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fo_suspect %d", i );
			RiC5Ui::Command ( name, x + 95 + i * ( bw + 5 ), by, bw, f.Suspects ()[i].c_str (),
			                  UT ( "reimagined.c5.forensics_submit", "Submit the timeline and name this person" ), SuspectClick );
		}
	}

	void RemoveWidgets ()
	{
		for ( int i = 0; i < MAX_ROWS; ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fo_row %d", i );
			EclRemoveButton ( name );
		}
		for ( int i = 0; i < 4; ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fo_suspect %d", i );
			EclRemoveButton ( name );
		}
		const char *names [] = { "ri_c5_fo_up", "ri_c5_fo_down", "ri_c5_fo_tag", "ri_c5_fo_label" };
		for ( size_t i = 0; i < sizeof ( names ) / sizeof ( names[0] ); ++i ) EclRemoveButton ( (char *) names[i] );
	}

	void DirtyAll ()
	{
		for ( int i = 0; i < Rows (); ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fo_row %d", i );
			EclDirtyButton ( name );
		}
	}

	bool Solved () const { return f.Solved (); }
	std::string Answer () const { return f.Named (); }
	bool AnswerCorrect () const { return f.NamedCorrectly (); }

	void StatusLine ( char *buf, size_t size ) const
	{
		UtFormat ( buf, size, UT ( "reimagined.c5.forensics_status", "LOG LINES {1}   TAGGED AS FORGED: {2}" ),
		           UtArg ( f.EventCount () ),
		           f.Tagged () >= 0 ? UT ( "reimagined.c5.forensics_yes", "1 line" ) : UT ( "reimagined.c5.forensics_none", "none" ) );
	}

	std::string SaveProgress () const { return f.SaveProgress (); }

	void AutoSolve ()
	{
		f.SolveTimeline ();
		f.Submit ( f.Answer () );
		DirtyAll ();
	}

	// ---- callbacks ----

	static void RowDraw ( Button *button, bool highlighted, bool clicked )
	{
		ForensicsKind *k = Current ();
		if ( !k ) return;
		int row = 0;
		sscanf ( button->name, "ri_c5_fo_row %d", &row );
		clear_draw ( button->x, button->y, button->width, button->height );
		if ( row >= (int) k->f.Order ().size () ) return;
		int e = k->f.Order ()[row];
		const RiC5LogEvent &ev = k->f.EventAt ( e );
		bool sel = row == k->selected;
		bool tagged = e == k->f.Tagged ();
		if ( sel ) RiC5Ui::Box ( button->x, button->y, button->width, button->height, 0.15f, 0.25f, 0.55f, 1.0f );
		else if ( highlighted ) RiC5Ui::Box ( button->x, button->y, button->width, button->height, 0.06f, 0.1f, 0.3f, 1.0f );

		char when [32];
		snprintf ( when, sizeof ( when ), "%s UTC%+d", ev.time.c_str (), ev.zone );
		float r = tagged ? 1.0f : 0.8f, g = tagged ? 0.55f : 0.85f, b = tagged ? 0.2f : 1.0f;
		RiC5Ui::TextLine ( button->x + 3, button->y + 10, when, 0.9f, 0.85f, 0.5f );

		char key [128];
		snprintf ( key, sizeof ( key ), "puzzles.%s.event.%d", k->def->id.c_str (), e );
		std::string text = ev.system + ": " + UT ( key, ev.text.c_str () );
		if ( tagged ) text = std::string ( UT ( "reimagined.c5.forensics_forged", "[FORGED] " ) ) + text;
		// Trim to the row width.
		int room = button->width - 80;
		while ( text.size () > 4 && GciTextWidth ( (char *) text.c_str (), HELVETICA_10 ) > room ) text.erase ( text.size () - 4 ), text += "...";
		RiC5Ui::TextLine ( button->x + 76, button->y + 10, text.c_str (), r, g, b );
	}

	static void RowClick ( Button *button )
	{
		ForensicsKind *k = Current ();
		if ( !k ) return;
		int row = 0;
		sscanf ( button->name, "ri_c5_fo_row %d", &row );
		k->selected = row;
		k->DirtyAll ();
	}

	static void MoveClick ( Button *button )
	{
		ForensicsKind *k = Current ();
		if ( !k || k->selected < 0 ) return;
		if ( strcmp ( button->name, "ri_c5_fo_up" ) == 0 ) {
			if ( k->selected == 0 ) return;
			k->f.MoveUp ( k->selected-- );
		}
		else {
			if ( k->selected + 1 >= k->f.EventCount () ) return;
			k->f.MoveDown ( k->selected++ );
		}
		k->DirtyAll ();
		k->host->Changed ();
	}

	static void TagClick ( Button * )
	{
		ForensicsKind *k = Current ();
		if ( !k || k->selected < 0 || k->selected >= k->f.EventCount () ) return;
		k->f.Tag ( k->f.Order ()[k->selected] );
		k->DirtyAll ();
		k->host->Changed ();
	}

	static void SuspectClick ( Button *button )
	{
		ForensicsKind *k = Current ();
		if ( !k ) return;
		int i = 0;
		sscanf ( button->name, "ri_c5_fo_suspect %d", &i );
		if ( i < 0 || i >= (int) k->f.Suspects ().size () ) return;
		switch ( k->f.Submit ( k->f.Suspects ()[i] ) ) {
			case RiC5Forensics::CORRECT:     k->host->CheckSolved (); break;
			case RiC5Forensics::WRONGORDER:  k->host->Failure ( UT ( "reimagined.c5.forensics_order", "The timeline does not hold up: lines are out of order" ) ); break;
			case RiC5Forensics::WRONGFORGED: k->host->Failure ( UT ( "reimagined.c5.forensics_wrongtag", "Tag the one line that cannot be true first" ) ); break;
			default: break;
		}
	}

private:
	RiC5Host *host;
	const RiC5PuzzleDef *def;
	RiC5Forensics f;
	int selected;
};

RI_REGISTER_C5_KIND ( "forensics", ForensicsKind );
