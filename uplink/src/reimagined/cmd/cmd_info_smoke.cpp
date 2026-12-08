// ReImagined: smoke mode "cmdinfo" for the info / market / board commands (cmd_info.cpp, docs/reimagined/COMMANDS.md).
// Security off, trace off and the screens opened directly (forced: the test is the commands, not getting in):
//   stage 0  stock market: shares.list, shares.filter, shares.open, share.view, share.trade buy + sell, remote.back
//   stage 1  a public access server's company page: companyinfo.view, companyinfo.addlink (the link is given)
//   stage 2  Uplink Internal Services' mission board: bbs.view, bbs.contact, contact.view, contact.ask
//            (a question, then OK, agreed. takes the mission)
//   stage 3  the employer's answer has typed in

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/data/data.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/securitysystem.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/shareslistscreen.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/market/market_game.h"
#include "reimagined/missions/hubs.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
RiJson Obj () { return RiJson::Object (); }

void Open ( Computer *c )
{
    for ( int i = 0; i < c->security.NumSystems (); ++i ) if ( c->security.GetSystem ( i ) ) c->security.GetSystem ( i )->Disable ();
    c->SetTraceSpeed ( -1 );
}

bool ConnectTo ( Player *p, Computer *c, std::string &error )
{
    if ( p->IsConnected () ) Run ( "connection.disconnect" );
    Open ( c );
    p->GiveLink ( c->ip );
    RiJson r = Run ( "connection.connect", Obj ().Set ( "ip", RiJson::Str ( c->ip.str () ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
    if ( !r.GetBool ( "ok", false ) ) { error = "connect " + c->name.str () + ": " + W ( r ); return false; }
    return true;
}

void GoTo ( Computer *c, int screen, int level )
{
    RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
    ri->security_level = level;
    ri->RunScreen ( screen, c );
}

// The first screen of computer c that is a generic screen of 'type' (or, type < 0, a share list / BBS).
int ScreenOf ( Computer *c, int type )
{
    for ( int i = 0; i < c->screens.Size (); ++i ) {
        ComputerScreen *cs = c->GetComputerScreen ( i );
        if ( !cs ) continue;
        if ( type == SCREEN_SHARESLISTSCREEN && dynamic_cast<SharesListScreen *> ( cs ) ) return i;
        if ( type == SCREEN_BBSSCREEN && dynamic_cast<BBSScreen *> ( cs ) ) return i;
        GenericScreen *g = dynamic_cast<GenericScreen *> ( cs );
        if ( g && g->SCREEN_TYPE == type ) return i;
    }
    return -1;
}

std::string Lower ( std::string s ) { for ( size_t i = 0; i < s.size (); ++i ) s [i] = (char) tolower ( (unsigned char) s [i] ); return s; }

std::string ScreenKind () { return Res ( Run ( "remote.screen" ) ).GetString ( "kind", "" ); }

int s_missionsBefore = 0;
std::string s_asked;

int Stage_Market ( Player *p, std::string &error )
{
    Computer *c = game->GetWorld ()->GetComputer ( "International Stock Market System" );
    FAILIF ( !c, "no stock market" );
    if ( p->IsConnected () ) Run ( "connection.disconnect" );
    FAILIF ( Code ( Run ( "shares.list" ) ) != "not_connected", "shares.list while idle not refused: %s", W ( Run ( "shares.list" ) ).c_str () );
    if ( !ConnectTo ( p, c, error ) ) return -1;
    int list = ScreenOf ( c, SCREEN_SHARESLISTSCREEN );
    FAILIF ( list < 0, "no share list on the stock market" );
    FAILIF ( Code ( Run ( "share.view" ) ) != "wrong_screen", "share.view off the share view not refused" );
    GoTo ( c, list, 2 );
    RiJson l = Run ( "shares.list" );
    const RiJson *items = Res ( l ).Get ( "items" );
    FAILIF ( !l.GetBool ( "ok", false ) || !items || items->items.size () < 2, "shares.list: %s", W ( l ).c_str () );
    // a company that trades; the list shows its price
    std::string pick;
    for ( size_t i = 0; i < items->items.size () && pick.empty (); ++i ) {
        std::string n = items->items [i].GetString ( "company", "" );
        Company *co = game->GetWorld ()->GetCompany ( n.c_str () );
        FAILIF ( !co || items->items [i].GetInt ( "price", -1 ) != co->GetSharePrice (), "row %d: %s", (int) i, W ( items->items [i] ).c_str () );
        if ( RiMarketCanTrade ( n.c_str () ) && co->GetSharePrice () > 0 ) pick = n;
    }
    FAILIF ( pick.empty (), "no listed company trades" );
    if ( Res ( l ).GetBool ( "can_filter", false ) ) {
        RiJson f = Run ( "shares.filter", Obj ().Set ( "text", RiJson::Str ( Lower ( pick ) ) ) );
        const RiJson *fi = Res ( f ).Get ( "items" );
        FAILIF ( !f.GetBool ( "ok", false ) || !fi || fi->items.empty () || fi->items.size () >= items->items.size (), "shares.filter %s: %s", pick.c_str (), W ( f ).c_str () );
        bool has = false;
        for ( size_t i = 0; i < fi->items.size (); ++i ) has = has || fi->items [i].GetString ( "company", "" ) == pick;
        FAILIF ( !has, "the filter dropped %s", pick.c_str () );
    }
    FAILIF ( Code ( Run ( "shares.open", Obj ().Set ( "company", RiJson::Str ( "No Such Company" ) ) ) ) != "not_listed", "unknown company not refused" );
    RiJson o = Run ( "shares.open", Obj ().Set ( "company", RiJson::Str ( pick ) ) );
    FAILIF ( !o.GetBool ( "ok", false ) || Res ( o ).GetString ( "company", "" ) != pick || ScreenKind () != "sharesview", "shares.open %s: %s", pick.c_str (), W ( o ).c_str () );
    const RiJson *hist = Res ( o ).Get ( "history" );
    Company *co = game->GetWorld ()->GetCompany ( pick.c_str () );
    FAILIF ( !hist || hist->items.size () != 12 || hist->items [0].GetInt ( "price", -1 ) != co->GetSharePrice ( co->GetShareLastMonthSet () ), "history: %s", W ( o ).c_str () );
    // buy and sell 10 through the screen's buttons; the player's holding is what changes
    char why [] = "Smoke test: cmdinfo";
    p->ChangeBalance ( 10 * co->GetSharePrice () * 3 + 100000, why );
    int owned = p->NumSharesOwned ( pick.c_str () );
    FAILIF ( owned < 10 && Code ( Run ( "share.trade", Obj ().Set ( "action", RiJson::Str ( "sell" ) ) ) ) != "no_shares", "selling nothing not refused" );
    FAILIF ( Code ( Run ( "share.trade", Obj ().Set ( "action", RiJson::Str ( "hold" ) ) ) ) != "bad_args", "a bad action not refused" );
    RiJson b = Run ( "share.trade", Obj ().Set ( "action", RiJson::Str ( "buy" ) ) );
    FAILIF ( !b.GetBool ( "ok", false ) || p->NumSharesOwned ( pick.c_str () ) != owned + 10 || Res ( b ).GetInt ( "owned", -1 ) != owned + 10, "buy: %s", W ( b ).c_str () );
    RiJson s = Run ( "share.trade", Obj ().Set ( "action", RiJson::Str ( "sell" ) ) );
    FAILIF ( !s.GetBool ( "ok", false ) || p->NumSharesOwned ( pick.c_str () ) != owned, "sell: %s, own %d", W ( s ).c_str (), p->NumSharesOwned ( pick.c_str () ) );
    // Close goes back to the list, and the list's Close to the menu
    RiJson back = Run ( "remote.back" );
    FAILIF ( !back.GetBool ( "ok", false ) || ScreenKind () != "shareslist", "back from the share view: %s", W ( back ).c_str () );
    RiJson back2 = Run ( "remote.back" );
    FAILIF ( !back2.GetBool ( "ok", false ) || ScreenKind () == "shareslist", "back from the share list: %s", W ( back2 ).c_str () );
    RiSmokeLog ( "cmdinfo: %d shares listed, traded 10 of %s", (int) items->items.size (), pick.c_str () );
    return 0;
}

int Stage_Company ( Player *p, std::string &error )
{
    DArray <Computer *> *all = game->GetWorld ()->computers.ConvertToDArray ();
    Computer *pas = NULL;
    Person *boss = NULL;
    int screen = -1;
    for ( int i = 0; i < all->Size () && !pas; ++i ) {
        Computer *c = all->ValidIndex ( i ) ? all->GetData ( i ) : NULL;
        if ( !c ) continue;
        int sc = ScreenOf ( c, SCREEN_COMPANYINFO );
        Company *co = sc >= 0 ? game->GetWorld ()->GetCompany ( c->companyname.c_str () ) : NULL;
        Person *b = co ? game->GetWorld ()->GetPerson ( co->boss.c_str () ) : NULL;
        Person *a = co ? game->GetWorld ()->GetPerson ( co->administrator.c_str () ) : NULL;
        if ( b && a && b->phonenumber.str () != " " && !p->HasLink ( b->phonenumber.c_str () ) ) { pas = c; boss = b; screen = sc; }
    }
    delete all;
    FAILIF ( !pas, "no company info screen with a listed director" );
    if ( !ConnectTo ( p, pas, error ) ) return -1;
    GoTo ( pas, screen, 10 );
    RiJson v = Run ( "companyinfo.view" );
    const RiJson *md = Res ( v ).Get ( "md" );
    FAILIF ( !v.GetBool ( "ok", false ) || !md || md->GetString ( "name", "" ) != boss->name.str () || !md->GetBool ( "can_add", false )
             || md->GetString ( "tel", "" ) != boss->phonenumber.str () || md->GetString ( "email", "" ).find ( '@' ) == std::string::npos,
             "companyinfo.view: %s", W ( v ).c_str () );
    FAILIF ( Code ( Run ( "companyinfo.addlink", Obj ().Set ( "who", RiJson::Str ( "ceo" ) ) ) ) != "bad_args", "a bad who not refused" );
    RiJson a = Run ( "companyinfo.addlink", Obj ().Set ( "who", RiJson::Str ( "md" ) ) );
    FAILIF ( !a.GetBool ( "ok", false ) || !p->HasLink ( boss->phonenumber.c_str () ) || Res ( a ).Get ( "md" )->GetBool ( "can_add", true )
             || !Res ( a ).Get ( "md" )->GetBool ( "in_links", false ), "addlink md: %s", W ( a ).c_str () );
    FAILIF ( Code ( Run ( "companyinfo.addlink", Obj ().Set ( "who", RiJson::Str ( "md" ) ) ) ) != "already_known", "adding twice not refused" );
    RiSmokeLog ( "cmdinfo: %s: added %s (%s)", pas->name.c_str (), boss->name.c_str (), boss->phonenumber.c_str () );
    return 0;
}

int Stage_Board ( Player *p, std::string &error )
{
    Computer *c = game->GetWorld ()->GetComputer ( NAME_UPLINKINTERNALSERVICES );
    FAILIF ( !c, "no Uplink Internal Services System" );
    if ( !ConnectTo ( p, c, error ) ) return -1;
    int bbs = ScreenOf ( c, SCREEN_BBSSCREEN );
    FAILIF ( bbs < 0, "no BBS screen" );
    GoTo ( c, bbs, 10 );
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    FAILIF ( !cu, "no Uplink company" );
    int hub = RiHubCurrent ();
    // a contract on this board the agent may read and contact about (forced: rating and type)
    Mission *m = NULL;
    for ( int tries = 0; tries < 5 && !m; ++tries ) {
        for ( int v = 0; v < RiHubCount ( cu, hub ) && !m; ++v ) {
            Mission *x = RiHubMission ( cu, hub, v );
            if ( x && !( x->TYPE == MISSION_TRACEUSER && x->completionA.str () == "PLAYER" ) && x->difficulty <= 20 ) m = x;
        }
        if ( !m ) MissionGenerator::GenerateMission ();
    }
    FAILIF ( !m, "no contract on the board" );
    m->minuplinkrating = p->rating.uplinkrating > 0 ? p->rating.uplinkrating - 1 : 0;      // readable (and below the rating if it can be: no "cleaner record" refusal)
    int index = cu->missions.FindData ( m );
    FAILIF ( Code ( Run ( "contact.view" ) ) != "wrong_screen", "contact.view on the board not refused" );
    RiJson v = Run ( "bbs.view" );
    const RiJson *items = Res ( v ).Get ( "items" );
    bool listed = false;
    for ( size_t i = 0; items && i < items->items.size (); ++i )
        if ( items->items [i].GetInt ( "index", -1 ) == index ) listed = !items->items [i].GetString ( "details", "" ).empty ();
    FAILIF ( !v.GetBool ( "ok", false ) || !listed, "bbs.view does not show contract %d with details: %s", index, W ( v ).c_str () );
    FAILIF ( Code ( Run ( "bbs.contact", Obj ().Set ( "index", RiJson::Num ( 100000 ) ) ) ) != "no_mission", "a bad index not refused" );
    RiJson ct = Run ( "bbs.contact", Obj ().Set ( "index", RiJson::Num ( index ) ) );
    const RiJson *qs = Res ( ct ).Get ( "questions" );
    FAILIF ( !ct.GetBool ( "ok", false ) || ScreenKind () != "contact" || !qs || qs->items.size () != 8, "bbs.contact: %s", W ( ct ).c_str () );
    FAILIF ( Res ( ct ).Get ( "mission" ) == NULL || Res ( ct ).Get ( "mission" )->GetString ( "employer", "" ) != m->employer.str (), "contact mission: %s", W ( ct ).c_str () );
    RiJson cv = Run ( "contact.view" );
    FAILIF ( !cv.GetBool ( "ok", false ), "contact.view: %s", W ( cv ).c_str () );
    FAILIF ( Code ( Run ( "contact.ask", Obj ().Set ( "index", RiJson::Num ( 42 ) ) ) ) != "no_question", "a bad question not refused" );
    RiJson q = Run ( "contact.ask", Obj ().Set ( "index", RiJson::Num ( 0 ) ) );
    FAILIF ( !q.GetBool ( "ok", false ) || Res ( q ).GetBool ( "left", true ), "contact.ask 0: %s", W ( q ).c_str () );
    s_asked = Res ( q ).GetString ( "asked", "" );
    FAILIF ( s_asked.empty (), "no question text: %s", W ( q ).c_str () );
    s_missionsBefore = p->missions.Size ();
    return 0;
}

// The question and the answer type in over time; then OK, agreed. takes the mission.
int s_wait = 0;
int Stage_Agree ( Player *p, std::string &error )
{
    RiJson cv = Run ( "contact.view" );
    FAILIF ( !cv.GetBool ( "ok", false ), "contact.view: %s", W ( cv ).c_str () );
    const RiJson *lines = Res ( cv ).Get ( "lines" );
    const RiJson *pending = Res ( cv ).Get ( "pending" );
    bool shown = false;
    for ( size_t i = 0; lines && i < lines->items.size (); ++i ) shown = shown || lines->items [i].string.find ( s_asked ) != std::string::npos;
    if ( !shown || ( pending && !pending->items.empty () ) || Res ( cv ).GetBool ( "typing", false ) ) {
        FAILIF ( ++s_wait > 60, "the question never typed in: %s", W ( cv ).c_str () );
        return 1;
    }
    int agree = -1;
    const RiJson *qs = Res ( cv ).Get ( "questions" );
    for ( size_t i = 0; qs && i < qs->items.size (); ++i ) if ( qs->items [i].GetString ( "text", "" ) == "OK, agreed." ) agree = qs->items [i].GetInt ( "index", -1 );
    FAILIF ( agree < 0, "no OK, agreed.: %s", W ( cv ).c_str () );
    RiJson a = Run ( "contact.ask", Obj ().Set ( "index", RiJson::Num ( agree ) ) );
    FAILIF ( !a.GetBool ( "ok", false ) || !Res ( a ).GetBool ( "accepted", false ) || !Res ( a ).GetBool ( "left", false ), "agree: %s", W ( a ).c_str () );
    FAILIF ( p->missions.Size () != s_missionsBefore + 1 || ScreenKind () != "bbs", "the mission was not taken (%d -> %d), screen %s", s_missionsBefore, p->missions.Size (), ScreenKind ().c_str () );
    RiSmokeLog ( "cmdinfo: asked '%s', then agreed; %d missions", s_asked.c_str (), p->missions.Size () );
    Run ( "connection.disconnect" );
    return 0;
}

int s_step = 0;
int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    int r = 0;
    switch ( s_step ) {
        case 0: r = Stage_Market ( p, error ); break;
        case 1: r = Stage_Company ( p, error ); break;
        case 2: r = Stage_Board ( p, error ); break;
        case 3: r = Stage_Agree ( p, error ); if ( r == 1 ) return 250; break;
        default: return 0;
    }
    if ( r < 0 ) return -1;
    ++s_step;
    return s_step > 3 ? 0 : 300;
}

const RiSmokeMode kMode = { "cmdinfo", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
