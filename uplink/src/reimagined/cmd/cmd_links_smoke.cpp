// ReImagined: smoke mode "cmdlinks" for the links commands (cmd_links.cpp, docs/reimagined/COMMANDS.md).
// InterNIC's list of every server: filter it, add an address the agent does not know (it must land in the
// agent's links), refusals. Then the agent's own links screen on the gateway: delete that link, refuse InterNIC.

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/linksscreen.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

int s_phase = 0;
std::string s_ip;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
RiJson Ip ( const std::string &ip ) { return RiJson::Object ().Set ( "ip", RiJson::Str ( ip ) ); }

int LinksScreenOf ( Computer *c, int type )
{
    for ( int i = 0; i < c->screens.Size (); ++i ) {
        LinksScreen *ls = dynamic_cast<LinksScreen *> ( c->GetComputerScreen ( i ) );
        if ( ls && ls->SCREENTYPE == type ) return i;
    }
    return -1;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    switch ( s_phase ) {
    case 0: {
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "link.add", Ip ( "1.2.3.4" ) ) ) == "", "link.add off a links screen not refused" );
        VLocation *vl = game->GetWorld ()->GetVLocation ( IP_INTERNIC );
        Computer *c = vl ? vl->GetComputer () : NULL;
        FAILIF ( !c, "no InterNIC" );
        RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( IP_INTERNIC ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
        FAILIF ( !r.GetBool ( "ok", false ), "connect: %s", W ( r ).c_str () );
        int all = LinksScreenOf ( c, LINKSSCREENTYPE_ALLLINKS );
        FAILIF ( all < 0, "InterNIC has no list of every server" );
        game->GetInterface ()->GetRemoteInterface ()->RunScreen ( all, c );
        RiJson list = Run ( "remote.links" );
        const RiJson *items = Res ( list ).Get ( "items" );
        FAILIF ( !list.GetBool ( "ok", false ) || Res ( list ).GetString ( "type", "" ) != "all" || !items || items->items.size () < 20, "remote.links: %s", W ( list ).c_str () );
        // an address the agent does not know, well down the list so the screen has to scroll to it
        for ( size_t i = items->items.size () / 2; i < items->items.size () && s_ip.empty (); ++i )
            if ( !items->items [i].GetBool ( "known", true ) && !items->items [i].GetString ( "computer", "" ).empty () ) s_ip = items->items [i].GetString ( "ip", "" );
        FAILIF ( s_ip.empty (), "every address is known" );
        std::string name = game->GetWorld ()->GetVLocation ( s_ip.c_str () )->GetComputer ()->name.str ();
        RiJson f = Run ( "remote.links", RiJson::Object ().Set ( "filter", RiJson::Str ( name ) ) );
        const RiJson *fitems = Res ( f ).Get ( "items" );
        FAILIF ( !fitems || fitems->items.empty () || fitems->items.size () >= items->items.size (), "filter '%s' left %d of %d rows",
                 name.c_str (), fitems ? (int) fitems->items.size () : -1, (int) items->items.size () );
        Run ( "remote.links", RiJson::Object ().Set ( "filter", RiJson::Str ( "" ) ) );
        FAILIF ( Code ( Run ( "link.add", Ip ( "no.such.address" ) ) ) != "no_link", "an unlisted address not refused" );
        FAILIF ( Code ( Run ( "link.delete", Ip ( s_ip ) ) ) != "wrong_screen", "link.delete on InterNIC's list not refused" );
        RiJson add = Run ( "link.add", Ip ( s_ip ) );
        FAILIF ( !add.GetBool ( "ok", false ) || !p->HasLink ( s_ip.c_str () ), "link.add %s: %s", s_ip.c_str (), W ( add ).c_str () );
        FAILIF ( Code ( Run ( "link.add", Ip ( s_ip ) ) ) != "known", "adding it again not refused" );
        Run ( "connection.disconnect" );                            // back on the gateway: the agent's own links
        s_phase = 1;
        return 500;
    }
    case 1: {
        Run ( "remote.back" );                                      // past "connection terminated", as clicking it does
        RiJson list = Run ( "remote.links" );
        FAILIF ( !list.GetBool ( "ok", false ) || Res ( list ).GetString ( "type", "" ) != "player", "own links: %s on %s", W ( list ).c_str (), W ( Run ( "remote.screen" ) ).c_str () );
        FAILIF ( Code ( Run ( "link.add", Ip ( s_ip ) ) ) != "wrong_screen", "link.add on own links not refused" );
        FAILIF ( Code ( Run ( "link.delete", Ip ( IP_INTERNIC ) ) ) != "protected", "deleting InterNIC not refused" );
        RiJson del = Run ( "link.delete", Ip ( s_ip ) );
        FAILIF ( !del.GetBool ( "ok", false ) || p->HasLink ( s_ip.c_str () ), "link.delete %s: %s", s_ip.c_str (), W ( del ).c_str () );
        RiSmokeLog ( "cmdlinks: added %s from InterNIC and deleted it from the agent's links", s_ip.c_str () );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdlinks", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
