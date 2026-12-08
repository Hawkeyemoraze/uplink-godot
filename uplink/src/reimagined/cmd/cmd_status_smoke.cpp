// ReImagined: smoke mode "cmdstatus" for agent.status (cmd_status.cpp, docs/reimagined/COMMANDS.md).
// Reads the Status screen's facts, then forces a known Uplink rating, a conviction on the player's
// criminal record and a special-mission award, checks agent.status shows them, and that they are
// still there after the save / load round trip.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/recordbank.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/recordgenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return FAILV; } } while (0)

const char *CONVICTION = "Smoke test: unauthorised status check";
const int RATING = 5;
const int AWARD = SPECIALMISSION_MAIDENFLIGHT;

std::string W ( const RiJson &r ) { return RiJsonWrite ( r ).substr ( 0, 700 ); }

// Checks agent.status against the forced facts ("" when they match).
std::string CheckForced ()
{
    RiJson r = RiCmdRun ( "agent.status", RiJson::Object () );
    const RiJson *res = r.GetBool ( "ok", false ) ? r.Get ( "result" ) : NULL;
    if ( !res ) return "agent.status: " + W ( r );
    const RiJson *u = res->Get ( "uplink" );
    if ( !u || u->GetInt ( "rating", -1 ) != RATING || u->GetInt ( "grade", -1 ) != NUM_UPLINKRATINGS - RATING
         || u->GetString ( "name", "" ) != Rating::GetUplinkRatingString ( RATING ) )
        return "uplink rating not as forced: " + W ( r );
    const RiJson *c = res->Get ( "criminal" );
    if ( !c || !c->GetBool ( "record", false ) || c->GetString ( "convictions", "" ).find ( CONVICTION ) == std::string::npos )
        return "conviction not shown: " + W ( r );
    const RiJson *aw = res->Get ( "awards" );
    bool found = false;
    for ( size_t i = 0; aw && i < aw->items.size (); ++i )
        if ( aw->items [i].GetInt ( "index", -1 ) == AWARD && aw->items [i].GetString ( "title", "" ) == PlotGenerator::SpecialMissionTitle ( AWARD ) ) found = true;
    if ( !found ) return "award not shown: " + W ( r );
    return "";
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    const int FAILV = -1;
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );

    // as the screen shows it now
    RiJson r = RiCmdRun ( "agent.status", RiJson::Object () );
    FAILIF ( !r.GetBool ( "ok", false ), "agent.status: %s", W ( r ).c_str () );
    const RiJson *res = r.Get ( "result" );
    FAILIF ( res->GetString ( "handle", "" ) != p->handle.c_str (), "handle: %s", W ( r ).c_str () );
    FAILIF ( res->Get ( "uplink" )->GetInt ( "grade", -1 ) != NUM_UPLINKRATINGS - p->rating.uplinkrating
             || res->Get ( "uplink" )->GetString ( "name", "" ) != p->rating.GetUplinkRating (), "uplink: %s", W ( r ).c_str () );
    FAILIF ( res->Get ( "neuromancer" )->GetString ( "name", "" ) != p->rating.GetNeuromancerRating (), "neuromancer: %s", W ( r ).c_str () );
    FAILIF ( res->GetString ( "background", "" ).empty (), "no background: %s", W ( r ).c_str () );
    RiJson rr = RiCmdRun ( "agent.status", RiJson::Object ().Set ( "x", RiJson::Num ( 1 ) ) );
    FAILIF ( rr.GetBool ( "ok", true ), "agent.status with an unknown argument: %s", W ( rr ).c_str () );

    // force known facts
    p->rating.SetUplinkRating ( RATING );
    Record *rec = RecordGenerator::GetCriminal ( "PLAYER" );
    FAILIF ( !rec, "the player has no criminal record" );
    char field [] = "Convictions";
    rec->ChangeField ( field, CONVICTION );
    game->GetWorld ()->plotgenerator.specialmissionscompleted |= ( 1 << AWARD );
    std::string why = CheckForced ();
    FAILIF ( !why.empty (), "%s", why.c_str () );
    RiSmokeLog ( "cmdstatus: grade %d, conviction and award '%s' shown", NUM_UPLINKRATINGS - RATING, PlotGenerator::SpecialMissionTitle ( AWARD ) );
    return 0;
}

bool Smoke_AfterLoad ( std::string &error )
{
    error = CheckForced ();
    return error.empty ();
}

const RiSmokeMode kMode = { "cmdstatus", Smoke_Stage, Smoke_AfterLoad, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
