// ReImagined (bounce routing): smoke mode "bounce".
//
//   uplink --smoketest=bounce
//
// In a real new world, through the real engine paths:
//   stage 0  Knowledge: InterNIC is an open bounce; an internal services machine is refused
//            until the player holds a working login; a central mainframe needs admin or an
//            owned node; the C6 knob turns the rule off; an offline server is refused; the A4
//            Connect path refuses a route the same way.
// Then the save / log out / load round trip, and the "A4.bounce" block comes back.

#include <string.h>

#include <string>
#include <vector>

#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/recordbank.h"
#include "world/computer/logbank.h"

#include "reimagined/difficulty/difficulty.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/routes/routes.h"
#include "reimagined/routes/routes_game.h"
#include "reimagined/c7/c7game.h"
#include "reimagined/c7/c7rules.h"
#include "reimagined/bounce/bounce_game.h"
#include "reimagined/missions/hubs.h"
#include "interface/localinterface/worldmap/worldmap_interface.h"
#include "eclipse.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"

namespace {

std::string s_offlineIp, s_patchedIp;

Player *ThePlayer () { return game->GetWorld ()->GetPlayer (); }

// First running computer of these types that is not a government system and the player holds
// no login for.
Computer *Find ( int types, const char *skip )
{
    DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
    Computer *found = NULL;
    for ( int i = 0; i < all->Size () && !found; ++i ) {
        if ( !all->ValidIndex ( i ) ) continue;
        Computer *c = all->GetData ( i );
        if ( !c || !( c->TYPE & types ) || !c->isrunning ) continue;
        if ( skip && strcmp ( c->ip, skip ) == 0 ) continue;
        RiBounceFacts f = RiBounceFactsFor ( c->ip, NULL );
        if ( f.government || f.guard >= RiBounceConf ().heavyGuard || f.access != -1 || f.remembered ) continue;
        found = c;
    }
    delete all;
    return found;
}

// Gives the player a code for a record of 'comp' with the wanted security (1 admin, >1 user).
bool GiveLogin ( Computer *comp, bool admin )
{
    for ( int i = 0; i < comp->recordbank.records.Size (); ++i ) {
        Record *r = comp->recordbank.records.GetData ( i );
        if ( !r ) continue;
        char *sec = r->GetField ( RECORDBANK_SECURITY );
        char *name = r->GetField ( RECORDBANK_NAME );
        char *pass = r->GetField ( RECORDBANK_PASSWORD );
        if ( !sec || !name || !pass ) continue;
        int level = atoi ( sec );
        if ( admin ? level != 1 : level <= 1 ) continue;
        char code [256];
        Computer::GenerateAccessCode ( name, pass, code, sizeof ( code ) );
        ThePlayer ()->GiveCode ( comp->ip, code );
        return true;
    }
    return false;
}

std::vector<std::string> Route ( const char *a, const char *b, const char *target )
{
    std::vector<std::string> r;
    r.push_back ( ThePlayer ()->localhost.str () );
    if ( a ) r.push_back ( a );
    if ( b ) r.push_back ( b );
    r.push_back ( target );
    return r;
}

int Knowledge ( std::string &shot, std::string &error )
{
    RiDiffSet ( "bounce_knowledge", 1.0f );
    std::string err;
    const char *target = IP_UPLINKPUBLICACCESSSERVER;

    // open
    ThePlayer ()->GiveLink ( (char *) IP_INTERNIC );
    if ( !RiBounceCheckRoute ( Route ( IP_INTERNIC, NULL, target ), err ) ) { error = "InterNIC refused as a bounce: " + err; return -1; }

    // login tier
    Computer *internal = Find ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, NULL );
    if ( !internal ) { error = "no internal services machine"; return -1; }
    if ( RiBounceCheckRoute ( Route ( IP_INTERNIC, internal->ip, target ), err ) ) { error = "an undiscovered server was accepted"; return -1; }
    ThePlayer ()->GiveLink ( internal->ip );
    if ( RiBounceCheckRoute ( Route ( IP_INTERNIC, internal->ip, target ), err ) ) { error = "an internal machine was accepted with no login"; return -1; }
    RiSmokeLog ( "bounce: refused %s", err.c_str () );
    RiDiffSet ( "bounce_knowledge", 0.0f );
    if ( !RiBounceCheckRoute ( Route ( IP_INTERNIC, internal->ip, target ), err ) ) { error = "the knob did not turn the rule off"; return -1; }
    RiDiffSet ( "bounce_knowledge", 1.0f );
    if ( !GiveLogin ( internal, false ) && !GiveLogin ( internal, true ) ) { error = "no record to log in with"; return -1; }
    if ( !RiBounceCheckRoute ( Route ( IP_INTERNIC, internal->ip, target ), err ) ) { error = "a login did not make the machine usable: " + err; return -1; }

