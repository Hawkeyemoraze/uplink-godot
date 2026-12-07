// ReImagined (phase 6, story beats in data): the Revelation plot's replies when the player mails
// ARC or Arunmor (PlotGenerator::PlayerContactsARC / PlayerContactsARUNMOR) read from the
// "replies" list in data/plot/*.json instead of the C++. See docs/reimagined/PLOTDATA.md.
//
// A reply found in data runs its "do" list through the plot interpreter (plotops_replies.cpp has
// its ops). A company with no reply in data (or one a mod removed) runs the C++ as before.
// RI_PLOT_FROM_CODE=1 forces the C++, as for the scenes.

#ifndef _included_ri_plotreplies_h
#define _included_ri_plotreplies_h

#include <string>

class Message;

// Called at the top of PlayerContactsARC ( "ARC" ) and PlayerContactsARUNMOR ( "ARUNMOR" ).
// Returns 1 (handled) or 0 (not handled) when the reply ran from data, -1 when it did not
// (the caller then runs its C++). Either way the call is recorded for RiPlotReplyReport.
int RiPlotPlayerContacts ( const char *to, Message *msg );

// One line per call since the last reset: "plotreply[<to>]=data" or "=code" (bot "plot report").
std::string RiPlotReplyReport ();
void RiPlotReplyResetReport ();

// One "reply <to>" line per company with a reply in data (bot "plot data").
std::string RiPlotReplyList ();

// ---- special mission completion checks (plotops_complete.cpp, data/plot/complete.json) ----

class PlotGenerator;

// Called at the top of each PlotGenerator::IsMissionComplete_* with its SPECIALMISSION_*. Returns 1
// (complete) or 0 (not) when the check ran from data, -1 when it did not (the caller then runs its
// C++: no check in data for that id, a mod removed it, or RI_PLOT_FROM_CODE=1). Either way the call
// is recorded for RiPlotCompleteReport.
int RiPlotIsMissionComplete ( PlotGenerator &p, int id );

// One line per call since the last reset: "plotcomplete[SPECIALMISSION_*]=data" or "=code" (bot "plot report").
std::string RiPlotCompleteReport ();
void RiPlotCompleteResetReport ();

// One "SPECIALMISSION_*" line per completion check in data (bot "plot complete").
std::string RiPlotCompleteList ();

#endif
