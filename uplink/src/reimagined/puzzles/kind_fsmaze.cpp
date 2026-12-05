/*

  ReImagined: C5 puzzle kind "fsmaze" (Filesystem Maze). Rules: RiC5Maze.

  A directory listing with Open / Back / Read / Take. Locked directories need
  a key file read elsewhere; symlinks hop across the tree but are logged (a
  trace step); decoy directories log the visit too. Running out of moves is a
  failed attempt: back to the root with the keys kept. Taking the goal file
  copies it to the gateway (unless the layout says "copy_goal": false).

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
#include "reimagined/difficulty/difficulty.h"
#include "reimagined/puzzles/c5game.h"
#include "reimagined/puzzles/c5logic.h"
#include "reimagined/puzzles/c5screen_interface.h"

#include "mmgr.h"

#define ROWS        9
#define ROW_H       14

class FsMazeKind : public RiC5Kind
{
public:
	FsMazeKind () : host ( NULL ), def ( NULL ), selected ( -1 ), scroll ( 0 ) {}

	bool Init ( const RiC5PuzzleDef &d, unsigned int seed, int, const std::string &progress, std::string &error )
	{
		def = &d;
		RiRng rng ( seed );
		if ( !maze.Load ( *d.layout, rng, error ) ) return false;
		{	// C6: the move budget follows the difficulty, but never drops below the shortest solution
			int need = (int) maze.Solve ().size (), budget = RiDiffI ( "c5_budget", maze.Budget () );
			maze.SetBudget ( budget < need ? need : budget );
		}
		if ( !progress.empty () ) maze.LoadProgress ( progress );
		return true;
	}

	static FsMazeKind *Current ()
	{
		PuzzleHackScreenInterface *si = PuzzleHackScreenInterface::Current ();
		if ( !si || !si->GetDef () || si->GetDef ()->kind != "fsmaze" || !si->IsPlaying () ) return NULL;
		return (FsMazeKind *) si->GetKind ();
	}

	void CreateWidgets ( RiC5Host *newhost, int x, int y, int w, int h )
	{
		host = newhost;
		EclRegisterButton ( x, y, w, 15, (char *) "", (char *) "", (char *) "ri_c5_fs_path" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_fs_path", PathDraw, NULL, NULL, NULL );
		for ( int i = 0; i < ROWS; ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fs_row %d", i );
			EclRegisterButton ( x, y + 18 + i * ROW_H, w - 20, ROW_H - 1, (char *) "",
			                    UT ( "reimagined.c5.fsmaze_row_tip", "Select this entry (click again to open or read it)" ), name );
			EclRegisterButtonCallbacks ( name, RowDraw, RowClick, button_click, button_highlight );
		}
		RiC5Ui::Command ( "ri_c5_fs_up", x + w - 15, y + 18, 15, "^", UT ( "reimagined.c5.scroll_up", "Scroll up" ), ScrollClick );
		RiC5Ui::Command ( "ri_c5_fs_down", x + w - 15, y + 18 + ( ROWS - 1 ) * ROW_H, 15, "v", UT ( "reimagined.c5.scroll_down", "Scroll down" ), ScrollClick );

		EclRegisterButton ( x, y + 22 + ROWS * ROW_H, w, 58, (char *) "", (char *) "", (char *) "ri_c5_fs_out" );
		EclRegisterButtonCallbacks ( (char *) "ri_c5_fs_out", OutputDraw, NULL, NULL, NULL );

		int by = y + h - 18;
		RiC5Ui::Command ( "ri_c5_fs_open", x,       by, 80, UT ( "reimagined.c5.fsmaze_open", "Open" ), UT ( "reimagined.c5.fsmaze_open_tip", "Enter the selected directory or follow the link" ), OpenClick );
		RiC5Ui::Command ( "ri_c5_fs_back", x + 90,  by, 80, UT ( "reimagined.c5.fsmaze_back", "Back" ), UT ( "reimagined.c5.fsmaze_back_tip", "Go up one directory" ), BackClick );
		RiC5Ui::Command ( "ri_c5_fs_read", x + 180, by, 80, UT ( "reimagined.c5.fsmaze_read", "Read" ), UT ( "reimagined.c5.fsmaze_read_tip", "Show the selected file" ), ReadClick );
		RiC5Ui::Command ( "ri_c5_fs_take", x + 270, by, 80, UT ( "reimagined.c5.fsmaze_take", "Take" ), UT ( "reimagined.c5.fsmaze_take_tip", "Copy the selected file" ), TakeClick );
	}

	void RemoveWidgets ()
	{
		EclRemoveButton ( (char *) "ri_c5_fs_path" );
		for ( int i = 0; i < ROWS; ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fs_row %d", i );
			EclRemoveButton ( name );
		}
		EclRemoveButton ( (char *) "ri_c5_fs_up" );
		EclRemoveButton ( (char *) "ri_c5_fs_down" );
		EclRemoveButton ( (char *) "ri_c5_fs_out" );
		EclRemoveButton ( (char *) "ri_c5_fs_open" );
		EclRemoveButton ( (char *) "ri_c5_fs_back" );
		EclRemoveButton ( (char *) "ri_c5_fs_read" );
		EclRemoveButton ( (char *) "ri_c5_fs_take" );
	}

	void DirtyAll ()
	{
		EclDirtyButton ( (char *) "ri_c5_fs_path" );
		EclDirtyButton ( (char *) "ri_c5_fs_out" );
		for ( int i = 0; i < ROWS; ++i ) {
			char name [32];
			snprintf ( name, sizeof ( name ), "ri_c5_fs_row %d", i );
			EclDirtyButton ( name );
		}
	}

	bool Solved () const { return maze.Solved (); }

	void StatusLine ( char *buf, size_t size ) const
	{
		UtFormat ( buf, size, UT ( "reimagined.c5.fsmaze_status", "MOVES {1} / {2}   KEY FILES {3}" ),
		           UtArg ( maze.Moves () ), UtArg ( maze.Budget () ), UtArg ( (int) maze.Tokens ().size () ) );
	}

	std::string SaveProgress () const { return maze.SaveProgress (); }

	void AutoSolve ()
	{
		maze.ResetAfterLockout ();
		maze.SetBudget ( 1000 );
		std::vector<std::string> sol = maze.Solve ();
		for ( size_t i = 0; i < sol.size (); ++i ) {
			if ( sol[i].compare ( 0, 5, "take:" ) == 0 ) { Take ( sol[i].substr ( 5 ) ); return; }
			maze.Apply ( sol[i] );
		}
	}

	// ---- actions ----

	void Moved ()
	{
		selected = -1;
		scroll = 0;
		DirtyAll ();
		host->Changed ();
	}

	void Lockout ()
	{
		maze.ResetAfterLockout ();
		output = UT ( "reimagined.c5.fsmaze_lockout", "Session terminated: too many moves. Reconnected at the root; key files kept." );
		Moved ();
		host->Failure ( UT ( "reimagined.c5.fsmaze_budget", "Move budget exceeded: the session was reset" ) );
	}

	void Open ( const std::string &path )
	{
		switch ( maze.Open ( path ) ) {
			case RiC5Maze::OK:       Moved (); break;
			case RiC5Maze::DECOY:
				output = UT ( "reimagined.c5.fsmaze_decoy_text", "This directory is an audit trap. Your visit was logged." );
				Moved ();
				host->TraceStep ( def->lockoutseconds / 2 + 1, UT ( "reimagined.c5.fsmaze_decoy", "Audit trap: your visit was logged" ) );
				break;
			case RiC5Maze::LINKED:
				Moved ();
				host->TraceStep ( def->lockoutseconds / 4 + 1, UT ( "reimagined.c5.fsmaze_link", "Symlink followed: the hop was logged" ) );
				break;
			case RiC5Maze::LOCKED:
				host->Flash ( UT ( "reimagined.c5.fsmaze_locked", "Locked: you need the right key file" ), false );
				break;
			case RiC5Maze::BUDGET:   Lockout (); break;
			default:
				host->Flash ( UT ( "reimagined.c5.fsmaze_notdir", "Select a directory or a link to open" ), false );
				break;
		}
	}

	void Read ( const std::string &path )
	{
		std::string text;
		size_t before = maze.Tokens ().size ();
		if ( maze.Read ( path, text ) != RiC5Maze::OK ) {
			host->Flash ( UT ( "reimagined.c5.fsmaze_notfile", "Select a file to read" ), false );
			return;
		}
		char key [256];
		snprintf ( key, sizeof ( key ), "puzzles.%s.text.%s", def->id.c_str (), path.c_str () );
		output = RiC5Maze::Leaf ( path ) + ": " + UT ( key, text.c_str () );
		if ( maze.Tokens ().size () > before ) host->Flash ( UT ( "reimagined.c5.fsmaze_token", "Key file copied to your session" ), true );
		DirtyAll ();
		host->Changed ();
	}

	void Take ( const std::string &path )
	{
		int i = maze.Find ( path );
		if ( i < 0 || maze.Node ( i )->kind != "goal" ) {
			host->Flash ( UT ( "reimagined.c5.fsmaze_nottarget", "That is not the file you are after" ), false );
			return;
		}
		if ( def->copygoal && !RiC5CopyToGateway ( RiC5Maze::Leaf ( path ).c_str (), 2 ) ) {
			host->Flash ( UT ( "reimagined.c5.fsmaze_nospace", "No room in your gateway memory for the file" ), false );
			return;
		}
		if ( maze.Take ( path ) == RiC5Maze::OK ) host->CheckSolved ();
	}

	int RowNode ( int row ) const
	{
		std::vector<int> kids = maze.Children ( maze.Cwd () );
		int i = scroll + row;
		return i >= 0 && i < (int) kids.size () ? kids[i] : -1;
	}

	const RiC5MazeNode *Selected () const { return maze.Node ( selected ); }

	// ---- callbacks ----

	static void PathDraw ( Button *button, bool highlighted, bool clicked )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		clear_draw ( button->x, button->y, button->width, button->height );
		char line [300];
		UtFormat ( line, sizeof ( line ), UT ( "reimagined.c5.fsmaze_path", "Directory {1}" ), k->maze.Cwd ().c_str () );
		RiC5Ui::TextLine ( button->x + 2, button->y + 11, line, 0.6f, 0.85f, 1.0f );
	}

	static void RowDraw ( Button *button, bool highlighted, bool clicked )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		int row = 0;
		sscanf ( button->name, "ri_c5_fs_row %d", &row );
		int n = k->RowNode ( row );
		clear_draw ( button->x, button->y, button->width, button->height );
		if ( n < 0 ) return;
		const RiC5MazeNode *node = k->maze.Node ( n );
		bool sel = n == k->selected;
		if ( sel ) RiC5Ui::Box ( button->x, button->y, button->width, button->height, 0.15f, 0.25f, 0.55f, 1.0f );
		else if ( highlighted ) RiC5Ui::Box ( button->x, button->y, button->width, button->height, 0.06f, 0.1f, 0.3f, 1.0f );

		std::string leaf = RiC5Maze::Leaf ( node->path );
		const char *tag = "     ";
		float r = 0.8f, g = 0.8f, b = 0.8f;
		std::string extra;
		if ( node->kind == "dir" ) {
			tag = "[DIR]"; r = 0.55f; g = 0.75f; b = 1.0f;
			leaf += "/";
			if ( !node->needs.empty () && !k->maze.HasToken ( node->needs ) ) {
				extra = std::string ( "   " ) + UT ( "reimagined.c5.fsmaze_lockedtag", "[LOCKED]" );
				r = 0.5f; g = 0.5f; b = 0.6f;
			}
		}
		else if ( node->kind == "link" ) {
			tag = "[LNK]"; r = 0.7f; g = 0.6f; b = 1.0f;
			extra = " -> " + node->target;
		}
		RiC5Ui::TextLine ( button->x + 4, button->y + 10, tag, r, g, b );
		RiC5Ui::TextLine ( button->x + 44, button->y + 10, ( leaf + extra ).c_str (), r, g, b );
	}

	static void RowClick ( Button *button )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		int row = 0;
		sscanf ( button->name, "ri_c5_fs_row %d", &row );
		int n = k->RowNode ( row );
		if ( n < 0 ) return;
		if ( n == k->selected ) {
			const RiC5MazeNode *node = k->maze.Node ( n );
			if ( node->kind == "dir" || node->kind == "link" ) k->Open ( node->path );
			else k->Read ( node->path );
			return;
		}
		k->selected = n;
		k->DirtyAll ();
	}

	static void ScrollClick ( Button *button )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		int count = (int) k->maze.Children ( k->maze.Cwd () ).size ();
		if ( strcmp ( button->name, "ri_c5_fs_up" ) == 0 ) k->scroll -= ROWS - 1;
		else k->scroll += ROWS - 1;
		if ( k->scroll > count - ROWS ) k->scroll = count - ROWS;
		if ( k->scroll < 0 ) k->scroll = 0;
		k->DirtyAll ();
	}

	static void OutputDraw ( Button *button, bool highlighted, bool clicked )
	{
		FsMazeKind *k = Current ();
		RiC5Ui::Panel ( button, highlighted, clicked );
		if ( !k || k->output.empty () ) return;
		RiC5Ui::TextWrap ( button->x + 4, button->y + 12, button->width - 8, k->output.c_str (), 0.75f, 0.95f, 0.75f );
	}

	static void OpenClick ( Button * )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		if ( !k->Selected () ) { k->host->Flash ( UT ( "reimagined.c5.fsmaze_select", "Select an entry first" ), false ); return; }
		k->Open ( k->Selected ()->path );
	}

	static void BackClick ( Button * )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		RiC5Maze::Result r = k->maze.Back ();
		if ( r == RiC5Maze::BUDGET ) k->Lockout ();
		else if ( r == RiC5Maze::OK ) k->Moved ();
	}

	static void ReadClick ( Button * )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		if ( !k->Selected () ) { k->host->Flash ( UT ( "reimagined.c5.fsmaze_select", "Select an entry first" ), false ); return; }
		k->Read ( k->Selected ()->path );
	}

	static void TakeClick ( Button * )
	{
		FsMazeKind *k = Current ();
		if ( !k ) return;
		if ( !k->Selected () ) { k->host->Flash ( UT ( "reimagined.c5.fsmaze_select", "Select an entry first" ), false ); return; }
		k->Take ( k->Selected ()->path );
	}

private:
	RiC5Host *host;
	const RiC5PuzzleDef *def;
	RiC5Maze maze;
	int selected, scroll;
	std::string output;
};

RI_REGISTER_C5_KIND ( "fsmaze", FsMazeKind );
