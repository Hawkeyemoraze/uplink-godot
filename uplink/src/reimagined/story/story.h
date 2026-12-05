// ReImagined (F-BEATS): data-driven story beats. See docs/reimagined/STORY.md.
//
// A storyline (data/story/<id>.json) has a cast, variables, missions and beats.
// A beat runs its actions once, when its "after" (another beat or a mission state,
// plus a delay) has passed and its "when" condition (F-COND) is true. Story missions
// are ordinary Mission objects whose completion is a condition or a mail to a contact,
// so they never touch missiongenerator.cpp.
//
// This header and storyrules.cpp have no engine dependencies (unit tested in
// ri_story_tests). The game side (actions on the world, hooks, save block) is in
// story_game.cpp and talks to the engine through RiStoryHost.

#ifndef _included_reimagined_story_h
#define _included_reimagined_story_h

#include <stdio.h>

#include <map>
#include <string>
#include <vector>

#include "reimagined/cond/cond.h"
#include "reimagined/data/rijson.h"
#include "reimagined/story/actions.h"

struct RiOutgoingMail;

// ---- definitions --------------------------------------------------------------------

struct RiStoryMissionDef
{
    RiStoryMissionDef () : payment ( 0 ), difficulty ( 4 ), minRating ( 0 ), bbs ( false ), complete ( 0 ), fallback ( 0 ), failWhen ( 0 ), deadline ( -1 ) {}

    std::string id;
    std::string title;              // unique description (BBS line, mission list, mail matching)
    std::string employer;
    std::string contact;            // contact id, address or {cast:role}
    std::string details;            // BBS text
    std::string fullDetails;        // text after acceptance
    int         payment;
    int         difficulty;         // Uplink score gained
    int         minRating;          // BBS: rating needed to see it
    bool        bbs;                // post on the Uplink BBS instead of giving it directly
    RiCond     *complete;           // may be NULL when "reply" is used
    RiCond     *fallback;           // used instead of 'complete' while no puzzle provider (C5) is registered
    RiCond     *failWhen;
    long long   deadline;           // minutes after acceptance, -1 none
    RiJson      reply;              // mail match (see corresp/replies.h): { "to", "attachment_title", ... }
    RiJson      onDone, onFail, onAccept;
    RiJson      links;              // server names given as links
    std::string doneSubject, doneBody, failSubject, failBody;
};

struct RiStoryBeatDef
{
    RiStoryBeatDef () : delay ( 0 ), when ( 0 ), repeat ( false ) {}

    std::string id;
    std::string afterBeat;
    std::string afterMission, afterMissionState;        // "done" (default), "failed", "accepted"
    long long   delay;                                  // minutes after the 'after' event (or the storyline start)
    RiCond     *when;                                   // may be NULL
    RiJson      actions;
    bool        repeat;                                 // run again each time 'when' becomes true
};

struct RiStorylineDef
{
    RiStorylineDef () : act ( 0 ), startMode ( 0 ), startWhen ( 0 ) {}

    std::string id;
    std::string source;
    int         act;                // RunPlotSceneEvent act number (>= 100), 0: none
    int         startMode;          // RI_STORY_START_*
    RiCond     *startWhen;
    RiJson      cast;               // role -> how to fill it (host)
    RiJson      onStart;
    std::vector<RiStoryMissionDef> missions;
    std::vector<RiStoryBeatDef>    beats;

    const RiStoryMissionDef *Mission ( const std::string &id ) const;
    const RiStoryBeatDef    *Beat    ( const std::string &id ) const;
    int                      BeatIndex ( const std::string &id ) const;
};

#define RI_STORY_START_MANUAL   0       // RiStoryStart only
#define RI_STORY_START_ALWAYS   1       // "new_game": as soon as a game runs (also on older saves)
#define RI_STORY_START_WHEN     2       // when a condition becomes true