    // the A4 path refuses the same way
    Computer *other = Find ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, internal->ip );
    if ( other ) {
        ThePlayer ()->GiveLink ( other->ip );
        std::vector<std::string> ips = Route ( internal->ip, other->ip, target );
        if ( !RiRouteSave ( "bounce smoke", ips ) ) { error = "could not save a route"; return -1; }
        if ( RiRouteConnectNamed ( "bounce smoke", err ) ) { error = "A4 dialled a route with an unusable bounce"; return -1; }
        RiRouteRemove ( "bounce smoke" );
    }

    // admin tier
    Computer *main = Find ( COMPUTER_TYPE_CENTRALMAINFRAME, NULL );
    if ( main ) {
        ThePlayer ()->GiveLink ( main->ip );
        GiveLogin ( main, false );
        if ( RiBounceCheckRoute ( Route ( internal->ip, main->ip, target ), err ) ) { error = "a mainframe was accepted without admin"; return -1; }
        RiBotNode n; n.ip = main->ip; n.age = 0;
        RiC7Get ().nodes.push_back ( n );
        if ( RiBounceOwned ( main->ip ) != RI_BOUNCE_OWN_BOTNET ) { error = "the botnet node is not owned"; return -1; }
        if ( !RiBounceCheckRoute ( Route ( internal->ip, main->ip, target ), err ) ) { error = "an owned node was refused: " + err; return -1; }
        RiC7Get ().nodes.pop_back ();
    }
    else RiSmokeLog ( "bounce: no central mainframe in this world, admin tier skipped" );

    // offline and patched
    RiBounceGetState ().offlineUntil [internal->ip.str ()] = RiC7MinuteNow () + 600;
    if ( RiBounceCheckRoute ( Route ( IP_INTERNIC, internal->ip, target ), err ) ) { error = "an offline server was accepted"; return -1; }
    s_offlineIp = internal->ip;
    RiBounceGetState ().SetPatched ( IP_INTERNIC, true );
    s_patchedIp = IP_INTERNIC;
    if ( !RiBounceCheckRoute ( Route ( IP_INTERNIC, NULL, target ), err ) ) { error = "patching closed an open server"; return -1; }

    RiSmokeLog ( "bounce: knowledge checks passed (%s, %s)", internal->name.c_str (), main ? main->name : "-" );
    return 500;
}

