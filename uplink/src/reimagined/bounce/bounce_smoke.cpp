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

#include "reimagined/difficulty/difficulty.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/routes/routes.h"
#include "reimagined/routes/routes_game.h"
#include "reimagined/c7/c7game.h"
#include "reimagined/c7/c7rules.h"
#include "reimagined/bounce/bounce_game.h"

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
    r.push_back ( ThePlayer ()->localhost );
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
    RiBounceGetState ().offlineUntil [internal->ip] = RiC7MinuteNow () + 600;
    if ( RiBounceCheckRoute ( Route ( IP_INTERNIC, internal->ip, target ), err ) ) { error = "an offline server was accepted"; return -1; }
    s_offlineIp = internal->ip;
    RiBounceGetState ().SetPatched ( IP_INTERNIC, true );
    s_patchedIp = IP_INTERNIC;
    if ( !RiBounceCheckRoute ( Route ( IP_INTERNIC, NULL, target ), err ) ) { error = "patching closed an open server"; return -1; }

    RiSmokeLog ( "bounce: knowledge checks passed (%s, %s)", internal->name, main ? main->name : "-" );
    return 0;
}

int Stage ( int stage, std::string &shot, std::string &error )
{
    switch ( stage ) {
        default: return Knowledge ( shot, error );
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
