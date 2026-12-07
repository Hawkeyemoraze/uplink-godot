// ReImagined (D2-c/B6): the mission kinds compiled into the game.
//
// The vanilla generators (MissionGenerator::Generate_*) registered under the
// names the data files use, plus the B6 investigation contract. The weights
// that used to be the PROB_MISSION_* tables in data.h live in
// uplink/content/data/missions/base.json.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "app/globals.h"

#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/vlocation.h"
#include "world/agent.h"
#include "world/player.h"
#include "world/rating.h"
#include "world/connection.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/bankcomputer.h"
#include "app/serialise.h"
#include "world/company/company.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/localization/localization.h"
#include "reimagined/missions/missiondata.h"
#include "reimagined/missions/missionregistry.h"
#include "reimagined/missions/missiontwists.h"

#include "mmgr.h"

// ---- vanilla kinds -----------------------------------------------------------

static Mission *GenStealFile   ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_StealFile ( c.employer ); }
static Mission *GenDestroyFile ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_DestroyFile ( c.employer ); }
static Mission *GenFindData    ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_FindData ( c.employer ); }
static Mission *GenChangeData  ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_ChangeData ( c.employer ); }

static Mission *GenChangeAcademic ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_ChangeData_AcademicRecord ( c.employer ); }
static Mission *GenChangeSocial   ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_ChangeData_SocialSecurity ( c.employer ); }
static Mission *GenChangeCriminal ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_ChangeData_CriminalRecord ( c.employer ); }

// Kinds that accept a shared target (chain stages) pick one themselves otherwise.

static Computer *TargetOr ( const RiMissionGenContext &c, int mask, bool lowsecurity )
{
    if ( c.target && ( c.target->TYPE & mask ) ) return c.target;
    return lowsecurity ? WorldGenerator::GetRandomLowSecurityComputer ( mask ) : WorldGenerator::GetRandomComputer ( mask );
}

static Mission *GenStealSingle ( const RiMissionGenContext &c )
{
    Computer *t = TargetOr ( c, COMPUTER_TYPE_INTERNALSERVICESMACHINE, true );
    return t ? MissionGenerator::Generate_StealSingleFile ( c.employer, t ) : NULL;
}

static Mission *GenStealAll ( const RiMissionGenContext &c )
{
    Computer *t = TargetOr ( c, COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | COMPUTER_TYPE_LAN, false );
    return t ? MissionGenerator::Generate_StealAllFiles ( c.employer, t ) : NULL;
}

static Mission *GenDestroySingle ( const RiMissionGenContext &c )
{
    Computer *t = TargetOr ( c, COMPUTER_TYPE_INTERNALSERVICESMACHINE, true );
    return t ? MissionGenerator::Generate_DestroySingleFile ( c.employer, t ) : NULL;
}

static Mission *GenDestroyAll ( const RiMissionGenContext &c )
{
    Computer *t = TargetOr ( c, COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | COMPUTER_TYPE_LAN, false );
    return t ? MissionGenerator::Generate_DestroyAllFiles ( c.employer, t ) : NULL;
}

static Mission *GenFindFinancial ( const RiMissionGenContext &c )
{
    Computer *t = TargetOr ( c, COMPUTER_TYPE_PUBLICBANKSERVER, false );
    if ( !t || t->GetOBJECTID () != OID_BANKCOMPUTER ) return NULL;
    return MissionGenerator::Generate_FindData_FinancialRecord ( c.employer, t );
}

#ifndef DEMOGAME

static Mission *GenChangeAccount ( const RiMissionGenContext &c )
{
    Computer *source = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
    Computer *target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_PUBLICBANKSERVER );
    return MissionGenerator::Generate_ChangeAccount ( c.employer, source, target );
}

static Mission *GenFrameUser  ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_FrameUser ( c.employer ); }
static Mission *GenTraceUser  ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_TraceUser ( c.employer ); }
static Mission *GenRemoveUser ( const RiMissionGenContext &c ) { return MissionGenerator::Generate_RemoveUser ( c.employer ); }

static Mission *GenRemoveComputer ( const RiMissionGenContext &c )
{
    Computer *t = TargetOr ( c, COMPUTER_TYPE_CENTRALMAINFRAME, false );
    return t ? MissionGenerator::Generate_RemoveComputer ( c.employer, t ) : NULL;
}

#endif