int Planner ( std::string &shot, std::string &error )
{
    // know a handful of open servers so the planner has a choice
    DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
    int given = 0;
    for ( int i = 0; i < all->Size () && given < 8; ++i ) {
        if ( !all->ValidIndex ( i ) || !all->GetData ( i ) ) continue;
        Computer *c = all->GetData ( i );
        if ( !( c->TYPE & ( COMPUTER_TYPE_PUBLICACCESSSERVER | COMPUTER_TYPE_PUBLICBANKSERVER ) ) || !c->isrunning ) continue;
        if ( RiBounceGetState ().IsOffline ( c->ip.str (), RiC7MinuteNow () ) ) continue;
        ThePlayer ()->GiveLink ( c->ip );
        ++given;
    }
    delete all;

    Computer *target = Find ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, s_offlineIp.c_str () );
    if ( !target ) { error = "no target for the planner"; return -1; }
    ThePlayer ()->GiveLink ( target->ip );
    std::vector<std::string> ips;
    RiBouncePlanResult r;
    std::string err;
    const int modes [3] = { RI_BOUNCE_PLAN_TRACE, RI_BOUNCE_PLAN_LOGS, RI_BOUNCE_PLAN_CHEAP };
    for ( int m = 0; m < 3; ++m ) {
        if ( !RiBouncePlanRoute ( target->ip, modes [m], 5, ips, r, err ) ) { error = "planner failed: " + err; return -1; }
        if ( r.hops.empty () || (int) r.hops.size () > 5 ) { error = "the planner picked no hops or too many"; return -1; }
        if ( ips.front () != ThePlayer ()->localhost.str () || ips.back () != target->ip.str () ) { error = "the planned route has the wrong ends"; return -1; }
        if ( !RiBounceCheckRoute ( ips, err ) ) { error = "the planner chose an unusable bounce: " + err; return -1; }
        for ( size_t i = 1; i + 1 < ips.size (); ++i )
            if ( ips [i] == s_offlineIp ) { error = "the planner used an offline server"; return -1; }
    }
    if ( RiBouncePlanRoute ( NULL, RI_BOUNCE_PLAN_TRACE, 5, ips, r, err ) ) { error = "planned without a target"; return -1; }

    // show it: route into the connection, large map with the planner open
    RiBouncePlanRoute ( target->ip, RI_BOUNCE_PLAN_TRACE, 6, ips, r, err );
    RiBounceRouteInfo info = RiBounceRouteInfoFor ( ips );
    RiSmokeLog ( "bounce: planned %d bounces to %s, trace about %s, %d ms", info.hops, target->name.c_str (),
                 RiBounceFormatSeconds ( info.traceSeconds ).c_str (), (int) info.latencyMs );
    if ( info.traceSeconds <= 0 || info.latencyMs <= 0 ) { error = "the route has no trace time or latency"; return -1; }
    Connection *c = ThePlayer ()->GetConnection ();
    c->Disconnect ();
    c->Reset ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    for ( size_t i = 1; i < ips.size (); ++i ) c->AddVLocation ( (char *) ips [i].c_str () );
    WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_LARGE );
    RiBouncePlannerOpen ();
    if ( !EclGetButton ( "ri_a4_bnc_status" ) || !EclGetButton ( "ri_a4_bnc_row 0" ) ) { error = "the planner panel shows no route"; return -1; }
    shot = "bounce-planner.bmp";
    return 1500;
}

int MapInfo ( std::string &shot, std::string &error )
{
    RiBouncePlannerClose ();
    RiBounceWorldMapUpdate ();
    Button *info = EclGetButton ( "ri_a4_bnc_info" );
    if ( !info || !info->caption || !*info->caption ) { error = "the map info line is empty"; return -1; }
    RiSmokeLog ( "bounce: map line '%s'", info->caption );
    shot = "bounce-map.bmp";
    return 1000;
}

// Last log on 'comp' written by the player, or NULL.
AccessLog *LastPlayerLog ( Computer *comp, int countBefore )
{
    for ( int i = comp->logbank.logs.Size () - 1; i >= countBefore && i >= 0; --i )
        if ( comp->logbank.logs.ValidIndex ( i ) && strcmp ( comp->logbank.logs.GetData ( i )->fromname, "PLAYER" ) == 0 )
            return comp->logbank.logs.GetData ( i );
    return NULL;
}

int s_paidBalance = 0;

