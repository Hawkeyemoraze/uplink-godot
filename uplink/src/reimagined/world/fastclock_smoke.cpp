// ReImagined: smoke mode "fastclock". Fast and megafast speed move the clock straight to the next
// scheduled event when it comes before the next step (Date::Update). An event that is already
// overdue (scheduled before "now", e.g. by world generation, and not run yet because the scheduler
// runs on its own timer) used to drag the clock BACK to it; the scheduler then never ran again
// (World::nextupdate was in the future) and the clock stuck in the past. The Godot playthrough hit
// it: setting fast speed right after a new agent froze the world on the 3rd of March.
//
//   uplink --smoketest=fastclock
//
// Schedules an overdue event, switches to megafast, and checks the clock only moves forward and
// the event still runs.

#include <stdio.h>
#include <string>

#include "game/game.h"
#include "world/world.h"
#include "world/date.h"
#include "world/scheduler/notificationevent.h"

#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [600]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

Date s_before;

const int kType = 9999;           // an unknown feature type: dropped when it runs

// Whether our event is still waiting (found by its type: a freed event's address can be reused).
bool Scheduled ()
{
    LList <UplinkEvent *> &events = game->GetWorld ()->scheduler.events;
    for ( int i = 0; i < events.Size (); ++i ) {
        NotificationEvent *ne = dynamic_cast<NotificationEvent *> ( events.GetData ( i ) );
        if ( ne && ne->GetTYPE () == kType ) return true;
    }
    return false;
}

int Stage ( int stage, std::string &, std::string &error )
{
    World *w = game->GetWorld ();
    if ( stage == 0 ) {
        s_before.SetDate ( &w->date );
        NotificationEvent *ev = new NotificationEvent ();
        ev->SetTYPE ( kType );
        Date overdue;
        overdue.SetDate ( &w->date );
        overdue.AdvanceDay ( -3 );
        ev->SetRunDate ( &overdue );
        w->scheduler.ScheduleEvent ( ev );
        FAILIF ( !Scheduled (), "the event was not scheduled" );
        Date *next = w->scheduler.GetDateOfNextEvent ();
        FAILIF ( !next || !next->Before ( &w->date ), "the scheduler has no overdue event first" );
        game->SetGameSpeed ( GAMESPEED_MEGAFAST );
        return 1500;                                     // several clock steps (one per 150 ms)
    }
    if ( stage == 1 ) {
        Date now;
        now.SetDate ( &w->date );
        game->SetGameSpeed ( GAMESPEED_NORMAL );
        FAILIF ( now.Before ( &s_before ), "the clock went back from %s to %s", std::string ( s_before.GetLongString () ).c_str (), std::string ( now.GetLongString () ).c_str () );
        FAILIF ( !now.After ( &s_before ), "megafast did not move the clock (%s)", std::string ( now.GetLongString () ).c_str () );
        FAILIF ( Scheduled (), "the overdue event never ran" );
        RiSmokeLog ( "fastclock: %s -> %s at megafast, overdue event ran", std::string ( s_before.GetLongString () ).c_str (), std::string ( now.GetLongString () ).c_str () );
        return 0;
    }
    return 0;
}

const RiSmokeMode kMode = { "fastclock", Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