#define ISM     COMPUTER_TYPE_INTERNALSERVICESMACHINE
#define MAINF   COMPUTER_TYPE_CENTRALMAINFRAME
#define LANT    COMPUTER_TYPE_LAN
#define BANK    COMPUTER_TYPE_PUBLICBANKSERVER

//                                     key                 TYPE                   generate           complete mask              flags neuro vanilla
static const RiMissionKind kStealFile      = { "stealfile",       MISSION_STEALFILE,      GenStealFile,      NULL, 0,                 0, 0, true };
static const RiMissionKind kDestroyFile    = { "destroyfile",     MISSION_DESTROYFILE,    GenDestroyFile,    NULL, 0,                 0, 0, true };
static const RiMissionKind kFindData       = { "finddata",        MISSION_FINDDATA,       GenFindData,       NULL, 0,                 0, 0, true };
static const RiMissionKind kChangeData     = { "changedata",      MISSION_CHANGEDATA,     GenChangeData,     NULL, 0,                 0, 0, true };
static const RiMissionKind kChangeAcademic = { "change_academic", MISSION_CHANGEDATA,     GenChangeAcademic, NULL, 0,                 0, 0, true };
static const RiMissionKind kChangeSocial   = { "change_social",   MISSION_CHANGEDATA,     GenChangeSocial,   NULL, 0,                 0, 0, true };
static const RiMissionKind kChangeCriminal = { "change_criminal", MISSION_CHANGEDATA,     GenChangeCriminal, NULL, 0,                 0, 0, true };
static const RiMissionKind kStealSingle    = { "steal_single",    MISSION_STEALFILE,      GenStealSingle,    NULL, ISM,               0, 0, true };
static const RiMissionKind kStealAll       = { "steal_all",       MISSION_STEALFILE,      GenStealAll,       NULL, ISM | MAINF | LANT,0, 0, true };
static const RiMissionKind kDestroySingle  = { "destroy_single",  MISSION_DESTROYFILE,    GenDestroySingle,  NULL, ISM,               0, 0, true };
static const RiMissionKind kDestroyAll     = { "destroy_all",     MISSION_DESTROYFILE,    GenDestroyAll,     NULL, ISM | MAINF | LANT,0, 0, true };
static const RiMissionKind kFindFinancial  = { "find_financial",  MISSION_FINDDATA,       GenFindFinancial,  NULL, BANK,              0, 0, true };
RI_REGISTER_MISSION_KIND ( kStealFile );
RI_REGISTER_MISSION_KIND ( kDestroyFile );
RI_REGISTER_MISSION_KIND ( kFindData );
RI_REGISTER_MISSION_KIND ( kChangeData );
RI_REGISTER_MISSION_KIND ( kChangeAcademic );
RI_REGISTER_MISSION_KIND ( kChangeSocial );
RI_REGISTER_MISSION_KIND ( kChangeCriminal );
RI_REGISTER_MISSION_KIND ( kStealSingle );
RI_REGISTER_MISSION_KIND ( kStealAll );
RI_REGISTER_MISSION_KIND ( kDestroySingle );
RI_REGISTER_MISSION_KIND ( kDestroyAll );
RI_REGISTER_MISSION_KIND ( kFindFinancial );

#ifndef DEMOGAME
static const RiMissionKind kChangeAccount  = { "changeaccount",   MISSION_CHANGEACCOUNT,  GenChangeAccount,  NULL, 0,                 0, 0, true };
static const RiMissionKind kFrameUser      = { "frameuser",       MISSION_FRAMEUSER,      GenFrameUser,      NULL, 0,                 0, 0, true };
static const RiMissionKind kTraceUser      = { "traceuser",       MISSION_TRACEUSER,      GenTraceUser,      NULL, 0,                 0, 0, true };
static const RiMissionKind kRemoveComputer = { "removecomputer",  MISSION_REMOVECOMPUTER, GenRemoveComputer, NULL, MAINF,             0, 0, true };
static const RiMissionKind kRemoveUser     = { "removeuser",      MISSION_REMOVEUSER,     GenRemoveUser,     NULL, 0,                 0, 0, true };
RI_REGISTER_MISSION_KIND ( kChangeAccount );
RI_REGISTER_MISSION_KIND ( kFrameUser );
RI_REGISTER_MISSION_KIND ( kTraceUser );
RI_REGISTER_MISSION_KIND ( kRemoveComputer );
RI_REGISTER_MISSION_KIND ( kRemoveUser );
#endif

