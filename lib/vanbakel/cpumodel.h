/*

  ReImagined (A7): Task Manager v2 - CPU share model

  Pure arithmetic, no game or GL dependencies (unit tested in tests/reimagined).

  Every task has a WEIGHT (what the player asked for with the < > buttons), and
  an optional FLOOR (minimum share) and CEILING (maximum share). The solver turns
  weights into actual shares:

    * every task gets at least its floor and at most its ceiling;
    * what is left is split between the tasks that are not at their ceiling, in
      proportion to their weights;
    * if all ceilings add up to less than 100% the rest of the CPU idles;
    * if the floors add up to more than 100% they are scaled down together and
      every task that did not get its full floor is STARVED;
    * a task that ends up below SVB_STARVE_SHARE is starved too.

  floor == ceiling "holds" a task at a fixed share (what the Script Daemon's
  "maintain CPU split" command uses).

  */

#ifndef _included_vanbakel_cpumodel_h
#define _included_vanbakel_cpumodel_h

#define SVB_STARVE_SHARE   0.06			// Below this share (6% of the CPU) a task is starved

struct SvbCpuEntry
{
	double weight;			// in : requested share, any value >= 0
	double floor;			// in : 0 = none
	double ceiling;			// in : 1 = none
	double share;			// out: actual share, 0..1
	bool   starved;			// out
};

// Solves n entries in place. Safe for n <= 0 and for nonsense input.
void SvbCpuSolve ( SvbCpuEntry *entries, int n );

#endif
