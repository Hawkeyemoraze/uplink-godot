// ReImagined: bounce routing, game side. See bounce_game.h.

#include <stdio.h>
#include <string.h>

#include <string>
#include <vector>

#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"

#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/security.h"
#include "world/computer/securitysystem.h"

#include "reimagined/core/saveext.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/difficulty/difficulty.h"
#include "reimagined/localization/localization.h"
#include "reimagined/routes/routes.h"
#include "reimagined/c7/c7game.h"
#include "reimagined/c7/c7rules.h"
#include "reimagined/pentest/pentest.h"
#include "reimagined/bounce/bounce_game.h"

// ---- config and state ----------------------------------------------------------------------

static RiBounceConfig g_conf;
static bool           g_confLoaded = false;
static RiBounceState  g_state;

static void DataFileFn ( const RiJson &root, const std::string &source, int, void * )
{
    std::vector<std::string> warnings;
    g_conf.Apply ( root, source, warnings );
    for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "DATA : %s\n", warnings [i].c_str () );
}

const RiBounceConfig &RiBounceConf ()
{
    if ( !g_confLoaded ) {
        g_confLoaded = true;
        g_conf.Reset ();
        RiForEachDataFile ( "data/bounce/", DataFileFn, NULL );
    }
    return g_conf;
}

RiBounceState &RiBounceGetState () { return g_state; }

bool RiBounceEnforced () { return RiDiff ( "bounce_knowledge" ) >= 0.5f; }

static void Bounce_Save  ( FILE *file )               { g_state.Save ( file ); }
static bool Bounce_Load  ( FILE *file, int version )  { return g_state.Load ( file, version ); }
static void Bounce_Reset ()                           { g_state.Reset (); }

RI_REGISTER_SAVE_EXTENSION ( "A4.bounce", RI_BOUNCE_STATE_VERSION, Bounce_Save, Bounce_Load, Bounce_Reset );

// ---- facts ------------------------------------------------------------------------------------

static Computer *ComputerAt ( const char *ip )
{
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) ip );
    return vl ? vl->GetComputer () : NULL;
}

int RiBounceOwned ( const char *ip )
{
    if ( !ip || !*ip ) return RI_BOUNCE_OWN_NONE;
    if ( RiBotFindNode ( ip ) >= 0 ) return RI_BOUNCE_OWN_BOTNET;

    const RiPentestState &pt = RiPentestGetState ();
    for ( size_t a = 0; a < pt.audits.size (); ++a ) {
        if ( pt.audits [a].ip != ip ) continue;
        for ( size_t f = 0; f < pt.audits [a].findings.size (); ++f ) {
            int s = pt.audits [a].findings [f].state;
            if ( s == RI_PT_FS_WITHHELD || s == RI_PT_FS_SOLD ) return RI_BOUNCE_OWN_BACKDOOR;
        }
    }

    std::string prefix = std::string ( ip ) + "|";
    const RiC7State &c7 = RiC7Get ();
    for ( size_t i = 0; i < c7.implants.size (); ++i )
        for ( size_t d = 0; d < c7.implants [i].doors.size (); ++d )
            if ( c7.implants [i].doors [d].compare ( 0, prefix.size (), prefix ) == 0 ) return RI_BOUNCE_OWN_BACKDOOR;

    return RI_BOUNCE_OWN_NONE;
}

static bool FrontScreenNeedsLogin ( Computer *comp )
{
    ComputerScreen *cs = comp->GetComputerScreen ( 0 );
    if ( !cs ) return false;
    switch ( cs->GetOBJECTID () ) {
        case OID_GENERICSCREEN:
        case OID_MESSAGESCREEN:
        case OID_MENUSCREEN:
        case OID_LINKSSCREEN:
        case OID_BBSSCREEN:
            return false;
        default:
            return true;
    }
}

RiBounceFacts RiBounceFactsFor ( const char *ip, const char *targetIp )
{
    RiBounceFacts f;
    f.ip = ip ? ip : "";
    Player *player = game->GetWorld ()->GetPlayer ();
    VLocation *vl = game->GetWorld ()->GetVLocation ( (char *) f.ip.c_str () );
    Computer *comp = vl ? vl->GetComputer () : NULL;

    f.known = vl && player->HasLink ( (char *) f.ip.c_str () );
    if ( vl ) { f.x = vl->x; f.y = vl->y; }
    if ( comp ) {
        f.type = comp->TYPE;
        f.frontLogin = FrontScreenNeedsLogin ( comp );
        for ( int i = 0; i < comp->security.NumSystems (); ++i ) {
            SecuritySystem *ss = comp->security.GetSystem ( i );
            if ( ss ) f.guard += ss->level;
        }
        Company *co = game->GetWorld ()->GetCompany ( comp->companyname );
        f.government = co && co->TYPE == COMPANYTYPE_GOVERNMENT;
    }
    f.access = player->HasAccount ( (char *) f.ip.c_str () );
    f.remembered = RiCredGet ( f.ip.c_str () ) != NULL;
    f.owned = RiBounceOwned ( f.ip.c_str () );
    f.patched = g_state.IsPatched ( f.ip );
    f.offline = g_state.IsOffline ( f.ip, RiC7MinuteNow () );
    if ( targetIp && *targetIp && vl && ComputerAt ( targetIp ) && f.ip != targetIp )
        f.traceSeconds = Player::TimeToTrace ( (char *) targetIp, (char *) f.ip.c_str () );
    return f;
}

// ---- route checks ---------------------------------------------------------------------------------

std::string RiBounceReasonText ( int reason, const char *ip )
{
    Computer *comp = ComputerAt ( ip );
    std::string who = comp ? comp->name : ( ip ? ip : "" );
    const char *why;
    switch ( reason ) {
        case RI_BOUNCE_OK:        return "";
        case RI_BOUNCE_UNKNOWN:   why = UT ( "reimagined.bounce.why_unknown", "you have not discovered this server, so you cannot bounce through it." ); break;
        case RI_BOUNCE_NEEDLOGIN: why = UT ( "reimagined.bounce.why_login", "you need a login here to bounce through it: an account, a code, or your own node." ); break;
        case RI_BOUNCE_NEEDADMIN: why = UT ( "reimagined.bounce.why_admin", "only admin access or your own node here lets you bounce through it." ); break;
        case RI_BOUNCE_OFFLINE:   why = UT ( "reimagined.bounce.why_offline", "this server is offline." ); break;
        default:                  why = "?"; break;
    }
    return who + ": " + why;
}

bool RiBounceCheckRoute ( const std::vector<std::string> &ips, std::string &err )
{
    err.clear ();
    const RiBounceConfig &c = RiBounceConf ();
    bool enforce = RiBounceEnforced ();
    for ( size_t i = 1; i + 1 < ips.size (); ++i ) {
        RiBounceFacts f = RiBounceFactsFor ( ips [i].c_str (), NULL );
        int r = RiBounceCheck ( c, f, enforce );
        if ( r != RI_BOUNCE_OK ) {
            err = RiBounceReasonText ( r, ips [i].c_str () );
            return false;
        }
    }
    return true;
}

bool RiBounceCheckPlayerRoute ( std::string &err )
{
    std::vector<std::string> ips;
    Connection *c = game->GetWorld ()->GetPlayer ()->GetConnection ();
    for ( int i = 0; i < c->vlocations.Size (); ++i )
        if ( c->vlocations.ValidIndex ( i ) ) ips.push_back ( c->vlocations.GetData ( i ) );
    return RiBounceCheckRoute ( ips, err );
}
