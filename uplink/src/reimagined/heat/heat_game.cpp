// ReImagined: heat (F-HEAT), game side: hooks, daily upkeep, save block "HEAT.table".

#include <string.h>

#include <string>
#include <vector>

#include "app/globals.h"
#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/vlocation.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"

#include "reimagined/core/saveext.h"
#include "reimagined/heat/heat.h"
#include "reimagined/heat/heat_game.h"
#include "reimagined/world/worldstate.h"

#include "mmgr.h"

static bool IsPlayer ( Person *person )
{
    return person && game && game->GetWorld () && person == (Person *) game->GetWorld ()->GetPlayer ();
}

static bool HeatWorthy ( const char *company )
{
    // The player's own machines and the employer of last resort hold no grudges.
    return company && company [0] && strcmp ( company, "Uplink" ) != 0 && strcmp ( company, "Player" ) != 0;
}

void RiHeatOnComputerHacked ( Computer *comp, AccessLog *al )
{
    if ( !comp || !al || strcmp ( al->fromname, "PLAYER" ) != 0 || !HeatWorthy ( comp->companyname ) ) return;
    RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_CORP, comp->companyname ).c_str (), 8, "break-in noticed" );
}

void RiHeatOnCaughtHacking ( Person *person, Computer *comp )
{
    if ( !comp || !IsPlayer ( person ) || !HeatWorthy ( comp->companyname ) ) return;
    RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_CORP, comp->companyname ).c_str (), 15, "traced" );
    RiHeatAdd ( "feds", 5, "traced" );
}

void RiHeatOnMissionCompleted ( Mission *mission, Person *person )
{
    if ( !mission || !IsPlayer ( person ) ) return;

    // Missions that ruin a person (frame, remove user, trace a hacker) make an enemy of them.
    if ( mission->TYPE == MISSION_FRAMEUSER || mission->TYPE == MISSION_REMOVEUSER || mission->TYPE == MISSION_TRACEUSER ) {
        Person *victim = mission->completionA ? game->GetWorld ()->GetPerson ( mission->completionA ) : NULL;
        if ( victim && victim != person && victim->GetStatus () == PERSON_STATUS_NONE && victim->rating.uplinkrating > 0 )
            RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_AGENT, victim->name ).c_str (), 25, "mission harmed an agent" );
        return;
    }

    if ( !mission->completionA ) return;
    VLocation *vl = game->GetWorld ()->GetVLocation ( mission->completionA );
    Computer *target = vl ? game->GetWorld ()->GetComputer ( vl->computer ) : NULL;
    if ( target && HeatWorthy ( target->companyname ) && strcmp ( target->companyname, mission->employer ) != 0 )
        RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_CORP, target->companyname ).c_str (), 5, "mission against it" );
}

void RiHeatDaily ( double decayPerDay )
{
    RiHeatDecay ( decayPerDay );

    // B5: the companies that hold a grudge are at least that hot here.
    std::vector<std::string> grudges;
    RiWorldGrudges ( grudges, 5 );
    for ( size_t i = 0; i < grudges.size (); ++i ) {
        int heat = RiWorldCompanyHeat ( grudges [i].c_str () );
        if ( heat > 0 && HeatWorthy ( grudges [i].c_str () ) )
            RiHeatRaiseTo ( RiHeatKey ( RI_HEAT_KIND_CORP, grudges [i].c_str () ).c_str (), heat );
    }

    std::vector<RiHeatEntry> all;
    RiHeatTop ( -1, all );
    for ( size_t i = 0; i < all.size (); ++i ) {
        const char *key = all [i].key.c_str ();
        std::string name = RiHeatName ( key );
        if ( RiHeatKind ( key ) == RI_HEAT_KIND_CORP ) {
            if ( RiWorldCompanyIsDefunct ( name.c_str () ) ) RiHeatSet ( key, 0 );
        }
        else if ( RiHeatKind ( key ) == RI_HEAT_KIND_AGENT ) {
            Person *p = game->GetWorld ()->GetPerson ( (char *) name.c_str () );
            if ( !p || p->GetStatus () != PERSON_STATUS_NONE ) RiHeatSet ( key, 0 );
        }
    }
}

int RiHeatNotoriety ()
{
    int total = RiHeatTotal ();
    int world = RiWorldNotoriety ();
    return total > world ? total : world;
}

// ---- save block ---------------------------------------------------------------

static void Heat_Save  ( FILE *f )          { RiHeatSave ( f ); }
static bool Heat_Load  ( FILE *f, int )     { return RiHeatLoad ( f ); }
static void Heat_Reset ()                   { RiHeatClear (); }
static bool Heat_ShouldSave ()              { return RiHeatCount () > 0; }

static RiSaveExtRegistrar g_heatReg ( "HEAT.table", 1, Heat_Save, Heat_Load, Heat_Reset, Heat_ShouldSave );
