// ReImagined (C7): smoke mode "c7".
//
//   uplink --smoketest=c7
//
// In a real new world, through the real engine paths:
//   stage 0  Ransomware: opens the tool bar, locks a company system (system goes down, heat,
//            cooldown), then runs the hourly tick until the case closes (paid or restored, the
//            system is back up, the left-behind log brings a fine).
//   stage 1  Botnet: recruits 10 systems, renting pays a day's rent, a flood halves the
//            target's trace speed and silences its monitors, which come back when it ends.
//   stage 2  Update_Implant: plants in a Technology vendor, ships after incubation, opens
//            backdoor accounts with saved logins, and the list sells once.
// Then the save / log out / load round trip, and the three C7 blocks come back.

#include <string.h>

#include <string>
#include <vector>

#include "eclipse.h"

#include "app/app.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/taskmanager/taskmanager.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"

#include "reimagined/core/notifyregistry.h"
#include "reimagined/heat/heat.h"
#include "reimagined/market/market.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/c7/c7_ids.h"
#include "reimagined/c7/c7rules.h"
#include "reimagined/c7/c7game.h"

namespace {

size_t s_nodesBefore = 0, s_implantsBefore = 0, s_cooldownsBefore = 0;
std::string s_floodIp;
int s_floodMask = 0;

void ConnectAdmin ( Computer *comp )
{
    Connection *c = game->GetWorld ()->GetPlayer ()->GetConnection ();
    c->Disconnect (); c->Reset (); c->AddVLocation ( comp->ip ); c->Connect ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    game->GetInterface ()->GetRemoteInterface ()->security_level = 1;
}

void Disconnect ()
{
    game->GetWorld ()->GetPlayer ()->GetConnection ()->Disconnect ();
    game->GetWorld ()->GetPlayer ()->GetConnection ()->Reset ();
    game->GetInterface ()->GetRemoteInterface ()->security_level = 10;
}

void Tick ( int hours )
{
    const RiNotifyType *t = RiFindNotification ( RI_NOTIFY_C7_TICK );
    for ( int i = 0; t && i < hours; ++i ) t->run ();
}

std::vector<Computer *> Systems ( int types )
{
    std::vector<Computer *> out;
    DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
    for ( int i = 0; i < all->Size (); ++i )
        if ( all->ValidIndex ( i ) && all->GetData ( i ) && ( all->GetData ( i )->TYPE & types ) && all->GetData ( i )->isrunning )
            out.push_back ( all->GetData ( i ) );
    delete all;
    return out;
}

int Ransom ( std::string &shot, std::string &error )
{
    std::vector<Computer *> list = Systems ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
    Computer *target = NULL;
    for ( size_t i = 0; i < list.size () && !target; ++i ) {
        ConnectAdmin ( list [i] );
        if ( RiRansomCheckTarget ( 3.0f, NULL ) == RI_C7_OK ) target = list [i];
    }
    if ( !target ) { error = "no system Ransomware accepts"; return -1; }
    RiSmokeLog ( "C7 ransomware target %s (%s)", target->name.c_str (), target->companyname.c_str () );

    game->GetInterface ()->GetTaskManager ()->RunSoftware ( (char *) "Ransomware", 3.0f );
    int heatBefore = RiHeatGet ( RiHeatKey ( RI_HEAT_KIND_CORP, target->companyname ).c_str () );
    if ( RiRansomLock ( 3.0f ) != RI_C7_OK ) { error = "lock failed"; return -1; }
    if ( target->isrunning ) { error = "the locked system is still running"; return -1; }
    if ( RiRansomCountOpen () != 1 ) { error = "no ransom case opened"; return -1; }
    if ( RiHeatGet ( RiHeatKey ( RI_HEAT_KIND_CORP, target->companyname ).c_str () ) <= heatBefore ) { error = "locking did not raise the company's heat"; return -1; }
    if ( RiRansomCheckTarget ( 3.0f, NULL ) == RI_C7_OK ) { error = "the same system could be locked twice"; return -1; }
    shot = "c7-ransomware.bmp";

    int balance = game->GetWorld ()->GetPlayer ()->GetBalance ();
    int missions = game->GetWorld ()->GetPlayer ()->missions.Size ();
    Tick ( RiC7Tune ().ransomDeadlineHours + 1 );
    if ( RiRansomCountOpen () != 0 ) { error = "the case did not close by its deadline"; return -1; }
    if ( !target->isrunning ) { error = "the system did not come back after the case closed"; return -1; }
    bool paid = RiStatGet ( "c7.ransom_paid" ) > 0;
    RiSmokeLog ( "C7 ransom case %s, balance %d -> %d", paid ? "paid" : "not paid", balance, game->GetWorld ()->GetPlayer ()->GetBalance () );
    if ( paid && game->GetWorld ()->GetPlayer ()->GetBalance () <= balance ) { error = "a paid ransom did not reach the account"; return -1; }
    if ( game->GetWorld ()->GetPlayer ()->missions.Size () <= missions ) { error = "the log left behind did not bring a fine"; return -1; }
    if ( !RiRansomOnCooldown ( target->companyname, RiC7DayNow () ) ) { error = "the company is not on cooldown"; return -1; }
    return 1500;
}

int Botnet ( std::string &shot, std::string &error )
{
    Disconnect ();
    std::vector<Computer *> list = Systems ( COMPUTER_TYPE_INTERNALSERVICESMACHINE | COMPUTER_TYPE_CENTRALMAINFRAME | COMPUTER_TYPE_PUBLICACCESSSERVER );
    for ( size_t i = 0; i < list.size () && RiC7Get ().nodes.size () < 10; ++i ) {
        ConnectAdmin ( list [i] );
        RiBotRecruit ( 1.0f );
    }
    if ( RiC7Get ().nodes.size () != 10 ) { error = "could not recruit 10 nodes"; return -1; }
    if ( RiBotCheckRecruit ( 1.0f, NULL ) == RI_C7_OK ) { error = "V1 recruited past its 10 node limit"; return -1; }

    // rent: one daily step pays (unless every node was found, which is very unlikely)
    RiBotSetRenting ( true );
    int balance = game->GetWorld ()->GetPlayer ()->GetBalance ();
    RiC7Get ().hourCounter = 23;
    Tick ( 1 );
    if ( !RiC7Get ().nodes.empty () && game->GetWorld ()->GetPlayer ()->GetBalance () <= balance ) { error = "renting paid nothing"; return -1; }
    RiBotSetRenting ( false );
    while ( RiC7Get ().nodes.size () < 10 ) { RiBotNode n; n.ip = list [RiC7Get ().nodes.size ()]->ip; n.age = 0; RiC7Get ().nodes.push_back ( n ); }

    // flood a system with a monitor
    Computer *target = NULL;
    for ( size_t i = 0; i < list.size () && !target; ++i ) {
        Computer *c = list [i];
        ConnectAdmin ( c );
        if ( RiBotCheckFlood ( NULL ) != RI_C7_OK ) continue;
        for ( int k = 0; k < c->security.NumSystems (); ++k )
            if ( c->security.GetSystem ( k ) && c->security.GetSystem ( k )->TYPE == SECURITY_TYPE_MONITOR && c->security.GetSystem ( k )->enabled ) { target = c; break; }
    }
    if ( !target ) { error = "no monitored system to flood"; return -1; }
    ConnectAdmin ( target );
    game->GetInterface ()->GetTaskManager ()->RunSoftware ( (char *) "Botnet_Controller", 1.0f );
    int before = Player::TimeToTrace ( target->ip, target->ip );
    if ( RiBotFlood () != RI_C7_OK ) { error = "flood refused"; return -1; }
    int during = Player::TimeToTrace ( target->ip, target->ip );
    RiSmokeLog ( "C7 flood on %s: hop time %d s -> %d s, monitors off mask %d", target->name.c_str (), before, during, RiC7Get ().floodMonitorMask );
    if ( RiC7TraceDivisor ( target->ip ) != RiBotFloodTraceMult () || during < before ) { error = "the flood did not slow the trace"; return -1; }
    if ( before > 2 && during < before * 2 - 1 ) { error = "the flood did not double the hop time"; return -1; }
    if ( RiC7Get ().floodMonitorMask == 0 ) { error = "the flood did not silence the monitor"; return -1; }
    if ( RiBotFlood () == RI_C7_OK ) { error = "a second flood ran during the cooldown"; return -1; }
    shot = "c7-botnet.bmp";
    // let the flood run out: the per-frame tick ends it before the next stage
    s_floodIp = target->ip;
    s_floodMask = RiC7Get ().floodMonitorMask;
    RiC7Get ().floodEnd = 0;
    return 1500;
}

int Implant ( std::string &shot, std::string &error )
{
    // the flood ran out during the wait: the monitors it silenced are back
    if ( !RiC7Get ().floodTarget.empty () || RiC7Get ().floodMonitorMask != 0 ) { error = "the flood did not end"; return -1; }
    Computer *flooded = RiC7ComputerAt ( s_floodIp.c_str () );
    for ( int k = 0; flooded && k < flooded->security.NumSystems () && k < 31; ++k )
        if ( ( s_floodMask & ( 1 << k ) ) && !flooded->security.GetSystem ( k )->enabled ) { error = "a monitor stayed off after the flood"; return -1; }

    Disconnect ();
    std::vector<Computer *> list = Systems ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
    Computer *vendor = NULL;
    for ( size_t i = 0; i < list.size () && !vendor; ++i ) {
        ConnectAdmin ( list [i] );
        if ( RiImplantCheckTarget ( 2.0f, NULL ) == RI_C7_OK ) vendor = list [i];
    }
    if ( !vendor ) { error = "no Technology vendor to implant"; return -1; }
    game->GetInterface ()->GetTaskManager ()->RunSoftware ( (char *) "Update_Implant", 2.0f );
    if ( RiImplantPlant ( 2.0f ) != RI_C7_OK ) { error = "plant failed"; return -1; }
    RiSmokeLog ( "C7 implant planted at %s", vendor->companyname.c_str () );

    // jump to the shipping day (the discovery roll may find it first: then plant again once)
    RiImplant &m = RiC7Get ().implants.back ();
    m.days = RiImplantIncubation ( 2 ) - 1;
    RiC7Get ().hourCounter = 23;
    Tick ( 1 );
    if ( RiC7Get ().implants.empty () || !RiC7Get ().implants.back ().shipped ) {
        RiImplantPlant ( 2.0f );
        if ( RiC7Get ().implants.empty () ) { error = "could not plant again"; return -1; }
        RiC7Get ().implants.back ().days = RiImplantIncubation ( 2 ) - 1;
        RiC7Get ().hourCounter = 23;
        Tick ( 1 );
    }
    const RiImplant &shipped = RiC7Get ().implants.back ();
    if ( !shipped.shipped || shipped.doors.empty () ) { error = "the update did not ship with backdoors"; return -1; }
    RiSmokeLog ( "C7 implant shipped to %d customers", shipped.customers );
    std::string door = shipped.doors [0];
    std::string ip = door.substr ( 0, door.find ( '|' ) );
    if ( !game->GetWorld ()->GetPlayer ()->codes.LookupTree ( (char *) ip.c_str () ) ) { error = "no saved login for a backdoor"; return -1; }

    Disconnect ();
    int value = RiImplantSellable ();
    int balance = game->GetWorld ()->GetPlayer ()->GetBalance ();
    if ( value <= 0 || RiImplantSell () != value || game->GetWorld ()->GetPlayer ()->GetBalance () <= balance ) { error = "selling the list failed"; return -1; }
    if ( RiImplantSellable () != 0 ) { error = "the list sold twice"; return -1; }

    s_nodesBefore = RiC7Get ().nodes.size ();
    s_implantsBefore = RiC7Get ().implants.size ();
    s_cooldownsBefore = RiC7Get ().cooldowns.size ();
    shot = "c7-implant.bmp";
    return 0;
}

int Stage ( int stage, std::string &shot, std::string &error )
{
    switch ( stage ) {
        case 0: return Ransom ( shot, error );
        case 1: return Botnet ( shot, error );
        default: return Implant ( shot, error );
    }
}

bool AfterLoad ( std::string &error )
{
    if ( RiC7Get ().nodes.size () != s_nodesBefore ) { error = "botnet nodes did not survive the save"; return false; }
    if ( RiC7Get ().implants.size () != s_implantsBefore ) { error = "implants did not survive the save"; return false; }
    if ( RiC7Get ().cooldowns.size () != s_cooldownsBefore ) { error = "ransom cooldowns did not survive the save"; return false; }
    RiSmokeLog ( "C7 after load: %d nodes, %d implants, %d cooldowns", (int) s_nodesBefore, (int) s_implantsBefore, (int) s_cooldownsBefore );
    return true;
}

const RiSmokeMode kMode = { "c7", Stage, AfterLoad, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

} // namespace
