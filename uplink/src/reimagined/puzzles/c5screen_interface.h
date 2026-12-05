/*

  ReImagined: C5 one-off puzzle hacks, remote interface screen.

  Draws the frame (titles, help, status line, fallback and continue buttons)
  and hosts a puzzle *kind*: one RiC5Kind subclass per puzzle type, in
  kind_*.cpp, registered with RI_REGISTER_C5_KIND. The kind gets the whole
  remote-screen area below the help text.

  Failures go through the host (counting, trace penalty, hint mail, fallback);
  progress is written back to the C5 save block after every action, so the
  player can disconnect and come back.

  */

#ifndef _included_reimagined_c5screen_interface_h
#define _included_reimagined_c5screen_interface_h

#include <stddef.h>
#include <string>

#include "interface/remoteinterface/remoteinterfacescreen.h"

#include "reimagined/core/registrar.h"

class Computer;
class PuzzleHackScreen;
struct RiC5PuzzleDef;

// What a kind can ask of the screen hosting it.
class RiC5Host
{
public:
	virtual ~RiC5Host () {}
	virtual void Failure ( const char *message ) = 0;     // a failed attempt (counts, trace penalty)
	virtual void TraceStep ( int seconds, const char *message ) = 0;    // logged without counting a failure
	virtual void Changed () = 0;                           // progress changed: save it, redraw status
	virtual void CheckSolved () = 0;
	virtual void Flash ( const char *message, bool good ) = 0;
	virtual Computer *GetComputer () = 0;
	virtual const RiC5PuzzleDef *GetDef () = 0;
	virtual int  Node () = 0;
};

class RiC5Kind
{
public:
	virtual ~RiC5Kind () {}

	// Builds the puzzle from its layout (seeded) and restores saved progress.
	virtual bool Init ( const RiC5PuzzleDef &def, unsigned int seed, int node, const std::string &progress, std::string &error ) = 0;

	// Registers Eclipse buttons inside the area. Prefix names "ri_c5_".
	virtual void CreateWidgets ( RiC5Host *host, int x, int y, int w, int h ) = 0;
	virtual void RemoveWidgets () = 0;
	virtual void Update () {}
	virtual bool ReturnKey () { return false; }

	virtual bool Solved () const = 0;
	virtual void StatusLine ( char *buf, size_t size ) const = 0;
	virtual std::string SaveProgress () const = 0;

	virtual std::string Answer () const { return std::string (); }
	virtual bool AnswerCorrect () const { return true; }
	virtual bool Perfect () const { return false; }

	// Test solver (smoke test, debug bypass): plays the puzzle to the end.
	virtual void AutoSolve () = 0;
};

typedef RiC5Kind *(*RiC5KindFactory) ();
bool      RiRegisterC5Kind ( const char *kind, RiC5KindFactory factory );
RiC5Kind *RiCreateC5Kind ( const char *kind );

struct RiC5KindRegistrar
{
	RiC5KindRegistrar ( const char *kind, RiC5KindFactory factory ) { RiRegisterC5Kind ( kind, factory ); }
};

#define RI_REGISTER_C5_KIND(kind, Class) \
	static RiC5KindRegistrar RI_UNIQUE_NAME(ri_c5kind_) ( kind, []() -> RiC5Kind * { return new Class (); } )


// Shared drawing for the kinds (the screen's retro terminal look).
namespace RiC5Ui
{
	void Panel     ( Button *button, bool highlighted, bool clicked );    // dark panel, blue border
	void TextLine  ( int x, int y, const char *text, float r, float g, float b );
	void TextWrap  ( int x, int y, int width, const char *text, float r, float g, float b );
	void Box       ( int x, int y, int w, int h, float r, float g, float b, float a );
	void Frame     ( int x, int y, int w, int h, float r, float g, float b );
	void Command   ( const char *name, int x, int y, int w, const char *caption, const char *tip, void (*click) ( Button * ) );
	void EditBox   ( const char *name, int x, int y, int w, const char *tip );
	const char *Caption ( const char *name );      // an edit box's text ("" if missing)
	void SetCaption ( const char *name, const char *text );
}


// Dump_Analyser (dumpanalyser.cpp): how much a running copy has marked on this
// screen. 0 nothing, 1 strings, 2 strings and pointers.
int RiC5DumpAnalyserLevel ( const void *screen );


class PuzzleHackScreenInterface : public RemoteInterfaceScreen, public RiC5Host
{

protected:

	enum { STATE_PLAYING, STATE_GRANTED, STATE_DONE, STATE_BROKEN, STATE_FORCING };

	RiC5Kind            *kind;
	const RiC5PuzzleDef *def;
	int                  state;
	int                  grantedtime;
	int                  forcestart;
	std::string          flash;
	bool                 flashgood;
	int                  flashtime;

	static void StatusDraw    ( Button *button, bool highlighted, bool clicked );
	static void HelpDraw      ( Button *button, bool highlighted, bool clicked );
	static void ForceClick    ( Button *button );
	static void ContinueClick ( Button *button );
	static void BypassClick   ( Button *button );

	void ShowFallbackButton ();
	void Finish ();				// leaves this screen (may delete this object)

public:

	PuzzleHackScreenInterface ();
	~PuzzleHackScreenInterface ();

	static PuzzleHackScreenInterface *Current ();

	RiC5Kind *GetKind () { return kind; }
	bool      IsPlaying () { return state == STATE_PLAYING && kind != NULL; }
	bool      IsDone () { return state == STATE_GRANTED || state == STATE_DONE; }

	// RiC5Host
	void Failure ( const char *message );
	void TraceStep ( int seconds, const char *message );
	void Changed ();
	void CheckSolved ();
	void Flash ( const char *message, bool good );
	Computer *GetComputer ();
	const RiC5PuzzleDef *GetDef () { return def; }
	int  Node ();

	// RemoteInterfaceScreen
	bool ReturnKeyPressed ();
	void Create ( ComputerScreen *newcs );
	void Remove ();
	void Update ();
	bool IsVisible ();
	int  ScreenID ();

	PuzzleHackScreen *GetComputerScreen ();

};

#endif
