// ReImagined (A7): Task Manager v2 rules - how many programs the player may run.
//
// Pure functions with no game dependencies (unit tested). The game side lives in
// interface/taskmanager/taskmanager.cpp, the CPU share arithmetic in
// lib/vanbakel/cpumodel.h.
//
// The player's Task Manager TIER comes from the highest "taskmgr" hardware they
// own (hardware type 7, GATEWAYUPGRADETYPE_TASKMGR; the item's value is the tier,
// see uplink/content/data/hardware/base.json). No item = tier 0.
//
//   tier | programs at once | extra copies of each app | CPU floors / ceilings
//   -----+------------------+--------------------------+----------------------
//     0  |        8         |            0             | locked
//     1  |       10         |           +1             | unlocked
//     2  |       13         |           +2             | unlocked
//     3  |       16         |           +3             | unlocked
//
// Copies per app: each tool has a base limit (1 for one-shot utilities such as
// IP_Lookup or Trace_Tracker, 2 for crackers, bypassers and LAN tools, 3 for
// file and log tools and anything unknown, so tools added by mods work).
// One-shot utilities never get extra copies. "Tutorial" and "Revelation" are
// started by the story and are never refused.

#ifndef _included_reimagined_taskmodel_h
#define _included_reimagined_taskmodel_h

#define RI_TASKMGR_MAXTIER      3

struct RiTaskTier
{
    int  maxtasks;               // programs running at once
    int  extracopies;            // added to the per-app limit (not to one-shot tools)
    bool limitcontrols;          // CPU floors / ceilings from the CPU bar
};

RiTaskTier RiTaskTierInfo    ( int tier );                      // tier is clamped to 0..RI_TASKMGR_MAXTIER
int        RiTaskMaxCopies   ( const char *toolname, int tier );
// 0 = ok, 1 = too many programs, 2 = too many copies of this app
int        RiTaskCanStart    ( const char *toolname, int tier, int numtasks, int numcopies );

#endif
