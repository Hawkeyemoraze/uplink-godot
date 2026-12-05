// ReImagined (C3): Route Tap, engine side. See taprules.h

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"

#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/logbank.h"
#include "world/computer/recordbank.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/scheduler/uplinkevent.h"
#include "world/scheduler/eventscheduler.h"

#include "reimagined/core/objectregistry.h"
#include "reimagined/core/saveext.h"
#include "reimagined/localization/localization.h"
#include "reimagined/difficulty/difficulty.h"
#include "reimagined/heat/heat.h"
#include "reimagined/defense/defense_game.h"
#include "reimagined/c3/c3_ids.h"
#include "reimagined/c3/taprules.h"
#include "reimagined/c3/tapgame.h"

#include "mmgr.h"

// ---- helpers ------------------------------------------------------------------

static Computer *ComputerAt ( const char *ip )
{
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) ip );
    return vl ? game->GetWorld ()->GetComputer ( vl->computer ) : NULL;
}

static void SendCapture ( const char *tapip, const char *subject, const char *body )
{
    Message *msg = new Message ();
    msg->SetTo ( (char *) "PLAYER" );
    msg->SetFrom ( (char *) UT ( "reimagined.c3.tap_from", "Route Tap" ) );
    msg->SetSubject ( (char *) subject );
    msg->SetBody ( (char *) body );
    msg->Send ();
    (void) tapip;
}

static bool HasInstallLog ( Computer *comp )
{
    if ( !comp ) return false;
    for ( int i = 0; i < comp->logbank.logs.Size (); ++i ) {
        if ( !comp->logbank.logs.ValidIndex ( i ) ) continue;
        AccessLog *log = comp->logbank.logs.GetData ( i );
        if ( log && log->data1 && strcmp ( log->data1, RI_TAP_INSTALL_TEXT ) == 0 ) return true;
    }
    return false;
}

// ---- captures -----------------------------------------------------------------

static const char *EmailSubjects [] = {
    "Quarterly figures", "Re: access codes", "Meeting moved", "Invoice overdue", "Weekend plans", "Re: the delivery",
    "Do not forward this", "Your new password", NULL
};

static bool CaptureEmail ( const char *ip, Computer *tapped )
{
    Person *a = WorldGenerator::GetRandomPerson ();
    Person *b = WorldGenerator::GetRandomPerson ();
    if ( !a || !b || a == b ) return false;
    int n = 0; while ( EmailSubjects [n] ) ++n;
    char body [512], subject [96];
    UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c3.tap_email_subject", "Intercepted email at {1}" ), tapped ? tapped->name : ip );
    UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.tap_email_body", "From: {1}\nTo: {2}\nSubject: {3}\n\nThe message was mirrored from the packet stream of {4}." ),
               a->name, b->name, EmailSubjects [NumberGenerator::RandomNumber ( n )], ip );
    SendCapture ( ip, subject, body );
    return true;
}

static bool CaptureLogin ( const char *ip )
{
    Computer *c = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | COMPUTER_TYPE_PUBLICACCESSSERVER );
    if ( !c || c->recordbank.records.Size () == 0 ) return false;
    for ( int tries = 0; tries < 8; ++tries ) {
        Record *r = c->recordbank.GetRecord ( NumberGenerator::RandomNumber ( c->recordbank.records.Size () ) );
        if ( !r ) continue;
        char *name = r->GetField ( (char *) RECORDBANK_NAME );
        char *pass = r->GetField ( (char *) RECORDBANK_PASSWORD );
        if ( !name || !pass ) continue;
        char body [512], subject [96];
        UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c3.tap_login_subject", "Login captured: {1}" ), c->name );
        UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.tap_login_body", "A login passed through {1} in the clear.\n\nSystem: {2}\nAddress: {3}\nUser: {4}\nPassword: {5}\n\nThe address was added to your links." ),
                   ip, c->name, c->ip, name, pass );
        game->GetWorld ()->GetPlayer ()->GiveLink ( c->ip );
        SendCapture ( ip, subject, body );
        return true;
    }
    return false;
}

static bool CaptureFile ( const char *ip )
{
    Computer *c = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME );
    if ( !c ) return false;
    static const char *files [] = { "customer_database", "payroll_archive", "research_notes", "backup_keys", "project_plans" };
    char body [512], subject [96];
    UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c3.tap_file_subject", "File transfer captured: {1}" ), c->name );
    UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.tap_file_body", "A transfer of '{1}' left {2} through {3}.\n\nAddress: {4}\n\nThe address was added to your links." ),
               files [NumberGenerator::RandomNumber ( 5 )], c->name, ip, c->ip );
    game->GetWorld ()->GetPlayer ()->GiveLink ( c->ip );
    SendCapture ( ip, subject, body );
    return true;
}

