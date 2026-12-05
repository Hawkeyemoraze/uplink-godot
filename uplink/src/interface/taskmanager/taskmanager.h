
/* 
	
  Task Manager class object

	Part of the Interface sub-system
	Handles your local computer's task list which may or may not
	 be visible at any point.  Note that this class is mostly a
	 mapping into the Svb library, which does the real work.

  */

// ============================================================================

#ifndef _included_tasks_h
#define _included_tasks_h


#include "vanbakel.h"

#include "app/uplinkobject.h"

class UplinkTask;

// ============================================================================



class TaskManager : public UplinkObject
{

protected:

	int			  targetprogram;						// PID of running program targetted
	int			  targetprogramreason;					// Reason the target program was changed
	int			  lasttargetprogram;					// PID of last running program targetted
	UplinkObject *programtarget;						// Object to be targeted by program

	int	lastcycle;									// Used to regulate cycle speed

public:

	TaskManager ();
	~TaskManager ();

	void RunSoftware ( char *name, float version );

	// ReImagined (A7): Task Manager v2. The CPU share API itself is in vanbakel.h
	// (SvbHoldShare, SvbSetFloor, SvbIsStarved, ...).
	int  GetTier ();									// Task Manager Scheduler tier of the player's gateway, 0..3
	int  CheckCanRun ( char *name );					// 0 = ok, 1 = too many programs, 2 = too many copies of this app
												
	void SetProgramTarget ( UplinkObject *newprogramtarget, char *targetstring, int targetint );
	void SetTargetProgram ( int newtargetprogram );

	bool IsTargetProgramLast ( int newtargetprogram );

	UplinkTask *GetTargetProgram ();					// Can return NULL
    char *GetTargetProgramName ();                      // Can return NULL

	// Common functions

	bool Load   ( FILE *file );
	void Save   ( FILE *file );
	void Print  ();
	void Update ();

	char *GetID ();

};


#endif

