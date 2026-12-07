/*

  ReImagined: the event stream of the sim/UI command layer (docs/reimagined/COMMANDS.md).

  The simulation reports what changed as typed events; an interface reads them in order with a
  cursor and updates itself, instead of polling every value each frame. Events are kept in a
  bounded ring, so a reader that falls far behind is told how many it missed ("dropped") and
  should re-read state with commands.

      RiEventEmit ( "agent.balance", RiJson::Object ().Set ( "balance", RiJson::Num ( b ) ) );

  Event JSON: {"seq":<n>, "type":"<area>.<what>", "data":{...}} plus whatever the stamp hook
  adds (the game adds "date", the game date). seq starts at 1 and only grows, also across
  new games, so a cursor never goes backwards.

  */

#ifndef _included_reimagined_events_h
#define _included_reimagined_events_h

#include <string>

#include "reimagined/data/rijson.h"

void RiEventEmit ( const char *type, const RiJson &data );

// Events with seq > since, at most 'max'. Returns
//   {"next":<seq to pass next time>, "dropped":<events lost before the oldest kept>, "events":[...]}
RiJson RiEventsSince ( long long since, int max = 256 );

long long RiEventLastSeq ();
int       RiEventCapacity ();
void      RiEventClear ();          // tests only: empties the ring (seq keeps counting)

// Adds fields to each event when emitted (the game: the game date).
typedef void (*RiEventStampFn) ( RiJson &event );
void RiEventSetStamp ( RiEventStampFn fn );

// Called at the start of every RiEventsSince, so watchers that diff game state can emit
// what changed since the last frame before a reader looks (cmd_game.cpp).
typedef void (*RiEventPollHookFn) ();
void RiEventSetPollHook ( RiEventPollHookFn fn );
// More watchers (features with their own diffs, e.g. cmd_world.cpp's news watcher); run after the main hook.
void RiEventAddPollHook ( RiEventPollHookFn fn );

#endif