int OwnedAndAnonymizer ( std::string &shot, std::string &error )
{
    WorldMapInterface::CreateWorldMapInterface ( WORLDMAP_SMALL );
    Connection *c = ThePlayer ()->GetConnection ();
    c->Disconnect (); c->Reset ();

    Computer *target = Find ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, s_offlineIp.c_str () );
    Computer *node = target ? Find ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, target->ip ) : NULL;
    if ( !target || !node || node == target ) { error = "no two machines for the owned-node test"; return -1; }
    ThePlayer ()->GiveLink ( target->ip ); ThePlayer ()->GiveLink ( node->ip );

    // an owned node slows the trace like admin x the botnet bonus
    int before = Player::TimeToTrace ( target->ip, node->ip );
    RiBotNode n; n.ip = node->ip; n.age = 0;
    RiC7Get ().nodes.push_back ( n );
    int after = Player::TimeToTrace ( target->ip, node->ip );
    RiSmokeLog ( "bounce: hop through %s: %d s, as a botnet node %d s", node->name.c_str (), before, after );
    if ( after <= before ) { error = "an owned node did not slow the trace"; return -1; }

    // rent the VPN: the first day is charged, the anonymizer service is on the black market
    int gwBefore = Player::TimeToTrace ( target->ip, ThePlayer ()->localhost );
    ThePlayer ()->rating.uplinkrating = 8;
    ThePlayer ()->ChangeBalance ( 20000, (char *) "smoke" );
    int balance = ThePlayer ()->GetBalance ();
    bool ok = false;
    std::string msg = RiBounceRent ( "vpn", &ok );
    if ( !ok || ThePlayer ()->GetBalance () != balance - RiBounceConf ().FindAnonymizer ( "vpn" )->dailyCost ) { error = "renting failed: " + msg; return -1; }
    if ( RiBlackMarket () && RiBounceInstallAnonymizerService () < 0 ) { error = "anonymizer service not installed on the black market"; return -1; }

    // dial gateway -> InterNIC -> node -> target
    int logsInternic = 0, logsNode = 0;
    Computer *internic = game->GetWorld ()->GetVLocation ( (char *) IP_INTERNIC )->GetComputer ();
    RiBounceGetState ().SetPatched ( IP_INTERNIC, false );
    logsInternic = internic->logbank.logs.Size ();
    logsNode = node->logbank.logs.Size ();
    c->AddVLocation ( (char *) IP_INTERNIC ); c->AddVLocation ( node->ip ); c->AddVLocation ( target->ip );
    std::string err;
    if ( !RiBounceCheckPlayerRoute ( err ) ) { error = "the test route was refused: " + err; return -1; }
    c->Connect ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    if ( RiBounceGetState ().liveAnon != "vpn" ) { error = "the connection did not take the anonymizer"; return -1; }
    int gwAfter = Player::TimeToTrace ( target->ip, ThePlayer ()->localhost );
    RiSmokeLog ( "bounce: gateway step %d s, through the VPN %d s", gwBefore, gwAfter );
    if ( gwAfter <= gwBefore ) { error = "the VPN did not slow the gateway step"; return -1; }
    AccessLog *first = LastPlayerLog ( internic, logsInternic );
    if ( !first || strcmp ( first->fromip, ThePlayer ()->localhost ) == 0 ) { error = "the first hop's log names the gateway despite the VPN"; return -1; }
    RiSmokeLog ( "bounce: first hop log from '%s'", first->fromip.c_str () );
    if ( LastPlayerLog ( node, logsNode ) ) { error = "the owned node kept a log"; return -1; }

    c->Disconnect (); c->Reset ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    RiC7Get ().nodes.pop_back ();

    // daily rent: make yesterday the last paid day, the tick charges again
    RiBounceGetState ().anonPaidDay = RiC7DayNow () - 1;
    s_paidBalance = ThePlayer ()->GetBalance ();
    return 1500;
}

int RentCharged ( std::string &shot, std::string &error )
{
    if ( RiBounceGetState ().anonPaidDay != RiC7DayNow () || ThePlayer ()->GetBalance () >= s_paidBalance ) { error = "the daily rent was not charged"; return -1; }
    bool ok = false;
    RiBounceRent ( "", &ok );
    if ( !ok || !RiBounceGetState ().anonymizer.empty () ) { error = "could not stop renting"; return -1; }
    RiSmokeLog ( "bounce: daily rent charged, rental stopped" );
    return 500;
}

