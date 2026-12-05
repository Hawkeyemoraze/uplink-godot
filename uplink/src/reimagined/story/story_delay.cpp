// ReImagined (B3): option "game_story_delay_days": the main plot runs that many days later.
//
// The value is the TOTAL delay an agent should have. Each agent remembers how much of it has been
// applied (save block "B3.storydelay"), and the difference is applied by moving every plot scene
// that is waiting in the scheduler. Each plot scene schedules the next one relative to the day it
// runs, so moving the waiting scenes moves the whole rest of the plot, the Revelation outbreak
// included. Sinkhole and Echoes hang off the vanilla acts and their own missions, so they follow.
//
//   * new agent:       the plot starts <option> days later
//   * existing agent:  when the option was raised (or lowered) since, the waiting scenes move by
//                      the difference as soon as the agent is loaded. Never into the past.
//   * no scene waiting (the plot is waiting for the player, or is over): the change is kept and
//     applied to the next scene that gets scheduled.

#include "stdafx.h"

#include <vector>

#include "app/app.h"
#include "app/serialise.h"
#include "game/game.h"
#include "options/options.h"
#include "world/world.h"
#include "world/date.h"
#include "world/scheduler/eventscheduler.h"
#include "world/scheduler/runplotsceneevent.h"

#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"
#include "reimagined/story/story_game.h"

#include "mmgr.h"

namespace {

int g_applied = 0;          // days already applied to this agent

void State_Reset () { g_applied = 0; }
void State_Save ( FILE *f ) { RiWriteInt ( f, g_applied ); }
bool State_Load ( FILE *f, int )
{
    int v = 0;
    if ( !RiReadInt ( f, v ) || v < 0 || v > RI_STORY_DELAY_MAX ) return false;
    g_applied = v;
    return true;
}

RI_REGISTER_SAVE_EXTENSION ( "B3.storydelay", 1, State_Save, State_Load, State_Reset );

} // namespace

int RiStoryDelayWanted ()
{
    if ( !app || !app->GetOptions () || !app->GetOptions ()->GetOption ( (char *) RI_STORY_DELAY_OPTION ) ) return 0;
    int v = app->GetOptions ()->GetOptionValue ( (char *) RI_STORY_DELAY_OPTION );
    return v < 0 ? 0 : v > RI_STORY_DELAY_MAX ? RI_STORY_DELAY_MAX : v;
}

int RiStoryDelayApplied () { return g_applied; }

int RiStoryDelayShift ( int days )
{
    if ( !game || !game->GetWorld () || days == 0 ) return 0;
    EventScheduler &scheduler = game->GetWorld ()->scheduler;

    std::vector<UplinkEvent *> scenes;
    for ( int i = scheduler.events.Size () - 1; i >= 0; --i ) {
        UplinkEvent *e = scheduler.events.GetData ( i );
        if ( !e || e->GetOBJECTID () != OID_RUNPLOTSCENEEVENT ) continue;
        RunPlotSceneEvent *scene = (RunPlotSceneEvent *) e;
        if ( scene->act < 1 || scene->act > 6 ) continue;           // not the demo plot (-1), not story scheduler entries (100+)
        scenes.push_back ( e );
        scheduler.events.RemoveData ( i );
    }

    Date earliest;
    earliest.SetDate ( &game->GetWorld ()->date );
    earliest.AdvanceHour ( 1 );
    for ( size_t i = 0; i < scenes.size (); ++i ) {
        Date when;
        when.SetDate ( &scenes [i]->rundate );
        when.AdvanceDay ( days );
        if ( days < 0 && when.Before ( &earliest ) ) when.SetDate ( &earliest );
        scenes [i]->SetRunDate ( &when );
        scheduler.ScheduleEvent ( scenes [i] );                     // keeps the queue in date order
    }
    return (int) scenes.size ();
}

void RiStoryDelayUpdate ()
{
    int wanted = RiStoryDelayWanted ();
    if ( wanted == g_applied ) return;
    int moved = RiStoryDelayShift ( wanted - g_applied );
    if ( moved == 0 ) return;                                       // nothing waiting: try again when a scene is
    printf ( "STORY: plot delayed by %d day(s) (%d in total), %d scene(s) moved\n", wanted - g_applied, wanted, moved );
    g_applied = wanted;
}
