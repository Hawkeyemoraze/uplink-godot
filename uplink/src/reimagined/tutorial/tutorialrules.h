// ReImagined (C6-b): tutorial chapters, steps and the runner's state. No engine dependencies
// (unit tested in ri_c6b_tests); the conditions in "until" are F-COND (reimagined/cond).
//
// data/tutorial/*.json:
//   { "format": 1, "chapters": [ { "id", "title", "order", "steps": [ { "id", "text", "highlight",
//       "show_screen", "until": <F-COND> } ], "remove": true } ] }
// Files merge by chapter id (later layers replace a chapter whole). "highlight" is an Eclipse button
// name, or a prefix ending in "*" for a family of names.

#ifndef _included_reimagined_tutorialrules_h
#define _included_reimagined_tutorialrules_h

#include <set>
#include <string>
#include <vector>

#include "reimagined/data/rijson.h"

struct RiTutStep
{
    std::string id, text, highlight, showScreen;
    RiJson until;                       // F-COND
};

// Software the agent is given when a chapter starts, if the gateway has none of that name.
struct RiTutGive
{
    RiTutGive () : version ( 1.0 ), size ( 1 ) {}
    std::string name, type;             // type: fileutil, security, crackers, bypasser, lantool, other
    double version;
    int size;
};

struct RiTutChapter
{
    RiTutChapter () : order ( 100 ) {}
    std::string id, title;
    int order;
    std::vector<std::string> servers;   // setup: data server ids created (lazily) and linked when the chapter starts
    std::vector<RiTutGive>   give;      // setup: software handed over
    std::vector<RiTutStep> steps;
};

struct RiTutData
{
    std::vector<RiTutChapter> chapters;
    const RiTutChapter *Find ( const std::string &id ) const;
};

void RiTutMerge ( const RiJson &root, const std::string &source, RiTutData &data, std::vector<std::string> &warnings );
std::vector<int> RiTutOrder ( const RiTutData &data );              // chapter indexes by "order", then file order

// "worldmap_*" matches "worldmap_3"; a name without * must be equal.
bool RiTutMatch ( const std::string &pattern, const std::string &name );

// ---- the player's progress ------------------------------------------------------------------------------
struct RiTutProgress
{
    RiTutProgress () : step ( 0 ), dontAsk ( false ), asked ( false ) {}
    std::set<std::string> done;         // chapter ids
    std::string chapter;                // running chapter, "" if none
    int  step;                          // index of the running step
    bool dontAsk;                       // "Later" or "Classic": do not ask again for this agent
    bool asked;                         // the entry question was shown to this agent
};

enum RiTutEvent { RI_TUT_NONE = 0, RI_TUT_STEP, RI_TUT_CHAPTER_DONE, RI_TUT_ALL_DONE };

// Starts a chapter from its first step. False if there is no such chapter or it has no steps.
bool RiTutStart ( const RiTutData &data, RiTutProgress &p, const std::string &chapter );
// The running step, or NULL.
const RiTutStep *RiTutCurrent ( const RiTutData &data, const RiTutProgress &p );
// Moves on after a step was done or skipped. RI_TUT_STEP: next step; RI_TUT_CHAPTER_DONE: the chapter
// is finished and recorded; RI_TUT_ALL_DONE: that was the last chapter left.
RiTutEvent RiTutAdvance ( const RiTutData &data, RiTutProgress &p );
void RiTutStop ( RiTutProgress &p );                                // leave the chapter, keep progress
int  RiTutChaptersDone ( const RiTutData &data, const RiTutProgress &p );

std::string RiTutProgressToText ( const RiTutProgress &p );
bool        RiTutProgressFromText ( const std::string &text, RiTutProgress &out );

#endif
