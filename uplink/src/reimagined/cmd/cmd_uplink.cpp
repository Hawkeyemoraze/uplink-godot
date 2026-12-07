// ReImagined: Uplink Internal Services commands for the sim/UI command layer
// (docs/reimagined/COMMANDS.md), for the Godot Uplink services (BBS) app.
//   news.list {max?}         the Uplink news board, newest first (CompanyUplink news)
//   uplink.rankings {max?}   the agent rankings screen: agents by Uplink score, the player's rank
// Missions on the BBS are missions.* (command-layer thread). Smoke mode "uplinkcmds".

#include <stdio.h>
#include <string.h>
#include <string>

#include "app/serialise.h"
#include "game/game.h"
#include "world/world.h"
#include "world/person.h"
#include "world/agent.h"
#include "world/player.h"
#include "world/rating.h"
#include "world/company/news.h"
#include "world/company/companyuplink.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !game || !game->IsRunning () || !game->GetWorld () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

CompanyUplink *Uplink ()
{
    return (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
}

std::string Str ( const char *s ) { return s ? s : ""; }

const char *StatusName ( int status )
{
    switch ( status ) {
        case PERSON_STATUS_NONE:   return "active";
        case PERSON_STATUS_INJAIL: return "in_jail";
        case PERSON_STATUS_DEAD:   return "deceased";
    }
    return "unknown";
}

bool Cmd_News ( const RiJson &args, RiCmdReply &reply )
{
    if ( !ThePlayer () ) return reply.Fail ( "no_game", "No agent is logged in." );
    CompanyUplink *cu = Uplink ();
    int max = args.GetInt ( "max", 50 );
    RiJson items = RiJson::Array ();
    int total = cu ? cu->news.Size () : 0;
    for ( int i = 0; cu && i < total && (int) items.items.size () < max; ++i ) {
        News *n = cu->GetNews ( i );
        if ( !n ) continue;
        items.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "date", RiJson::Str ( Str ( n->date.GetLongString () ) ) )
                     .Set ( "headline", RiJson::Str ( n->headline.str () ) ).Set ( "details", RiJson::Str ( Str ( n->GetDetails () ) ) )
                     .Set ( "type", RiJson::Num ( n->NEWSTYPE ) ) );
    }
    reply.result.Set ( "count", RiJson::Num ( total ) ).Set ( "items", items );
    return true;
}

// The rankings screen's order (RankingScreenInterface::Create): agents and the player, each
// inserted before the first one it scores at least as high as.
void Ranked ( LList <Agent *> &sorted )
{
    DArray <Person *> *all = game->GetWorld ()->people.ConvertToDArray ();
    for ( int ip = 0; ip < all->Size (); ++ip ) {
        if ( !all->ValidIndex ( ip ) ) continue;
        Person *p = all->GetData ( ip );
        if ( !p || ( p->GetOBJECTID () != OID_AGENT && p->GetOBJECTID () != OID_PLAYER ) ) continue;
        bool inserted = false;
        for ( int is = 0; is < sorted.Size (); ++is ) {
            if ( p->rating.uplinkscore >= sorted.GetData ( is )->rating.uplinkscore ) {
                sorted.PutDataAtIndex ( (Agent *) p, is );
                inserted = true;
                break;
            }
        }
        if ( !inserted ) sorted.PutDataAtEnd ( (Agent *) p );
    }
    delete all;
}

RiJson AgentJson ( Agent *a, int rank, bool isPlayer )
{
    return RiJson::Object ().Set ( "rank", RiJson::Num ( rank ) ).Set ( "handle", RiJson::Str ( a->handle.str () ) )
        .Set ( "score", RiJson::Num ( a->rating.uplinkscore ) ).Set ( "rating", RiJson::Num ( a->rating.uplinkrating ) )
        .Set ( "rating_name", RiJson::Str ( Str ( Rating::GetUplinkRatingString ( a->rating.uplinkrating ) ) ) )
        .Set ( "status", RiJson::Str ( StatusName ( a->GetStatus () ) ) ).Set ( "player", RiJson::Bool ( isPlayer ) );
}

