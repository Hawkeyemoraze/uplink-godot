// ReImagined: the local Status screen (StatusInterface, "AGENT STATUS") as a command
// (docs/reimagined/COMMANDS.md). The Godot Status app (godot/project/apps/status) shows it.
//   agent.status   what the screen shows: the Uplink grade and rating, the Neuromancer rating, the
//                  criminal record's convictions, the background and the special-mission awards
// Read from the same fields and accessors StatusInterface::Create reads. Smoke mode "cmdstatus".

#include <stdio.h>
#include <string>

#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/rating.h"
#include "world/computer/recordbank.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/recordgenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/opening/opening.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

const int kAwards = 16;     // StatusInterface::Create checks special missions 0..15

bool Cmd_AgentStatus ( const RiJson &, RiCmdReply &reply )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    Rating &r = p->rating;

    RiJson uplink = RiJson::Object ();
    uplink.Set ( "grade", RiJson::Num ( NUM_UPLINKRATINGS - r.uplinkrating ) )       // "GRADE n UPLINK AGENT"
          .Set ( "rating", RiJson::Num ( r.uplinkrating ) )
          .Set ( "name", RiJson::Str ( Str ( r.GetUplinkRating () ) ) )
          .Set ( "score", RiJson::Num ( r.uplinkscore ) );
    RiJson neuro = RiJson::Object ();
    neuro.Set ( "rating", RiJson::Num ( r.neuromancerrating ) )
         .Set ( "name", RiJson::Str ( Str ( r.GetNeuromancerRating () ) ) )
         .Set ( "score", RiJson::Num ( r.neuromancerscore ) );

    // the screen shows the "Convictions" field of the player's criminal record, "None" without one
    Record *rec = RecordGenerator::GetCriminal ( "PLAYER" );
    const char *conv = rec ? rec->GetField ( "Convictions" ) : NULL;
    RiJson criminal = RiJson::Object ();
    criminal.Set ( "record", RiJson::Bool ( rec != NULL ) ).Set ( "convictions", RiJson::Str ( conv ? conv : "None" ) );

    RiJson awards = RiJson::Array ();
    for ( int i = 0; i < kAwards; ++i )
        if ( game->GetWorld ()->plotgenerator.PlayerCompletedSpecialMission ( i ) )
            awards.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) )
                                           .Set ( "title", RiJson::Str ( Str ( PlotGenerator::SpecialMissionTitle ( i ) ) ) )
                                           .Set ( "description", RiJson::Str ( Str ( PlotGenerator::SpecialMissionDescription ( i ) ) ) ) );

    reply.result.Set ( "handle", RiJson::Str ( p->handle.c_str () ) )
                .Set ( "uplink", uplink ).Set ( "neuromancer", neuro )
                .Set ( "credit_rating", RiJson::Num ( r.creditrating ) )
                .Set ( "criminal", criminal )
                .Set ( "background", RiJson::Str ( RiOpeningBackgroundTitle () ) )
                .Set ( "awards", awards );
    return true;
}

}   // namespace

RI_REGISTER_COMMAND ( "agent.status", Cmd_AgentStatus, "", RI_CMD_NEEDS_GAME,
                      "The Status screen: uplink {grade, rating, name, score}, neuromancer {rating, name, score}, credit_rating, criminal {record, convictions}, background, awards [{index, title, description}]" );
