// ReImagined (D2-c/B6): in-game checks for the smoke test's "missions" mode
// (reimagined/smoketest/smoketest.cpp). Runs on a freshly registered agent.

#include <stdio.h>
#include <string.h>

#include <string>

#include "app/globals.h"

#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/localization/localization.h"
#include "reimagined/missions/missiondata.h"
#include "reimagined/missions/missionhooks.h"
#include "reimagined/missions/missionregistry.h"
#include "reimagined/missions/missionsmoke.h"
#include "reimagined/missions/missiontwists.h"

#include "mmgr.h"

static int s_events [8];
static bool s_observing = false;

static void Observe ( const RiMissionEventInfo &e, void * )
{
    if ( s_observing && e.event >= 0 && e.event < 8 ) s_events [e.event]++;
}
static RiMissionObserverRegistrar s_obs ( "smoke.missions", Observe, NULL );

#define FAIL(...) do { char b_ [512]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return false; } while ( 0 )

// Locale-independent: the same text the twists code writes.
static std::string PartPrefix ( int part, int of )
{
    char b [64];
    UtFormat ( b, sizeof ( b ), UT ( "missions.b6.chain.prefix", "Part {1} of {2}: " ), UtArg ( part ), UtArg ( of ) );
    return b;
}

static bool StartsWith ( const char *s, const std::string &prefix ) { return strncmp ( s, prefix.c_str (), prefix.size () ) == 0; }

// Some contracts need things a given employer or world may lack (a public
// server, an unlisted LAN): try many employers so the check doesn't depend on
// the random world.
static Mission *GenerateAny ( const char *entry, Company *preferred )
{
    for ( int i = 0; i < 40; ++i ) {
        Company *c = ( i < 5 ) ? preferred : WorldGenerator::GetRandomCompany ();
        if ( !c || strcmp ( c->name, "Uplink" ) == 0 ) continue;
        Mission *m = RiMissionGenerateEntry ( entry, c );
        if ( m ) return m;
    }
    return NULL;
}

static bool TakeFromBBS ( Mission *m )
{
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
    for ( int i = 0; i < cu->missions.Size (); ++i )
        if ( cu->missions.GetData ( i ) == m ) {
            cu->missions.RemoveData ( i );
            game->GetWorld ()->GetPlayer ()->GiveMission ( m );
            return true;
        }
    return false;
}

static int PlayerIndex ( Mission *m )
{
    LList <Mission *> &l = game->GetWorld ()->GetPlayer ()->missions;
    for ( int i = 0; i < l.Size (); ++i ) if ( l.GetData ( i ) == m ) return i;
    return -1;
}

// Completes a player mission the way Person::Update does after a mail.
static bool Complete ( Mission *m, const char *bodyextra )
{
    Message *msg = new Message ();
    msg->SetTo ( m->contact );
    msg->SetFrom ( (char *) "PLAYER" );
    msg->SetSubject ( (char *) "done" );
    std::string body = std::string ( m->description ) + "\n" + ( bodyextra ? bodyextra : "" );
    msg->SetBody ( (char *) body.c_str () );
    bool ok = MissionGenerator::IsMissionComplete ( m, game->GetWorld ()->GetPlayer (), msg );
    delete msg;
    if ( ok ) {
        int i = PlayerIndex ( m );
        if ( i >= 0 ) game->GetWorld ()->GetPlayer ()->missions.RemoveData ( i );
        delete m;
    }
    return ok;
}

