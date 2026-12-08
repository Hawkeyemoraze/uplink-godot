// ReImagined: the Uplink mission board as commands (docs/reimagined/COMMANDS.md):
// missions.available lists the contracts on the BBS, mission.accept takes one the way the
// BBS screen's Accept button does (BBSScreenInterface::AcceptClick), bbs.changed reports the
// board growing or shrinking. Smoke mode "cmdbbs".

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/rating.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/core/hooks.h"
#include "reimagined/missions/hubs.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

CompanyUplink *Board ()
{
    if ( !RiCmdInSession () ) return NULL;
    return (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
}

const char *HubName ( int hub ) { return hub == RI_HUB_BLACK ? "black_market" : "legal"; }

// The hubs the agent can see: the legal board always, the black market once its address arrived.
bool HubOpen ( int hub ) { return hub != RI_HUB_BLACK || !RiHubsEnabled () || RiBlackMarketUnlocked (); }

// Why the Accept button would refuse it, "" if it would not. Same order as AcceptClick; a contract
// the agent's rating cannot read (minuplinkrating) cannot be selected on the screen at all.
std::string Refusal ( Mission *m, Player *p )
{
    if ( !HubOpen ( RiMissionHub ( m ) ) ) return "locked";
    if ( p->rating.uplinkrating < m->minuplinkrating ) return "hidden";
    if ( m->acceptrating == -1 ) return "contact_employer";
    if ( m->TYPE == MISSION_TRACEUSER && m->completionA.str () == "PLAYER" ) return "refused";
    if ( p->rating.uplinkrating < m->acceptrating ) return "rating_too_low";
    return "";
}

RiJson MissionJson ( CompanyUplink *cu, int i, Player *p )
{
    Mission *m = cu->missions.GetData ( i );
    bool readable = p->rating.uplinkrating >= m->minuplinkrating;
    std::string why = Refusal ( m, p );
    RiJson j = RiJson::Object ();
    j.Set ( "index", RiJson::Num ( i ) ).Set ( "hub", RiJson::Str ( HubName ( RiMissionHub ( m ) ) ) )
     .Set ( "employer", RiJson::Str ( m->employer.str () ) ).Set ( "pay", RiJson::Num ( m->payment ) )
     .Set ( "difficulty", RiJson::Num ( m->difficulty ) )
     .Set ( "min_rating", RiJson::Num ( m->minuplinkrating ) ).Set ( "accept_rating", RiJson::Num ( m->acceptrating ) )
     .Set ( "readable", RiJson::Bool ( readable ) )
     .Set ( "description", RiJson::Str ( readable ? m->description.str () : std::string () ) )
     .Set ( "can_accept", RiJson::Bool ( why.empty () ) );
    // the plot's special missions use 99 (nobody auto-accepts them): no rating has that name
    if ( m->acceptrating >= 0 && m->acceptrating < NUM_UPLINKRATINGS )
        j.Set ( "accept_rating_name", RiJson::Str ( Rating::GetUplinkRatingString ( m->acceptrating ) ) );
    if ( m->minuplinkrating >= 0 && m->minuplinkrating < NUM_UPLINKRATINGS )
        j.Set ( "min_rating_name", RiJson::Str ( Rating::GetUplinkRatingString ( m->minuplinkrating ) ) );
    if ( readable ) {
        // what the BBS screen shows for the selected contract before Accept, and the computer it is about
        // (completionA is an ip for the computer missions; a name or empty for the others)
        j.Set ( "details", RiJson::Str ( m->GetDetails () ? std::string ( m->GetDetails () ) : std::string () ) );
        std::string a = m->completionA.str ();
        VLocation *vl = a.empty () ? NULL : game->GetWorld ()->GetVLocation ( (char *) a.c_str () );
        Computer *target = vl ? vl->GetComputer () : NULL;
        if ( target ) j.Set ( "target", RiJson::Str ( target->name.str () ) );
    }
    if ( !why.empty () ) j.Set ( "why", RiJson::Str ( why ) );
    return j;
}

bool Cmd_MissionsAvailable ( const RiJson &args, RiCmdReply &reply )
{
    CompanyUplink *cu = Board ();
    Player *p = ThePlayer ();
    if ( !cu || !p ) return reply.Fail ( "no_game", "no agent" );
    std::string want = args.GetString ( "hub", "all" );
    if ( want != "all" && want != "legal" && want != "black_market" ) return reply.Fail ( "bad_args", "hub is all, legal or black_market" );
    RiJson list = RiJson::Array ();
    for ( int i = 0; i < cu->missions.Size (); ++i ) {
        Mission *m = cu->missions.ValidIndex ( i ) ? cu->missions.GetData ( i ) : NULL;
        if ( !m ) continue;
        int hub = RiMissionHub ( m );
        if ( !HubOpen ( hub ) ) continue;
        if ( want != "all" && want != HubName ( hub ) ) continue;
        list.Push ( MissionJson ( cu, i, p ) );
    }
    reply.result.Set ( "rating", RiJson::Num ( p->rating.uplinkrating ) ).Set ( "hubs", RiJson::Bool ( RiHubsEnabled () ) )
                .Set ( "black_market", RiJson::Bool ( RiHubsEnabled () && RiBlackMarketUnlocked () ) ).Set ( "items", list );
    return true;
}
RI_REGISTER_COMMAND ( "missions.available", Cmd_MissionsAvailable, "hub:string?", RI_CMD_NEEDS_GAME,
                      "Contracts on the Uplink BBS: index, hub, employer, pay, difficulty, min_rating(_name), accept_rating(_name), readable, description, can_accept, why; readable ones also details, target" );

bool Cmd_MissionAccept ( const RiJson &args, RiCmdReply &reply )
{
    CompanyUplink *cu = Board ();
    Player *p = ThePlayer ();
    if ( !cu || !p ) return reply.Fail ( "no_game", "no agent" );
    int index = args.GetInt ( "index", -1 );
    Mission *m = cu->missions.ValidIndex ( index ) ? cu->missions.GetData ( index ) : NULL;
    if ( !m || !HubOpen ( RiMissionHub ( m ) ) ) return reply.Fail ( "no_mission", "no contract at that index (see missions.available)" );
    std::string why = Refusal ( m, p );
    if ( why == "hidden" )           return reply.Fail ( why.c_str (), "your Uplink rating is too low to read this contract" );
    if ( why == "contact_employer" ) return reply.Fail ( why.c_str (), "this mission cannot be auto-accepted; contact the employer" );
    if ( why == "refused" )          return reply.Fail ( why.c_str (), "the employer does not allow you to accept this mission" );
    if ( why == "rating_too_low" )   return reply.Fail ( why.c_str (), "your Uplink rating is too low to auto-accept this mission" );
    if ( !why.empty () )             return reply.Fail ( why.c_str (), "not available" );
    std::string employer = m->employer.str (), description = m->description.str ();
    int pay = m->payment;
    p->GiveMission ( m );
    cu->missions.RemoveData ( index );
    reply.result.Set ( "accepted", RiJson::Bool ( true ) ).Set ( "employer", RiJson::Str ( employer ) ).Set ( "pay", RiJson::Num ( pay ) )
                .Set ( "description", RiJson::Str ( description ) ).Set ( "mission_index", RiJson::Num ( p->missions.Size () - 1 ) );
    return true;
}
RI_REGISTER_COMMAND ( "mission.accept", Cmd_MissionAccept, "index:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Take a BBS contract as the Accept button does; it moves to missions.list (index from missions.available)" );

// ---- bbs.changed ----

int s_lastCount = -1;
std::string s_lastHandle;

void Bbs_Tick ()
{
    CompanyUplink *cu = Board ();
    Player *p = ThePlayer ();
    if ( !cu || !p ) { s_lastCount = -1; return; }
    std::string handle = p->handle.str ();
    int count = cu->missions.Size ();
    if ( s_lastCount >= 0 && handle == s_lastHandle && count != s_lastCount )
        RiEventEmit ( "bbs.changed", RiJson::Object ().Set ( "count", RiJson::Num ( count ) ).Set ( "change", RiJson::Num ( count - s_lastCount ) ) );
    s_lastCount = count;
    s_lastHandle = handle;
}
RI_REGISTER_TICK ( Bbs_Tick );

// ---- smoke "cmdbbs" ----
// Forces three contracts onto the legal board (accept rating 0, -1 and 99, past the last rating, as
// the Revelation special missions have) and one the agent cannot read, then checks the listing,
// every refusal, an accept and the events.

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
RiJson Accept ( int index ) { return RiCmdRun ( "mission.accept", RiJson::Object ().Set ( "index", RiJson::Num ( index ) ) ); }

int s_phase = 0;
long long s_cursor = 0;
Mission *s_ok = NULL, *s_contact = NULL, *s_high = NULL, *s_hidden = NULL;

int IndexOf ( CompanyUplink *cu, Mission *m )
{
    for ( int i = 0; i < cu->missions.Size (); ++i ) if ( cu->missions.ValidIndex ( i ) && cu->missions.GetData ( i ) == m ) return i;
    return -1;
}

const RiJson *Item ( const RiJson &list, int index )
{
    const RiJson *items = Res ( list ).Get ( "items" );
    for ( size_t i = 0; items && i < items->items.size (); ++i ) if ( items->items [i].GetInt ( "index", -1 ) == index ) return &items->items [i];
    return NULL;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    CompanyUplink *cu = Board ();
    Player *p = ThePlayer ();
    FAILIF ( !cu || !p, "no game" );
    switch ( s_phase ) {
    case 0: {
        // Four fresh legal contracts the agent can read except the last; generation may fail, so retry.
        Mission *made [4] = { NULL, NULL, NULL, NULL };
        for ( int k = 0, n = 0; k < 40 && n < 4; ++k ) {
            Mission *m = MissionGenerator::GenerateMission ( MISSION_STEALFILE );
            if ( !m || IndexOf ( cu, m ) < 0 ) continue;
            RiMissionSetHub ( m, RI_HUB_LEGAL );
            made [n++] = m;
        }
        FAILIF ( !made [3], "could not post four contracts on the BBS" );
        s_ok = made [0]; s_contact = made [1]; s_high = made [2]; s_hidden = made [3];
        int r = p->rating.uplinkrating;
        s_ok->minuplinkrating = 0;      s_ok->acceptrating = 0;
        s_contact->minuplinkrating = 0; s_contact->acceptrating = -1;
        s_high->minuplinkrating = 0;    s_high->acceptrating = 99;     // the plot's special missions (missions.json)
        s_hidden->minuplinkrating = r + 1; s_hidden->acceptrating = r + 1;
        s_cursor = RiEventLastSeq ();
        s_phase = 1;
        return 500;
    }
    case 1: {
        RiJson list = RiCmdRun ( "missions.available", RiJson::Object ().Set ( "hub", RiJson::Str ( "legal" ) ) );
        FAILIF ( !list.GetBool ( "ok", false ), "missions.available: %s", W ( list ).c_str () );
        const RiJson *ok = Item ( list, IndexOf ( cu, s_ok ) ), *contact = Item ( list, IndexOf ( cu, s_contact ) );
        const RiJson *high = Item ( list, IndexOf ( cu, s_high ) ), *hidden = Item ( list, IndexOf ( cu, s_hidden ) );
        FAILIF ( !ok || !contact || !high || !hidden, "a forced contract is missing from missions.available" );
        FAILIF ( !ok->GetBool ( "can_accept", false ) || ok->GetString ( "employer", "" ) != s_ok->employer.str ()
                 || ok->GetInt ( "pay", -1 ) != s_ok->payment || ok->GetString ( "description", "" ) != s_ok->description.str (),
                 "acceptable contract listed wrong: %s", W ( *ok ).c_str () );
        FAILIF ( contact->GetString ( "why", "" ) != "contact_employer", "contact contract: %s", W ( *contact ).c_str () );
        FAILIF ( high->GetString ( "why", "" ) != "rating_too_low" || high->Has ( "accept_rating_name" ), "high contract: %s", W ( *high ).c_str () );
        FAILIF ( hidden->GetBool ( "readable", true ) || !hidden->GetString ( "description", "x" ).empty (), "unreadable contract shows its text: %s", W ( *hidden ).c_str () );
        FAILIF ( Code ( RiCmdRun ( "missions.available", RiJson::Object ().Set ( "hub", RiJson::Str ( "nope" ) ) ) ) != "bad_args", "bad hub not refused" );
        FAILIF ( Code ( Accept ( IndexOf ( cu, s_contact ) ) ) != "contact_employer", "contact contract accepted" );
        FAILIF ( Code ( Accept ( IndexOf ( cu, s_high ) ) ) != "rating_too_low", "high contract accepted" );
        FAILIF ( Code ( Accept ( IndexOf ( cu, s_hidden ) ) ) != "hidden", "unreadable contract accepted" );
        FAILIF ( Code ( Accept ( cu->missions.Size () + 5 ) ) != "no_mission", "bad index accepted" );
        int before = p->missions.Size (), board = cu->missions.Size ();
        RiJson acc = Accept ( IndexOf ( cu, s_ok ) );
        FAILIF ( !acc.GetBool ( "ok", false ) || Res ( acc ).GetInt ( "mission_index", -1 ) != before, "mission.accept: %s", W ( acc ).c_str () );
        FAILIF ( p->missions.Size () != before + 1 || p->missions.GetData ( before ) != s_ok, "the contract is not in the agent's missions" );
        FAILIF ( cu->missions.Size () != board - 1 || IndexOf ( cu, s_ok ) >= 0, "the contract is still on the board" );
        s_phase = 2;
        return 1000;
    }
    case 2: {
        RiJson ev = RiEventsSince ( s_cursor, 512 );
        int added = 0, changed = 0;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i ) {
            const RiJson &e = ev.Get ( "events" )->items [i];
            std::string t = e.GetString ( "type", "" );
            const RiJson *d = e.Get ( "data" );
            if ( t == "mission.added" && d && d->GetString ( "employer", "" ) == s_ok->employer.str () ) ++added;
            if ( t == "bbs.changed" ) ++changed;
        }
        FAILIF ( added != 1 || changed < 1, "events: %d mission.added for the contract, %d bbs.changed", added, changed );
        RiSmokeLog ( "cmdbbs: listed 4 forced contracts, refused 4, accepted one from %s (%d bbs.changed)", s_ok->employer.c_str (), changed );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdbbs", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
