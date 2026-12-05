// ReImagined (F-BEATS / B3): the story engine in the real game. See story.h for the rules
// and docs/reimagined/STORY.md for the data format.
//
// Hooks (one line each in original files):
//   data start-up                       RiStoryInit ()
//   World::Update                       RiStoryUpdate ()
//   PlotGenerator::Run_Scene            RiStoryRunScene ( act, scene )
//   PlotGenerator Act 2 / Act 5         the three gates below
//   PlotGenerator endings               RiStoryEndingReached ( id )

#ifndef _included_reimagined_story_game_h
#define _included_reimagined_story_game_h

class RiJson;
struct RiActionContext;

void RiStoryInit ();                    // load data/contacts and data/story; after the D2 world data
void RiStoryUpdate ();                  // poll storylines and queued mail (throttled to every 2 real seconds)
// story_delay.cpp: option "game_story_delay_days", the main plot runs that many days later.
#define RI_STORY_DELAY_OPTION   "game_story_delay_days"
#define RI_STORY_DELAY_MAX      365
int  RiStoryDelayWanted  ();            // the option, 0 to RI_STORY_DELAY_MAX
int  RiStoryDelayApplied ();            // days already applied to this agent (saved)
int  RiStoryDelayShift   ( int days );  // moves every waiting plot scene; returns how many
void RiStoryDelayUpdate  ();            // applies wanted - applied once a plot scene is waiting

void RiStoryPuzzlesUpdate ();           // story_puzzles.cpp: puzzles that reset some time after a failure
void RiStoryUpdateNow ();               // the same without the throttle (smoke tests, after loading)
bool RiStoryRunScene ( int act, int scene );            // scheduler entry; true if the act is ours (>= 100)

// ---- gates in the vanilla plot (B3) ------------------------------------------------
// The player joined the Lattice (Sinkhole): ARC and Arunmor make no offers to this agent.
bool RiStoryBlocksVanillaOffers ();
// Act 5 Scene 2, player without loyalty: true if a storyline decides how the outbreak ends
// (Sinkhole S5). Sets the flag "b3.outbreak" either way so beats can react.
bool RiStoryTakesOverOutbreak ();
// Act 5 Scene 7: the sinkhole is armed, an uncontrolled release cannot happen.
bool RiStoryContainsOutbreak ();
// An ending was reached: "arc_revelation", "arc_busted", "arunmor" (vanilla scenes) or an id
// from an "ending" action. Adds the stat b3.ending.<id> and tells New Game+.
void RiStoryEndingReached ( const char *id );

// ---- plug-in points for features that land later ---------------------------------------
// Each replaces a no-op. C5 places puzzles, F-HEAT (C1 or B5) records heat, the Script
// Daemon comments on beats, New Game+ records endings.
void RiStorySetPuzzleHook ( bool (*fn) ( const RiJson &args, RiActionContext &ctx ) );
void RiStorySetHeatHook   ( void (*fn) ( const char *faction, int amount, const char *reason ) );
void RiStorySetDaemonHook ( void (*fn) ( const char *text ) );
void RiStorySetEndingHook ( void (*fn) ( const char *id ) );

#endif