static bool CaptureRival ( const char *ip )
{
    Agent *agent = WorldGenerator::GetRandomAgent ();
    // ReImagined: C1 link. Half of the time the traffic belongs to a rival who has been after the
    // player; a V3 tap then reveals their gateway (no Counter_Trace needed).
    std::string rivalIp;
    {
        const std::vector<RiRival> &rivals = RiDefStateGet ().rivals;
        std::vector<std::string> names;
        for ( size_t i = 0; i < rivals.size (); ++i )
            if ( !rivals [i].jailed && !rivals [i].feudOver && RiHeatKind ( rivals [i].key.c_str () ) == RI_HEAT_KIND_AGENT ) names.push_back ( RiHeatName ( rivals [i].key.c_str () ) );
        if ( !names.empty () && NumberGenerator::RandomNumber ( 2 ) == 0 ) {
            Person *rp = game->GetWorld ()->GetPerson ( (char *) names [NumberGenerator::RandomNumber ( (int) names.size () )].c_str () );
            Agent *rival = rp && rp->GetOBJECTID () == OID_AGENT ? (Agent *) rp : NULL;
            if ( rival ) { agent = rival; rivalIp = RiDefenseLearnRivalIp ( rival->name ); }
        }
    }
    Computer *c = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | COMPUTER_TYPE_PUBLICBANKSERVER );
    if ( !agent || !c ) return false;
    char body [512], subject [96];
    UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c3.tap_rival_subject", "Rival traffic: {1}" ), agent->name );
    UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.tap_rival_body", "Agent {1} routed a connection to {2} through {3}.\n\nAddress: {4}\n\nThe address was added to your links." ),
               agent->name, c->name, ip, c->ip );
    if ( !rivalIp.empty () ) {
        size_t len = strlen ( body );
        UtFormat ( body + len, sizeof ( body ) - len, UT ( "reimagined.c3.tap_rival_gateway", "\n\nThe packets also carry the address of {1}'s own gateway: {2}\nIt was added to your links." ), agent->name, rivalIp.c_str () );
    }
    game->GetWorld ()->GetPlayer ()->GiveLink ( c->ip );
    SendCapture ( ip, subject, body );
    return true;
}

// ---- discovery ----------------------------------------------------------------

static void Discover ( const RiTap &tap )
{
    Computer *comp = ComputerAt ( tap.ip.c_str () );
    bool traced = HasInstallLog ( comp );
    char subject [96], body [512];
    const char *owner = comp ? comp->companyname : "";

    if ( traced && comp ) {
        if ( comp->companyname [0] ) RiHeatAdd ( RiHeatKey ( RI_HEAT_KIND_CORP, comp->companyname ).c_str (), 10, "route tap traced" );     // ReImagined: F-HEAT
        UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c3.tap_traced_subject", "Route Tap discovered on {1}" ), comp->name );
        UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.tap_traced_body", "{1}'s administrators found the packet mirror on {2} and the log you left behind. The tap has been removed and the intrusion traced to you. A fine has been issued." ), owner, comp->name );
        Company *company = game->GetWorld ()->GetCompany ( comp->companyname );
        if ( company ) {
            Date due;
            due.SetDate ( &(game->GetWorld ()->date) );
            due.AdvanceMinute ( TIME_TOPAYLEGALFINE );
            due.SetDate ( 0, 0, 0, due.GetDay (), due.GetMonth (), due.GetYear () );
            char reason [160];
            UtFormat ( reason, sizeof ( reason ), UT ( "reimagined.c3.tap_fine_reason", "You mirrored network traffic on our system {1} without authorisation." ), comp->name );
            Mission *fine = MissionGenerator::Generate_PayFine ( game->GetWorld ()->GetPlayer (), company, RiTapFine ( (float) tap.version ), &due, reason );
            game->GetWorld ()->GetPlayer ()->GiveMission ( fine );
        }
    }
    else {
        UtFormat ( subject, sizeof ( subject ), UT ( "reimagined.c3.tap_lost_subject", "Route Tap lost on {1}" ), comp ? comp->name : tap.ip.c_str () );
        UtFormat ( body, sizeof ( body ), UT ( "reimagined.c3.tap_lost_body", "The tap on {1} was removed by its administrators. They found nothing that leads back to you." ), tap.ip.c_str () );
    }
    SendCapture ( tap.ip.c_str (), subject, body );
}

// ---- daily sweep --------------------------------------------------------------