void RiStoryClearDefs ();
// Adds (or replaces, or with "remove": true deletes) the storyline in root["storyline"].
// Returns false with a message when the entry is unusable.
bool RiStoryAddFromJson ( const RiJson &root, const std::string &source, std::string &error );
int  RiStoryCount ();
const RiStorylineDef *RiStoryAt   ( int index );
const RiStorylineDef *RiStoryFind ( const std::string &id );
// Unknown beat or mission references, cycles in "after", missions without a completion,
// unknown actions. Returns the number of problems (each printed as a DATA warning).
int  RiStoryValidate ( const RiStorylineDef &def, std::vector<std::string> *problems = 0 );


// ---- host: what the engine needs from the game --------------------------------------

struct RiStoryHost
{
    virtual ~RiStoryHost () {}
    virtual long long Now () { return 0; }                                              // game minutes
    virtual void FillCast        ( const RiStorylineDef & ) {}                          // RiStorySetCast for each role
    virtual void OfferMission    ( const RiStorylineDef &, const RiStoryMissionDef & ) {}   // post on the BBS
    virtual void GiveMission     ( const RiStorylineDef &, const RiStoryMissionDef & ) {}   // into the player's list
    virtual bool PlayerHasMission( const RiStorylineDef &, const RiStoryMissionDef & ) { return true; }
    virtual void RemoveMission   ( const RiStorylineDef &, const RiStoryMissionDef & ) {}   // from the list and the BBS
    virtual void MissionDone     ( const RiStorylineDef &, const RiStoryMissionDef & ) {}   // pay, rating, mail
    virtual void MissionFailed   ( const RiStorylineDef &, const RiStoryMissionDef & ) {}   // mail
    virtual bool PuzzlesAvailable () { return false; }
};

void RiStorySetHost ( RiStoryHost *host );      // not owned; NULL: a host that does nothing


// ---- state ---------------------------------------------------------------------------

#define RI_STORY_MISSION_NONE       0
#define RI_STORY_MISSION_OFFERED    1
#define RI_STORY_MISSION_ACCEPTED   2
#define RI_STORY_MISSION_DONE       3
#define RI_STORY_MISSION_FAILED     4

bool RiStoryFlag      ( const char *name );
int  RiStoryFlagValue ( const char *name );
void RiStorySetFlag   ( const char *name, int value );
const std::map<std::string, int> &RiStoryFlags ();

std::string RiStoryVar     ( const std::string &storyline, const std::string &name );
void        RiStorySetVar  ( const std::string &storyline, const std::string &name, const std::string &value );
std::string RiStoryCast    ( const std::string &storyline, const std::string &role );
void        RiStorySetCast ( const std::string &storyline, const std::string &role, const std::string &person );

bool      RiStoryStarted       ( const std::string &storyline );
bool      RiStoryBeatDone      ( const std::string &storyline, const std::string &beat );
long long RiStoryBeatTime      ( const std::string &storyline, const std::string &beat );       // -1 if not done
int       RiStoryMissionState  ( const std::string &storyline, const std::string &mission );


// ---- engine --------------------------------------------------------------------------

void RiStoryStart ( const char *storyline );                     // idempotent
void RiStoryTick  ();                                            // one pass: starts, missions, beats
bool RiStoryRunBeat  ( const std::string &storyline, const std::string &beat );     // run now, whatever its conditions
bool RiStoryRunScene ( int act, int scene );                     // scheduler entry: act >= 100 is ours (true), scene = beat index
void RiStoryCompleteMission ( const std::string &storyline, const std::string &mission );
void RiStoryFailMission     ( const std::string &storyline, const std::string &mission );
// Offers the player's outgoing mail to accepted missions with a "reply" completion. True if one matched (and completed).
bool RiStoryOnPlayerMail ( const RiOutgoingMail &mail );

// Context for running actions and conditions in a storyline (token expansion for {cast:} and {var:}).
RiActionContext RiStoryActionContext ( const std::string &storyline, const std::string &beat );
std::string     RiStoryExpand ( const std::string &storyline, const std::string &text );


// ---- save block "B3.story" -----------------------------------------------------------

#define RI_STORY_SAVE_VERSION 1
void RiStoryStateReset ();
void RiStoryStateSave  ( FILE *file );
bool RiStoryStateLoad  ( FILE *file, int version );

#endif
