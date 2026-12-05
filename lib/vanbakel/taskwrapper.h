// TaskWrapper.h: interface for the TaskWrapper class.
//
//////////////////////////////////////////////////////////////////////

#ifndef _included_taskwrapper_h
#define _included_taskwrapper_h

#include "task.h"

//#ifdef _DEBUG
//#include "slasher.h"
//#endif

class TaskWrapper 
{

public:

	int pid;			 // Unique program identifier
	char *name;
	Task *task;          // The task itself (derived from Task)
	double priority;      // fraction of total CPU time allocated to this task
	double progress;	  // Time accumulated on process

	// ReImagined (A7): Task Manager v2 CPU limits, see cpumodel.h
	double floor;		  // minimum share, 0 = none
	double ceiling;		  // maximum share, 1 = none
	bool   starved;		  // set by SvbApplyLimits: below its floor or nearly no CPU

	// ReImagined (HW): hardware limits, set every cycle by the game (reimagined/hardware)
	double hwceiling;	  // most of the CPU one copy of this tool can use (core count), 1 = none
	double bonus;		  // extra ticks per cycle from outside the CPU (graphics cards)

public:

	TaskWrapper();
	virtual ~TaskWrapper();
	
	void SetPID ( int newpid );
	void SetName ( char *newname );
	void SetTask ( Task *newtask );
	void SetPriority ( double newpriority );
	
	void DebugPrint ();

};

#endif 