// ---- B6: investigation -------------------------------------------------------
//
// "Trace a person across multiple systems before a deadline." An NPC agent
// really breaks into one of the employer's internal machines, bouncing through
// several systems. Each bounce leaves the usual access logs, and some of them
// are wiped (recoverable with a log undeleter). The player gets the usual
// "trace the hacker" contract (vanilla completion check: send the hacker's
// name), with a time limit from acceptance. Params:
//
//   "hops":  [min, max]   systems the intruder bounced through (default [3, 6])
//   "wipe":  0..1         chance that each bounce's log was wiped (default 0.25)
//   "hours": [min, max]   time limit after acceptance (generic, see registry)

#ifndef DEMOGAME

static void ReadRange ( const RiJson *params, const char *key, int &lo, int &hi )
{
    const RiJson *v = params ? params->Get ( key ) : NULL;
    if ( !v ) return;
    if ( v->IsNumber () ) lo = hi = (int) v->number;
    else if ( v->IsArray () && v->items.size () == 2 && v->items [0].IsNumber () && v->items [1].IsNumber () ) {
        lo = (int) v->items [0].number; hi = (int) v->items [1].number;
    }
}

static Computer *EmployerMachine ( Company *employer )
{
    std::vector<Computer *> mine;
    DArray <Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i ) {
        if ( !comps->ValidIndex ( i ) ) continue;
        Computer *c = comps->GetData ( i );
        if ( c && c->TYPE == COMPUTER_TYPE_INTERNALSERVICESMACHINE && c->istargetable && c->isrunning &&
             strcmp ( c->companyname, employer->name ) == 0 )
            mine.push_back ( c );
    }
    delete comps;
    if ( mine.empty () ) return NULL;
    return mine [NumberGenerator::RandomNumber ( (int) mine.size () )];
}

// Replays an intrusion by 'hacker' into 'target' through 'hops' bounces, like
// Agent::EstablishConnection, but without starting a trace (the logs stay
// "not suspicious", so the vanilla admin check doesn't post a second contract).
static bool StageIntrusion ( Agent *hacker, Computer *target, int hops, double wipe, int &wiped )
{
    wiped = 0;
    Connection &con = hacker->connection;
    con.Reset ();

    int added = 0;
    for ( int tries = 0; added < hops && tries < hops * 10; ++tries ) {
        Computer *c = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE |
                                                          COMPUTER_TYPE_CENTRALMAINFRAME |
                                                          COMPUTER_TYPE_PUBLICBANKSERVER );
        if ( !c || strcmp ( c->ip, target->ip ) == 0 || con.LocationIncluded ( c->ip ) ) continue;
        con.AddVLocation ( c->ip );
        ++added;
    }
    if ( added < 2 ) { con.Reset (); return false; }

    con.AddVLocation ( target->ip );
    con.Connect ();

    // Wipe the intruder's log on some of the bounces (never on the target, never all).
    // vlocations: [ localhost, bounce 1 .. bounce n, target ]
    for ( int i = 1; i < con.vlocations.Size () - 1 && wiped < added - 1; ++i ) {
        if ( NumberGenerator::RandomUniformNumber () >= wipe ) continue;
        VLocation *vl = game->GetWorld ()->GetVLocation ( con.vlocations.GetData ( i ) );
        Computer *comp = vl ? vl->GetComputer () : NULL;
        if ( !comp ) continue;
        for ( int il = comp->logbank.logs.Size () - 1; il >= 0; --il ) {
            if ( !comp->logbank.logs.ValidIndex ( il ) ) continue;
            AccessLog *al = comp->logbank.logs.GetData ( il );
            if ( strcmp ( al->fromname, hacker->name ) != 0 ) continue;
            Date logdate;
            logdate.SetDate ( &al->date );
            delete al;
            AccessLog *blank = new AccessLog ();               // the original stays in internallogs
            blank->SetProperties ( &logdate, "Unknown", hacker->name, LOG_NOTSUSPICIOUS, LOG_TYPE_DELETED );
            comp->logbank.logs.PutData ( blank, il );
            ++wiped;
            break;
        }
    }

    con.Disconnect ();
    con.Reset ();
    return true;
}