class TapSweepEvent : public UplinkEvent
{
public:
    void Run ();
    char *GetShortString ();
    char *GetLongString ();
    char *GetID () { return (char *) "TAPSWEEP"; }
    int   GetOBJECTID () { return OID_RI_TAPSWEEP; }
};

RI_REGISTER_UPLINK_OBJECT ( OID_RI_TAPSWEEP, TapSweepEvent );

static void ScheduleSweep ()
{
    TapSweepEvent *ev = new TapSweepEvent ();
    Date d;
    d.SetDate ( &(game->GetWorld ()->date) );
    d.AdvanceMinute ( 24 * 60 );
    ev->SetRunDate ( &d );
    game->GetWorld ()->scheduler.ScheduleEvent ( ev );
    RiTapSetSweepScheduled ( true );
}

char *TapSweepEvent::GetShortString ()
{
    char *s = new char [32];
    strcpy ( s, "Route tap sweep" );
    return s;
}

char *TapSweepEvent::GetLongString ()
{
    char *s = new char [48];
    strcpy ( s, "Daily sweep of the player's route taps" );
    return s;
}

void TapSweepEvent::Run ()
{
    RiTapSetSweepScheduled ( false );
    RiTapAgeAll ();

    for ( int i = RiTapCount () - 1; i >= 0; --i ) {
        RiTap tap = *RiTapAt ( i );
        float ver = (float) tap.version;

        float discoveryScale = RiDiff ( "c3_tap_discovery" );     // ReImagined: C6 knob
        if ( NumberGenerator::RandomNumber ( 100 ) < (int) ( RiTapDiscoveryChance ( ver, tap.age ) * discoveryScale + 0.5f ) ) {
            RiTapRemove ( i );
            Discover ( tap );
            continue;
        }
        if ( NumberGenerator::RandomNumber ( 100 ) >= RiTapCaptureChance ( ver ) ) continue;

        Computer *comp = ComputerAt ( tap.ip.c_str () );
        bool ok = false;
        std::string scriptedSubject, scriptedBody;
        if ( RiTapTakeScripted ( tap.ip.c_str (), &scriptedSubject, &scriptedBody ) ) {     // B3: a story beat queued this mail
            SendCapture ( tap.ip.c_str (), scriptedSubject.c_str (), scriptedBody.c_str () );
            continue;
        }
        switch ( RiTapPickKind ( ver, NumberGenerator::RandomNumber ( 1000 ) ) ) {
            case RI_TAPKIND_LOGIN: ok = CaptureLogin ( tap.ip.c_str () ); break;
            case RI_TAPKIND_FILE:  ok = CaptureFile  ( tap.ip.c_str () ); break;
            case RI_TAPKIND_RIVAL: ok = CaptureRival ( tap.ip.c_str () ); break;
            default: break;
        }
        if ( !ok ) CaptureEmail ( tap.ip.c_str (), comp );
    }

    if ( RiTapCount () > 0 ) ScheduleSweep ();
}

// ---- install ------------------------------------------------------------------

int RiTapInstallOnRoute ( const char *ip, float version )
{
    Connection *conn = game->GetWorld ()->GetPlayer ()->GetConnection ();
    int index = -1;
    for ( int i = 0; i < conn->vlocations.Size (); ++i )
        if ( conn->vlocations.ValidIndex ( i ) && strcmp ( conn->vlocations.GetData ( i ), ip ) == 0 ) { index = i; break; }

    int r = RiTapInstall ( ip, version, index, conn->GetSize () );
    if ( r != RI_TAPINSTALL_OK ) return r;

    Computer *comp = ComputerAt ( ip );
    if ( comp ) {
        char *ghost = conn->GetGhost ();
        AccessLog *log = new AccessLog ();
        log->SetProperties ( &(game->GetWorld ()->date), ghost ? ghost : (char *) "", (char *) "PLAYER", LOG_SUSPICIOUS, LOG_TYPE_TEXT );
        log->SetData1 ( (char *) RI_TAP_INSTALL_TEXT );
        comp->logbank.AddLog ( log );
    }
    if ( !RiTapSweepScheduled () ) ScheduleSweep ();
    return RI_TAPINSTALL_OK;
}

// ---- save ---------------------------------------------------------------------

static void Tap_Save ( FILE *f )                    { RiTapSave ( f ); }
static bool Tap_Load ( FILE *f, int version )        { return RiTapLoad ( f, version ); }
static void Tap_Reset ()                            { RiTapClear (); }
static bool Tap_ShouldSave ()                       { return RiTapCount () > 0 || RiTapScriptedCount () > 0; }

static RiSaveExtRegistrar g_tapReg ( "C3.taps", 2, Tap_Save, Tap_Load, Tap_Reset, Tap_ShouldSave );
