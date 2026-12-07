// ReImagined (C1): the bounty contract. See bountymission.h.

#include <stdio.h>
#include <string.h>

#include <string>

#include "app/globals.h"
#include "app/miscutils.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/localization/localization.h"
#include "reimagined/missions/missiondata.h"
#include "reimagined/missions/missionregistry.h"
#include "reimagined/missions/missiontwists.h"
#include "reimagined/defense/bountymission.h"

#include "mmgr.h"

static CompanyUplink *Uplink ()
{
    return (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
}

static bool IsBounty ( Mission *m, const char *company )
{
    return m && m->TYPE == MISSION_RI_C1_BOUNTY && company && strcmp ( m->employer, company ) == 0;
}

static Mission *Build ( Company *employer )
{
    Player *player = game->GetWorld ()->GetPlayer ();
    int payment = 4000 + 500 * player->rating.uplinkrating;

    char contact [SIZE_PERSON_NAME];
    UplinkSnprintf ( contact, sizeof ( contact ), "internal@%s.net", employer->name.c_str () );		// ReImagined: RiString

    char description [128], details [512], full [1024];
    UtFormat ( description, sizeof ( description ), UT ( "reimagined.c1.bounty_description", "Find the agent who attacked {1}" ), employer->name );
    UtFormat ( details, sizeof ( details ),
               UT ( "reimagined.c1.bounty_details", "Payment for this job is {1} credits.\nOur systems were attacked by an Uplink agent. We want to know where that agent lives.\n\n" ),
               UtArg ( payment ) );
    UtFormat ( full, sizeof ( full ),
               UT ( "reimagined.c1.bounty_full", "An agent using the handle '{1}' has attacked systems belonging to {2}.\n\nFollow the logs the agent left on our systems back to the agent's own gateway and send us its address.\n\nMail {3} when the job is done.\n\nEND" ),
               player->handle, employer->name, contact );

    Mission *m = new Mission ();
    m->SetTYPE         ( MISSION_RI_C1_BOUNTY );
    m->SetCompletion   ( (char *) "PLAYER", NULL, NULL, NULL, NULL );
    m->SetEmployer     ( employer->name );
    m->SetContact      ( contact );
    m->SetPayment      ( payment, (int) ( payment * 1.1 ) );
    m->SetDifficulty   ( 6 );
    m->SetMinRating    ( 2 );
    m->SetAcceptRating ( 2 );
    RiMissionSetDescription ( m, description );
    m->SetDetails      ( details );
    m->SetFullDetails  ( full );
    m->SetWhySoMuchMoney  ( UT ( "reimagined.c1.bounty_why", "This agent cost us a great deal more than that." ) );
    m->SetHowSecure       ( UT ( "reimagined.c1.bounty_secure", "An agent's gateway. Nobody knows until they find it." ) );
    m->SetWhoIsTheTarget  ( UT ( "reimagined.c1.bounty_who", "A freelance agent, like you." ) );
    return m;
}

Mission *RiDefenseBountyPost ( const char *company )
{
    Company *employer = company ? game->GetWorld ()->GetCompany ( (char *) company ) : NULL;
    CompanyUplink *cu = Uplink ();
    if ( !employer || !cu ) return NULL;
    RiDefenseBountyWithdraw ( company );            // never two bounties from one company
    Mission *m = Build ( employer );
    cu->CreateMission ( m );
    return m;
}

int RiDefenseBountyState ( const char *company )
{
    LList <Mission *> &mine = game->GetWorld ()->GetPlayer ()->missions;
    for ( int i = 0; i < mine.Size (); ++i )
        if ( mine.ValidIndex ( i ) && IsBounty ( mine.GetData ( i ), company ) ) return RI_BOUNTY_PLAYER;
    CompanyUplink *cu = Uplink ();
    if ( cu )
        for ( int i = 0; i < cu->missions.Size (); ++i )
            if ( cu->missions.ValidIndex ( i ) && IsBounty ( cu->missions.GetData ( i ), company ) ) return RI_BOUNTY_POSTED;
    return RI_BOUNTY_GONE;
}

static void RemoveFrom ( LList <Mission *> &list, const char *company )
{
    for ( int i = list.Size () - 1; i >= 0; --i ) {
        if ( !list.ValidIndex ( i ) || !IsBounty ( list.GetData ( i ), company ) ) continue;
        delete list.GetData ( i );
        list.RemoveData ( i );
    }
}

void RiDefenseBountyWithdraw ( const char *company )
{
    RemoveFrom ( game->GetWorld ()->GetPlayer ()->missions, company );
    CompanyUplink *cu = Uplink ();
    if ( cu ) RemoveFrom ( cu->missions, company );
}

// ---- mission kind -----------------------------------------------------------------

// Not offered at random (no row in data/missions): C1 posts it when a bounty strike lands.
static Mission *GenBounty ( const RiMissionGenContext &ctx )
{
    return RiDefenseBountyPost ( ctx.employer->name );
}

// The player mailed the employer about the bounty on their own head.
static bool DoneBounty ( Mission *m, Person *person, Message *msg )
{
    MissionGenerator::MissionNotCompleted ( m, person, msg,
        UT ( "reimagined.c1.bounty_notdone", "We asked for the address of the agent's gateway. You have not given us one we can verify." ) );
    return false;
}

//                                         key          TYPE                  generate   complete    mask flags neuro vanilla
static const RiMissionKind kBounty = { "c1_bounty", MISSION_RI_C1_BOUNTY, GenBounty, DoneBounty, 0,   0,    0,   false };
RI_REGISTER_MISSION_KIND ( kBounty );