static Mission *GenInvestigation ( const RiMissionGenContext &c )
{
    Company *employer = c.employer;
    Computer *target = EmployerMachine ( employer );
    if ( !target ) target = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
    if ( !target ) return NULL;

    Agent *hacker = NULL;
    for ( int i = 0; i < 5 && !hacker; ++i ) {
        Agent *a = WorldGenerator::GetRandomAgent ();
        if ( a && a != (Agent *) game->GetWorld ()->GetPlayer () && strcmp ( a->name, "PLAYER" ) != 0 ) hacker = a;
    }
    if ( !hacker ) return NULL;

    int hlo = 3, hhi = 6;
    ReadRange ( c.params, "hops", hlo, hhi );
    if ( hlo < 2 ) hlo = 2;
    if ( hhi > 12 ) hhi = 12;
    if ( hhi < hlo ) hhi = hlo;
    int hops = hlo + NumberGenerator::RandomNumber ( hhi - hlo + 1 );

    double wipe = 0.25;
    if ( const RiJson *w = c.params ? c.params->Get ( "wipe" ) : NULL )
        if ( w->IsNumber () && w->number >= 0.0 && w->number <= 1.0 ) wipe = w->number;

    int wiped = 0;
    if ( !StageIntrusion ( hacker, target, hops, wipe, wiped ) ) return NULL;

    Mission *m = MissionGenerator::Generate_TraceHacker ( target, hacker );
    if ( !m ) return NULL;

    // Difficulty and payment follow the length of the trail instead of the
    // vanilla "difficulty 7+" for trace contracts, so mid-rated agents see them.
    int difficulty = 2 + hops + ( wiped > 0 ? 1 : 0 );
    if ( difficulty > 12 ) difficulty = 12;
    int payment = RiMissionRoundPayment ( NumberGenerator::RandomNormalNumber ( (float) ( difficulty * PAYMENT_MISSION_TRACEUSER ),
                                                                                (float) ( difficulty * PAYMENT_MISSION_TRACEUSER * PAYMENT_MISSION_VARIANCE ) ) );
    int minrating = difficulty - 2;
    if ( minrating > 10 ) minrating = 10;
    int acceptrating = minrating + NumberGenerator::RandomNumber ( 3 );
    if ( acceptrating > 10 ) acceptrating = 10;

    m->SetDifficulty   ( difficulty );
    m->SetMinRating    ( minrating );
    m->SetAcceptRating ( acceptrating );
    m->SetPayment      ( payment, (int) ( payment * 1.1 ) );
    RiMissionSetDescription ( m, UT ( "missions.b6.investigation.desc", "Investigate a break-in and trace the intruder" ) );

    char details [512];
    UtFormat ( details, sizeof ( details ),
               UT ( "missions.b6.details", "Payment for this job is {1} credits.\n"
                                           "This job has been assigned an Uplink difficulty of {2}.\n"
                                           "An UplinkRating of {3} or above will be sufficient for automatic acceptance.\n\n" ),
               UtArg ( payment ), UtArg ( difficulty ), Rating::GetUplinkRatingString ( acceptrating ) );
    m->SetDetails ( details );

    char note [512];
    UtFormat ( note, sizeof ( note ),
               UT ( "missions.b6.investigation.note",
                    "INVESTIGATION: The intruder bounced through about {1} systems before reaching us. "
                    "Follow the access logs from our machine back, system by system, to the computer the "
                    "attack came from. The trail will not stay warm for long." ),
               UtArg ( hops ) );
    char fullnote [512];
    UtFormat ( fullnote, sizeof ( fullnote ),
               UT ( "missions.b6.investigation.fullnote",
                    "INVESTIGATION: Expect about {1} systems between us and the intruder. {2}"
                    "Each system's access logs show where the connection came from." ),
               UtArg ( hops ),
               wiped > 0 ? UT ( "missions.b6.investigation.wiped", "Some of those logs have been wiped; deleted logs can often be recovered. " ) : "" );
    RiMissionAddNote ( m, note, fullnote );

    printf ( "ReImagined missions: investigation for %s, %d hops (%d wiped), hacker %s\n", employer->name.c_str (), hops, wiped, hacker->name.c_str () );
    return m;
}

static const RiMissionKind kInvestigation = { "trace_investigation", MISSION_TRACEUSER, GenInvestigation, NULL, 0,
                                              RI_OFFER_INVESTIGATION, 0, false };
RI_REGISTER_MISSION_KIND ( kInvestigation );

#endif
