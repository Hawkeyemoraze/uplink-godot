

/*
   ============================================================================

		  V A N B A K E L

	   Task Manager for Uplink
		By Christopher Delay

		Started 9th June '99

   ============================================================================
*/


#ifndef _included_vanbakel_h
#define _included_vanbakel_h

#include "tosser.h"
#include "eclipse.h"

#include "task.h"
#include "taskwrapper.h"
#include "cpumodel.h"			// ReImagined (A7)

//#ifdef _DEBUG
//#include "slasher.h"
//#endif


// Initialisation functions ===================================================


void SvbReset ();

int  SvbRegisterTask ( char *name, Task *task );			// Returns PID
void SvbRemoveTask ( int pid );
void SvbRemoveTask ( Task *task );

// Lookup functions ===========================================================

int  SvbNumTasks ();

int  SvbLookupIndex			   ( int pid );
Task *SvbGetTask               ( int pid );
Task *SvbGetTask               ( char *name );
TaskWrapper *SvbGetTaskWrapper ( int pid );

TaskWrapper *SvbGetTaskWrapperAtIndex ( int index );					// Careful - indexes are not constant

int  SvbLookupPID			   ( Task *task );
int SvbGenerateUniquePID ();

// Priority functions =========================================================


void SvbCalculatePriorities ();         // Loses all pre-sets, levels out tasks
void SvbCalculatePriorities_Add ();     // Takes into account adding 1 process
void SvbCalculatePriorities_Remove ( double removedpriority);  
										// Takes into account removing 1 process 

void SvbCompensatePriorities ();        // Compensates for accumulated errors

// Locked - no other priorities will be changed
void SvbChangePriority ( int index, double amount, bool locked = false );

// ReImagined (A7): Task Manager v2 - CPU floor / ceiling / hold =============
//
// Shares are fractions of the whole CPU (0.0 - 1.0). All of these are safe to
// call from the game, the Script Daemon or C3 tools; unknown PIDs return false.
// A task's floor and ceiling only last as long as the task does (not saved).

bool   SvbSetFloor     ( int pid, double floor );         // minimum share, 0 clears
bool   SvbSetCeiling   ( int pid, double ceiling );       // maximum share, 1 clears
bool   SvbHoldShare    ( int pid, double share );         // floor = ceiling = share
bool   SvbClearLimits  ( int pid );
bool   SvbSetShare     ( int pid, double share );         // requests a share; limits still apply
double SvbGetShare     ( int pid );                       // actual share, -1 if no such task
double SvbGetFloor     ( int pid );
double SvbGetCeiling   ( int pid );
bool   SvbIsStarved    ( int pid );                       // red in the CPU bar
int    SvbNumStarved   ();
int    SvbCountTasks   ( const char *name );              // running instances of one app

void   SvbApplyLimits  ();                                // re-solves every share; called for you

// ReImagined (HW): limits that come from the gateway's hardware, set by the game every
// cycle. hwceiling caps the share like a ceiling (a tool cannot use more cores than it has
// threads); bonus adds ticks per cycle that do not come from the CPU (graphics cards).
// Returns true if the ceiling changed (call SvbApplyLimits then).
bool   SvbSetHardwareLimits  ( int pid, double hwceiling, double bonus );
double SvbGetHardwareCeiling ( int pid );                 // -1 if no such task

// Whether the player's Task Manager hardware lets them set floors and ceilings
// from the CPU bar. The API above is not gated: it is for code, not the player.
void   SvbSetLimitControls ( bool enabled );
bool   SvbGetLimitControls ();
void   SvbSetLimitDeniedCallback ( void (*callback) () );    // player pressed a locked pin

// ReImagined (GW-7): optional theme drawing for the CPU bar. Each hook draws the
// rectangle and returns true, or returns false to keep the original look.
// button: < > buttons and the scale bar. track: the row behind a task's bar.
// bar: a task's CPU share (not used for a starved task, which stays red).
typedef bool (*SvbRectDrawHook) ( int x, int y, int w, int h, bool highlighted, bool clicked );
void   SvbSetDrawHooks ( SvbRectDrawHook button, SvbRectDrawHook track, SvbRectDrawHook bar );
void   SvbSetLimitLabels ( const char *pin_tip, const char *locked_tip, const char *starved_tip );

// Visualisation of VanBakel tasks (uses Eclipse library) =====================


void SvbCreateInterface ( int x, int y );
void SvbUpdateInterface ();

void SvbShowTask ( int pid );			// Calls Task::CreateInterface
void SvbHideTask ( int pid );			// Calls Task::RemoveInterface

void SvbShowAllTasks ();				// Calls Task::ShowInterface on every task

bool SvbIsInterfaceVisible ();
void SvbRemoveInterface ();

// Main loop function - call once for a complete cycle ========================


void SvbCycle ();
void SvbCycle ( int n );


// Debugging ==================================================================


void SvbDebugPrint ();


#endif