bool Cmd_Rankings ( const RiJson &args, RiCmdReply &reply )
{
    Player *player = ThePlayer ();
    if ( !player ) return reply.Fail ( "no_game", "No agent is logged in." );
    int max = args.GetInt ( "max", 10 );
    LList <Agent *> sorted;
    Ranked ( sorted );
    RiJson items = RiJson::Array ();
    int playerRank = 0;
    for ( int i = 0; i < sorted.Size (); ++i ) {
        Agent *a = sorted.GetData ( i );
        bool isPlayer = a == (Agent *) player;
        if ( isPlayer ) playerRank = i + 1;
        if ( i < max ) items.Push ( AgentJson ( a, i + 1, isPlayer ) );
    }
    reply.result.Set ( "count", RiJson::Num ( sorted.Size () ) ).Set ( "items", items )
        .Set ( "player", AgentJson ( player, playerRank, true ) );
    return true;
}

RI_REGISTER_COMMAND ( "news.list", Cmd_News, "max:int?", RI_CMD_NEEDS_GAME, "The Uplink news board, newest first (default 50)" );
RI_REGISTER_COMMAND ( "uplink.rankings", Cmd_Rankings, "max:int?", RI_CMD_NEEDS_GAME, "Agent rankings by Uplink score (default top 10) and the player's rank" );

// ---- smoke mode "uplinkcmds" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    if ( stage != 0 ) return 0;

    // news: a story added now is on top, with its headline and text
    News *n = new News ();
    char headline [] = "Smoke test headline";
    char details [] = "Smoke test story.";
    n->SetHeadline ( headline );
    n->SetDetails ( details );
    Uplink ()->CreateNews ( n );
    RiJson news = RiCmdRun ( "news.list", RiJson::Object ().Set ( "max", RiJson::Num ( 5 ) ) );
    FAILIF ( !news.GetBool ( "ok", false ), "news.list: %s", RiJsonWrite ( news ).c_str () );
    const RiJson *items = news.Get ( "result" )->Get ( "items" );
    FAILIF ( !items || items->items.empty () || items->items.size () > 5, "news items: %s", RiJsonWrite ( news ).c_str () );
    FAILIF ( items->items [0].GetString ( "headline", "" ) != headline || items->items [0].GetString ( "details", "" ) != details
             || items->items [0].GetString ( "date", "" ).empty (), "newest story not first: %s", RiJsonWrite ( items->items [0] ).c_str () );

    // rankings: sorted by score, the player is in it at the rank the list gives
    RiJson rk = RiCmdRun ( "uplink.rankings", RiJson::Object ().Set ( "max", RiJson::Num ( 1000 ) ) );
    FAILIF ( !rk.GetBool ( "ok", false ), "uplink.rankings: %s", RiJsonWrite ( rk ).c_str () );
    const RiJson *res = rk.Get ( "result" );
    const RiJson *list = res->Get ( "items" );
    FAILIF ( !list || list->items.size () < 2, "too few agents: %s", RiJsonWrite ( rk ).c_str () );
    int playerRank = res->Get ( "player" )->GetInt ( "rank", 0 );
    FAILIF ( playerRank < 1 || playerRank > (int) list->items.size (), "player rank %d", playerRank );
    const RiJson &me = list->items [playerRank - 1];
    FAILIF ( !me.GetBool ( "player", false ) || me.GetString ( "handle", "" ) != p->handle, "player row: %s", RiJsonWrite ( me ).c_str () );
    for ( size_t i = 1; i < list->items.size (); ++i )
        FAILIF ( list->items [i].GetInt ( "score", 0 ) > list->items [i - 1].GetInt ( "score", 0 ), "not sorted at %d", (int) i );

    // a better score moves the player to the top
    int was = p->rating.uplinkscore;
    p->rating.uplinkscore = list->items [0].GetInt ( "score", 0 ) + 1000;
    RiJson top = RiCmdRun ( "uplink.rankings", RiJson::Object () );
    int topRank = top.Get ( "result" )->Get ( "player" )->GetInt ( "rank", 0 );
    p->rating.uplinkscore = was;
    FAILIF ( topRank != 1, "player with the best score is rank %d", topRank );
    RiSmokeLog ( "uplinkcmds: %d news, %d agents, player rank %d", news.Get ( "result" )->GetInt ( "count", 0 ), (int) list->items.size (), playerRank );
    return 0;
}

const RiSmokeMode kMode = { "uplinkcmds", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