bool RiMissionSmokeRun ( std::string &log, std::string &error )
{
    char line [256];
    memset ( s_events, 0, sizeof ( s_events ) );
    s_observing = true;

    if ( RiMissionDataLoad () < 8 ) FAIL ( "only %d mission entries loaded", RiMissionDataLoad () );
    if ( !RiMissionTwistsEnabled () ) FAIL ( "B6 is off for a new profile" );
    Player *player = game->GetWorld ()->GetPlayer ();

    // 1. Random contracts across all ratings.
    int made = 0, oldrating = player->rating.uplinkrating;
    for ( int r = 0; r < RI_MISSION_RATINGS; ++r ) {
        player->rating.uplinkrating = r;
        for ( int i = 0; i < 6; ++i ) if ( MissionGenerator::GenerateMission () ) ++made;
    }
    player->rating.uplinkrating = oldrating;
    if ( made < 40 ) FAIL ( "only %d of %d random contracts were generated", made, RI_MISSION_RATINGS * 6 );
    snprintf ( line, sizeof ( line ), "%d random contracts, %d tracked, %d chains open. ", made, RiMissionTrackedCount (), RiMissionChainCount () );
    log += line;

    Company *employer = NULL;
    for ( int i = 0; i < 20 && !employer; ++i ) {
        Company *c = WorldGenerator::GetRandomCompany ();
        if ( c && strcmp ( c->name, "Uplink" ) != 0 ) employer = c;
    }
    if ( !employer ) FAIL ( "no employer" );

    // 2. Investigation: the trail exists, the time limit starts on acceptance, the name completes it.
    Mission *inv = NULL;
    inv = GenerateAny ( "investigation", employer );
    if ( !inv ) FAIL ( "no investigation contract could be generated" );
    if ( inv->TYPE != MISSION_TRACEUSER || inv->links.Size () < 1 ) FAIL ( "investigation contract has type %d, %d links", inv->TYPE, inv->links.Size () );
    Computer *hacked = NULL;
    {
        VLocation *vl = game->GetWorld ()->GetVLocation ( inv->links.GetData ( 0 ) );
        hacked = vl ? vl->GetComputer () : NULL;
    }
    if ( !hacked ) FAIL ( "investigation target is not a computer" );
    bool trail = false;
    for ( int i = 0; i < hacked->logbank.logs.Size (); ++i )
        if ( hacked->logbank.logs.ValidIndex ( i ) && strcmp ( hacked->logbank.logs.GetData ( i )->fromname, inv->completionA ) == 0 ) trail = true;
    if ( !trail ) FAIL ( "no log by %s on %s", inv->completionA.c_str (), hacked->name.c_str () );		// ReImagined: RiString
    std::string hacker = inv->completionA.str ();
    if ( !TakeFromBBS ( inv ) ) FAIL ( "investigation contract was not on the BBS" );
    RiMissionsUpdate ();
    if ( !inv->GetDueDate () ) FAIL ( "investigation contract got no deadline on acceptance" );
    if ( !Complete ( inv, hacker.c_str () ) ) FAIL ( "naming the hacker did not complete the investigation" );
    log += "investigation OK. ";

    // 3. Timed contract that runs out.
    Mission *timed = NULL;
    timed = GenerateAny ( "stealfile", employer );
    if ( !timed ) FAIL ( "no steal-file contract" );
    RiMissionMakeTimed ( timed, "stealfile", 2, 1.5 );
    if ( !StartsWith ( timed->description, UT ( "missions.b6.timed.prefix", "URGENT: " ) ) ) FAIL ( "timed description is '%s'", timed->description.c_str () );		// ReImagined: RiString
    if ( !TakeFromBBS ( timed ) ) FAIL ( "timed contract was not on the BBS" );
    RiMissionsUpdate ();
    if ( !timed->GetDueDate () ) FAIL ( "timed contract got no deadline" );
    int failedBefore = s_events [RI_MISSION_FAILED];
    game->GetWorld ()->date.AdvanceHour ( 3 );
    RiMissionsUpdate ();
    if ( PlayerIndex ( timed ) >= 0 ) FAIL ( "expired contract is still in the mission list" );
    if ( s_events [RI_MISSION_FAILED] != failedBefore + 1 ) FAIL ( "no FAILED event for the expired contract" );
    log += "time limit OK. ";

    // 4. Chain: stage 1 completes, stage 2 arrives by mail and stays open for the save/load check.
    const RiMissionChainDef *def = RiMissionGetTables ().FindChain ( "takedown" );
    if ( !def ) FAIL ( "chain 'takedown' missing from base data" );
    Mission *s1 = NULL;
    for ( int i = 0; i < 10 && !s1; ++i ) s1 = RiMissionStartChain ( *def, employer, 1.0 );
    if ( !s1 ) FAIL ( "could not start a takedown chain" );
    if ( !StartsWith ( s1->description, PartPrefix ( 1, 2 ) ) ) FAIL ( "chain description is '%s'", s1->description.c_str () );		// ReImagined: RiString
    if ( !TakeFromBBS ( s1 ) ) FAIL ( "chain stage 1 was not on the BBS" );
    int chains = RiMissionChainCount ();
    {
        Message done;
        done.SetTo ( s1->contact );
        done.SetFrom ( (char *) "PLAYER" );
        done.SetSubject ( (char *) "done" );
        done.SetBody ( s1->description );
        MissionGenerator::MissionCompleted ( s1, player, &done );
    }
    int i1 = PlayerIndex ( s1 );
    if ( i1 >= 0 ) player->missions.RemoveData ( i1 );
    delete s1;
    RiMissionsUpdate ();
    Mission *s2 = NULL;
    for ( int i = 0; i < player->missions.Size (); ++i )
        if ( StartsWith ( player->missions.GetData ( i )->description, PartPrefix ( 2, 2 ) ) ) s2 = player->missions.GetData ( i );
    if ( !s2 ) FAIL ( "chain stage 2 was not handed to the player" );
    if ( RiMissionChainCount () != chains ) FAIL ( "chain count changed from %d to %d while stage 2 is open", chains, RiMissionChainCount () );
    if ( s_events [RI_MISSION_STAGE_ISSUED] < 1 ) FAIL ( "no STAGE_ISSUED event" );
    log += "chain stage 2 issued. ";

    // 5. B8: DNS contracts. Host-name-only briefings carry no link; zone edits complete after the record changes.
    Mission *byname = NULL;
    byname = GenerateAny ( "dns_steal", employer );
    if ( !byname ) FAIL ( "no dns_steal contract" );
    if ( byname->links.Size () != 0 ) FAIL ( "dns_steal contract hands out %d links", byname->links.Size () );
    if ( !byname->GetFullDetails () || strstr ( byname->GetFullDetails (), byname->completionA ) ) FAIL ( "dns_steal briefing shows the target address" );
    Mission *lan = NULL;
    lan = GenerateAny ( "dns_lan", employer );
    if ( !lan ) FAIL ( "no dns_lan contract" );
    if ( lan->links.Size () != 0 ) FAIL ( "dns_lan contract hands out %d links", lan->links.Size () );
    const char *zonekinds [2] = { "dns_redirect", "dns_blackout" };
    for ( int z = 0; z < 2; ++z ) {
        Mission *dm = NULL;
        dm = GenerateAny ( zonekinds [z], employer );
        if ( !dm ) FAIL ( "no %s contract", zonekinds [z] );
        if ( !TakeFromBBS ( dm ) ) FAIL ( "%s contract was not on the BBS", zonekinds [z] );
        if ( Complete ( dm, "" ) ) FAIL ( "%s completed before the record was changed", zonekinds [z] );
        Computer *root = game->GetWorld ()->GetComputer ( dm->completionA );
        Record *rec = NULL;
        for ( int i = 0; root && i < root->recordbank.records.Size () && !rec; ++i ) {
            Record *r = root->recordbank.records.GetData ( i );
            char *n = r ? r->GetField ( (char *) RECORDBANK_NAME ) : NULL;
            if ( n && strcmp ( n, dm->completionB ) == 0 ) rec = r;
        }
        if ( !rec ) FAIL ( "%s: host %s not found on %s", zonekinds [z], dm->completionB.c_str (), dm->completionA.c_str () );		// ReImagined: RiString
        rec->ChangeField ( (char *) "Address", z == 0 ? dm->completionC.c_str () : "0.0.0.0" );
        if ( !Complete ( dm, "" ) ) FAIL ( "%s did not complete after the record was changed", zonekinds [z] );
    }
    log += "DNS contracts OK. ";

    s_observing = false;
    return true;
}

bool RiMissionSmokeCheckAfterLoad ( std::string &error )
{
    if ( RiMissionChainCount () < 1 ) FAIL ( "open chain lost across save/load" );
    Player *player = game->GetWorld ()->GetPlayer ();
    Mission *s2 = NULL;
    for ( int i = 0; i < player->missions.Size (); ++i )
        if ( StartsWith ( player->missions.GetData ( i )->description, PartPrefix ( 2, 2 ) ) ) s2 = player->missions.GetData ( i );
    if ( !s2 ) FAIL ( "chain stage 2 missing after load" );
    if ( RiMissionTrackedCount () < 1 ) FAIL ( "no tracked contracts after load" );
    if ( !RiMissionTwistsEnabled () ) FAIL ( "B6 flag lost across save/load" );
    return true;
}