int DropAndReroute ( std::string &shot, std::string &error )
{
    Connection *c = ThePlayer ()->GetConnection ();
    c->Disconnect (); c->Reset ();
    Computer *target = Find ( COMPUTER_TYPE_INTERNALSERVICESMACHINE, s_offlineIp.c_str () );
    if ( !target ) { error = "no target"; return -1; }
    std::vector<std::string> ips;
    RiBouncePlanResult r;
    std::string err;
    if ( !RiBouncePlanRoute ( target->ip, RI_BOUNCE_PLAN_TRACE, 3, ips, r, err ) || r.hops.size () < 2 ) { error = "could not plan a 3 hop route"; return -1; }
    for ( size_t i = 1; i < ips.size (); ++i ) c->AddVLocation ( (char *) ips [i].c_str () );
    c->Connect ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();

    // latency costs bandwidth
    double bw = RiBounceBandwidthNow ();
    RiSmokeLog ( "bounce: live route keeps %d%% bandwidth", (int) ( bw * 100 ) );
    if ( bw >= 1.0 || bw < RiBounceConf ().bwMinFactor ) { error = "the live route's bandwidth factor is wrong"; return -1; }

    // a hop drops: reroute replaces it in place and the connection stays up
    std::string dropped = ips [1];
    RiBounceGetState ().offlineUntil [dropped] = RiC7MinuteNow () + 120;
    RiBounceDropHop ( dropped.c_str () );
    if ( RiBounceGetState ().droppedIp != dropped ) { error = "the drop was not recorded"; return -1; }
    if ( !RiBounceReroute ( err ) ) { error = "reroute failed: " + err; return -1; }
    if ( !ThePlayer ()->IsConnected () || c->LocationIncluded ( (char *) dropped.c_str () ) || c->GetSize () != (int) ips.size () ) { error = "reroute did not replace the hop"; return -1; }
    if ( strcmp ( c->GetTarget (), target->ip ) != 0 ) { error = "reroute changed the target"; return -1; }
    RiSmokeLog ( "bounce: rerouted around %s through %s", dropped.c_str (), c->vlocations.GetData ( 1 ) );

    // another drop, and the countdown runs out: the connection goes
    RiBounceDropHop ( ips [2].c_str () );
    RiBounceGetState ().rerouteDeadline = RiBounceSecondNow () - 1;
    shot = "bounce-reroute.bmp";
    return 1500;
}

int DroppedOut ( std::string &shot, std::string &error )
{
    if ( ThePlayer ()->IsConnected () ) { error = "the connection survived an expired reroute countdown"; return -1; }
    if ( !RiBounceGetState ().droppedIp.empty () ) { error = "the drop was not cleared"; return -1; }
    // a login clears "patched"
    RiBounceGetState ().SetPatched ( "1.2.3.4", true );
    RiBounceOnLogin ( "1.2.3.4" );
    if ( RiBounceGetState ().IsPatched ( "1.2.3.4" ) ) { error = "a login did not clear the patched mark"; return -1; }
    RiBounceGetState ().SetPatched ( s_patchedIp, true );
    RiSmokeLog ( "bounce: expired countdown dropped the connection" );
    return 0;
}

int Stage ( int stage, std::string &shot, std::string &error )
{
    switch ( stage ) {
        case 0: return Knowledge ( shot, error );
        case 1: return Planner ( shot, error );
        case 2: return MapInfo ( shot, error );
        case 3: return OwnedAndAnonymizer ( shot, error );
        case 4: return RentCharged ( shot, error );
        case 5: return DropAndReroute ( shot, error );
        default: return DroppedOut ( shot, error );
    }
}

bool AfterLoad ( std::string &error )
{
    if ( !RiBounceGetState ().IsOffline ( s_offlineIp, RiC7MinuteNow () ) ) { error = "the outage did not survive the save"; return false; }
    if ( !RiBounceGetState ().IsPatched ( s_patchedIp ) ) { error = "the patched list did not survive the save"; return false; }
    RiSmokeLog ( "bounce after load: outage and patched list kept" );
    return true;
}

const RiSmokeMode kMode = { "bounce", Stage, AfterLoad, NULL, 0 };
RI_REGISTER_SMOKE_MODE ( kMode );

} // namespace
