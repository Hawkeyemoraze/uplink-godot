// ReImagined: the company info, contact, mission board and share screens as commands (docs/reimagined/COMMANDS.md),
// for the Godot Browser's info / market / shop panels.
//   companyinfo.view     a public access server's company page: managing director, administrator, industry
//   companyinfo.addlink  the page's "add this phone number" button by the director or the administrator
//   contact.view         the employer conference reached from the BBS's Contact: lines, questions, the mission
//   contact.ask          press one of the conference's questions (Why so much money? ... OK, agreed. / No thanks.)
//   bbs.view             the mission board screen shown: its hub and its contracts in screen order, with details
//   bbs.contact          select a contract on the board and press Contact (opens the conference)
//   shares.list          the share list screen: companies as listed (after its filter), price, change, owned
//   shares.filter        type into the list's filter box and press Filter
//   shares.open          click a company on the list (opens the share view screen)
//   share.view           the share view screen: company, the 12 monthly prices it lists, owned, paid, profit
//   share.trade          the share view's Buy / Sell (10 shares a click)
// News, rankings, software and hardware sales already have commands (news.list, uplink.rankings, shop.*,
// hardware.*); accepting a contract is mission.accept. Smoke mode "cmdinfo".
//
// Every action presses the screen's own button (Eclipse MouseUp), so a command and a click do the same thing.

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/bbsscreen_interface.h"
#include "interface/remoteinterface/contactscreen_interface.h"
#include "interface/remoteinterface/shareslistscreen_interface.h"
#include "interface/remoteinterface/sharesviewscreen_interface.h"
#include "world/world.h"
#include "world/person.h"
#include "world/player.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/shareslistscreen.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/industry/industry.h"
#include "reimagined/market/market_game.h"
#include "reimagined/missions/hubs.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

std::string Trim ( std::string s )
{
    while ( !s.empty () && ( s [s.size () - 1] == ' ' || s [s.size () - 1] == '\n' || s [s.size () - 1] == '\r' ) ) s.erase ( s.size () - 1 );
    while ( !s.empty () && ( s [0] == ' ' || s [0] == '\n' ) ) s.erase ( 0, 1 );
    return s;
}

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// Private interface state, read (and for the list offset / board selection, set as a click would).
struct ContactPeek : ContactScreenInterface
{
    static Mission *MissionOf ( ContactScreenInterface *c ) { return c->*( &ContactPeek::mission ); }
    static int  Questions ( ContactScreenInterface *c )     { return c->*( &ContactPeek::numquestions ); }
    static bool Waiting   ( ContactScreenInterface *c )     { return c->*( &ContactPeek::waiting ); }
    static LList <char *> &Queue ( ContactScreenInterface *c ) { return c->*( &ContactPeek::messagequeue ); }
};
struct BbsPeek : BBSScreenInterface
{
    static int  Selected ()        { return currentselect; }
    static void Select ( int v )   { currentselect = v; }
};
struct SharesListPeek : SharesListScreenInterface
{
    static LList <const char *> &List ( SharesListScreenInterface *s ) { return s->*( &SharesListPeek::filteredlist ); }
    static void Offset ( int o ) { baseoffset = o; }
};
struct SharesViewPeek : SharesViewScreenInterface
{
    static std::string Company ( SharesViewScreenInterface *s ) { return Str ( ( s->*( &SharesViewPeek::companyname ) ).c_str () ); }
};

struct Shown
{
    int type;
    RemoteInterfaceScreen *ui;
    Computer *comp;
};

bool Locate ( Shown &s, RiCmdReply &reply, int want, const char *what )
{
    s.type = -1; s.ui = NULL; s.comp = NULL;
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    s.ui = ScreenPeek::Of ( Remote () );
    if ( !s.ui || !s.ui->IsVisible () ) return reply.Fail ( "not_ready", "no remote screen is shown" );
    s.type = s.ui->ScreenID ();
    ComputerScreen *cs = s.ui->GetComputerScreen ();
    s.comp = cs ? cs->GetComputer () : NULL;
    if ( !s.comp ) return reply.Fail ( "not_ready", "the screen has no computer" );
    if ( s.type != want ) return reply.Fail ( "wrong_screen", std::string ( "open " ) + what + " first" );
    return true;
}

std::string Caption ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    return b && b->caption ? b->caption : "";
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

Player *ThePlayer () { return game->GetWorld ()->GetPlayer (); }

// ---- companyinfo.view / companyinfo.addlink ----

RiJson PersonJson ( const char *prefix, Person *who )
{
    char n [64], e [64], t [64], a [64];
    snprintf ( n, sizeof ( n ), "companyscreen_%s", prefix );
    snprintf ( e, sizeof ( e ), "companyscreen_%semail", prefix );
    snprintf ( t, sizeof ( t ), "companyscreen_%stel", prefix );
    snprintf ( a, sizeof ( a ), "companyscreen_%sadd", prefix );
    std::string tel = Trim ( Caption ( t ) );
    if ( tel.compare ( 0, 5, "tel. " ) == 0 ) tel.erase ( 0, 5 );
    std::string phone = who ? Trim ( who->phonenumber.str () ) : "";
    return RiJson::Object ().Set ( "name", RiJson::Str ( Trim ( Caption ( n ) ) ) ).Set ( "email", RiJson::Str ( Trim ( Caption ( e ) ) ) )
        .Set ( "tel", RiJson::Str ( tel ) ).Set ( "can_add", RiJson::Bool ( EclGetButton ( a ) != NULL ) )
        .Set ( "in_links", RiJson::Bool ( !phone.empty () && ThePlayer ()->HasLink ( phone.c_str () ) ) );
}

void CompanyView ( const Shown &s, RiJson &out )
{
    std::string name = Str ( s.comp->companyname.c_str () );
    Company *c = game->GetWorld ()->GetCompany ( name.c_str () );
    Person *boss = c ? game->GetWorld ()->GetPerson ( c->boss.c_str () ) : NULL;
    Person *admin = c ? game->GetWorld ()->GetPerson ( c->administrator.c_str () ) : NULL;
    Button *ind = EclGetButton ( (char *) "companyscreen_industry" );
    out.Set ( "company", RiJson::Str ( name ) ).Set ( "computer", RiJson::Str ( s.comp->name.str () ) )
       .Set ( "md", PersonJson ( "md", boss ) ).Set ( "admin", PersonJson ( "admin", admin ) )
       .Set ( "industry", RiJson::Str ( Str ( RiIndustryNameOf ( name.c_str () ) ) ) )
       .Set ( "industry_line", RiJson::Str ( ind && ind->caption ? Trim ( ind->caption ) : std::string () ) )
       .Set ( "industry_about", RiJson::Str ( ind && ind->tooltip ? Trim ( ind->tooltip ) : std::string () ) )
       .Set ( "back", RiJson::Bool ( EclGetButton ( (char *) "companyscreen_back" ) != NULL ) );
}

bool Cmd_CompanyView ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_COMPANYINFO, "a company info screen (a public access server)" ) ) return false;
    CompanyView ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "companyinfo.view", Cmd_CompanyView, "", RI_CMD_NEEDS_GAME,
                      "The company info screen: company, md and admin {name, email, tel, can_add, in_links}, industry, back" );

bool Cmd_CompanyAddLink ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_COMPANYINFO, "a company info screen (a public access server)" ) ) return false;
    std::string who = args.GetString ( "who", "" );
    if ( who != "md" && who != "admin" ) return reply.Fail ( "bad_args", "who is md or admin" );
    std::string button = "companyscreen_" + who + "add";
    if ( !EclGetButton ( (char *) button.c_str () ) ) return reply.Fail ( "already_known", "that phone number is already in your links (or unlisted)" );
    Click ( button.c_str () );                       // MdAddClick / AdminAddClick: the link, then the button goes
    Shown after;
    if ( !Locate ( after, reply, SCREEN_COMPANYINFO, "a company info screen" ) ) return false;
    CompanyView ( after, reply.result );
    reply.result.Set ( "added", RiJson::Str ( who ) );
    return true;
}
RI_REGISTER_COMMAND ( "companyinfo.addlink", Cmd_CompanyAddLink, "who:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "On the company info screen, press the add-phone-number button by the md or the admin (who = md|admin)" );

// ---- contact.view / contact.ask ----

const int kContactLines = 14;

// The conference's mission, if it is still on the board (it can expire or be taken while the screen is open).
Mission *LiveMission ( ContactScreenInterface *c )
{
    Mission *m = ContactPeek::MissionOf ( c );
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    return m && cu && cu->missions.FindData ( m ) != -1 ? m : NULL;
}

void ContactView ( ContactScreenInterface *c, RiJson &out )
{
    RiJson lines = RiJson::Array (), pending = RiJson::Array (), questions = RiJson::Array ();
    for ( int i = 0; i < kContactLines; ++i ) {
        char name [32];
        snprintf ( name, sizeof ( name ), "contact_text %d", i );
        lines.Push ( RiJson::Str ( Caption ( name ) ) );
    }
    LList <char *> &queue = ContactPeek::Queue ( c );
    for ( int i = 0; i < queue.Size (); ++i ) pending.Push ( RiJson::Str ( Str ( queue.GetData ( i ) ) ) );
    for ( int i = 0; i < ContactPeek::Questions ( c ); ++i ) {
        char name [32];
        snprintf ( name, sizeof ( name ), "contact_question %d", i );
        if ( EclGetButton ( name ) ) questions.Push ( RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "text", RiJson::Str ( Trim ( Caption ( name ) ) ) ) );
    }
    out.Set ( "title", RiJson::Str ( Trim ( Caption ( "contact_title" ) ) ) ).Set ( "lines", lines ).Set ( "pending", pending )
       .Set ( "typing", RiJson::Bool ( ContactPeek::Waiting ( c ) ) ).Set ( "questions", questions );
    Mission *m = LiveMission ( c );
    if ( m ) out.Set ( "mission", RiJson::Object ().Set ( "employer", RiJson::Str ( m->employer.str () ) ).Set ( "description", RiJson::Str ( m->description.str () ) )
                                     .Set ( "pay", RiJson::Num ( m->payment ) ).Set ( "max_pay", RiJson::Num ( m->maxpayment ) )
                                     .Set ( "payment_method", RiJson::Num ( m->paymentmethod ) ).Set ( "difficulty", RiJson::Num ( m->difficulty ) ) );
    out.Set ( "has_mission", RiJson::Bool ( ContactPeek::MissionOf ( c ) != NULL ) ).Set ( "mission_live", RiJson::Bool ( m != NULL ) );
}

bool Cmd_ContactView ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_CONTACTSCREEN, "a contact screen (the BBS's Contact button)" ) ) return false;
    ContactView ( (ContactScreenInterface *) s.ui, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "contact.view", Cmd_ContactView, "", RI_CMD_NEEDS_GAME,
                      "The employer conference: title, lines (14 shown), pending (still to type in), typing, questions [{index, text}], mission" );

bool Cmd_ContactAsk ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_CONTACTSCREEN, "a contact screen (the BBS's Contact button)" ) ) return false;
    ContactScreenInterface *c = (ContactScreenInterface *) s.ui;
    int index = args.GetInt ( "index", -1 );
    char name [32];
    snprintf ( name, sizeof ( name ), "contact_question %d", index );
    if ( index < 0 || index >= ContactPeek::Questions ( c ) || !EclGetButton ( name ) ) return reply.Fail ( "no_question", "no question with that index (see contact.view)" );
    if ( !ContactPeek::MissionOf ( c ) ) return reply.Fail ( "no_mission", "this conference has no mission to talk about" );
    std::string text = Trim ( Caption ( name ) );
    int missionsBefore = ThePlayer ()->missions.Size ();
    Click ( name );                                  // QuestionClick: posts the question, the employer answers (or the screen moves on)
    reply.result.Set ( "asked", RiJson::Str ( text ) ).Set ( "index", RiJson::Num ( index ) )
                .Set ( "accepted", RiJson::Bool ( ThePlayer ()->missions.Size () > missionsBefore ) );
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    bool still = ui && ui->IsVisible () && ui->ScreenID () == SCREEN_CONTACTSCREEN;
    reply.result.Set ( "left", RiJson::Bool ( !still ) );
    if ( still ) ContactView ( (ContactScreenInterface *) ui, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "contact.ask", Cmd_ContactAsk, "index:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press a question on the employer conference (index from contact.view); OK, agreed. takes the mission, No thanks. leaves" );

// ---- bbs.view / bbs.contact ----

const char *HubName ( int hub ) { return hub == RI_HUB_BLACK ? "black_market" : hub == RI_HUB_LEGAL ? "legal" : "all"; }

bool Cmd_BbsView ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_BBSSCREEN, "the mission board (BBS)" ) ) return false;
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    if ( !cu ) return reply.Fail ( "no_game", "no Uplink company" );
    int hub = RiHubCurrent ();
    RiJson avail = RiCmdRun ( "missions.available", RiJson::Object ().Set ( "hub", RiJson::Str ( HubName ( hub ) ) ) );
    const RiJson *res = avail.Get ( "result" );
    const RiJson *items = res ? res->Get ( "items" ) : NULL;
    if ( !items ) return reply.Fail ( "no_game", "missions.available failed" );
    RiJson list = RiJson::Array ();
    int selectedReal = RiHubRealIndex ( cu, hub, BbsPeek::Selected () );
    for ( size_t i = 0; i < items->items.size (); ++i ) {
        RiJson it = items->items [i];
        int real = it.GetInt ( "index", -1 );
        Mission *m = cu->missions.ValidIndex ( real ) ? cu->missions.GetData ( real ) : NULL;
        bool readable = it.GetBool ( "readable", false );
        it.Set ( "row", RiJson::Num ( (double) i ) ).Set ( "details", RiJson::Str ( m && readable ? Str ( m->GetDetails () ) : std::string () ) )
          .Set ( "date", RiJson::Str ( m ? Str ( m->createdate.GetShortString () ) : std::string () ) );
        list.Push ( it );
    }
    BBSScreen *bbs = (BBSScreen *) s.ui->GetComputerScreen ();
    reply.result.Set ( "hub", RiJson::Str ( HubName ( hub ) ) ).Set ( "title", RiJson::Str ( Trim ( Caption ( "bbs_subject" ) ) ) )
                .Set ( "rating", RiJson::Num ( res->GetInt ( "rating", 0 ) ) ).Set ( "can_contact", RiJson::Bool ( bbs && bbs->contactpage != -1 ) )
                .Set ( "selected", RiJson::Num ( selectedReal ) ).Set ( "items", list );
    return true;
}
RI_REGISTER_COMMAND ( "bbs.view", Cmd_BbsView, "", RI_CMD_NEEDS_GAME,
                      "The mission board shown: hub, title, rating, can_contact, selected, items (missions.available rows in screen order plus row, date, details)" );

bool Cmd_BbsContact ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_BBSSCREEN, "the mission board (BBS)" ) ) return false;
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    BBSScreen *bbs = (BBSScreen *) s.ui->GetComputerScreen ();
    if ( !cu || !bbs ) return reply.Fail ( "not_ready", "no board" );
    if ( bbs->contactpage == -1 ) return reply.Fail ( "no_contact", "this board has no contact screen" );
    int index = args.GetInt ( "index", -1 );
    int hub = RiHubCurrent ();
    int view = -1;
    for ( int v = 0; v < RiHubCount ( cu, hub ); ++v ) if ( RiHubRealIndex ( cu, hub, v ) == index ) { view = v; break; }
    if ( view < 0 ) return reply.Fail ( "no_mission", "no contract at that index on this board (see bbs.view)" );
    Mission *m = cu->missions.GetData ( index );
    if ( m->TYPE == MISSION_TRACEUSER && m->completionA.str () == "PLAYER" ) return reply.Fail ( "refused", "the employer does not allow you to contact them" );
    if ( ThePlayer ()->rating.uplinkrating < m->minuplinkrating ) return reply.Fail ( "hidden", "your Uplink rating is too low to contact this employer" );
    BbsPeek::Select ( view );                        // what clicking the contract's row does
    Click ( "bbs_contact" );                         // ContactClick: runs the contact screen with this mission
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    if ( !ui || !ui->IsVisible () || ui->ScreenID () != SCREEN_CONTACTSCREEN ) return reply.Fail ( "refused", "the board did not open the contact screen" );
    ContactView ( (ContactScreenInterface *) ui, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "bbs.contact", Cmd_BbsContact, "index:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "On the mission board, select contract index (from bbs.view) and press Contact; the reply is contact.view" );

// ---- shares.list / shares.filter / shares.open ----

RiJson ShareRow ( int row, const char *name, bool showOwned )
{
    Company *c = game->GetWorld ()->GetCompany ( name );
    RiJson j = RiJson::Object ().Set ( "row", RiJson::Num ( row ) ).Set ( "company", RiJson::Str ( Str ( name ) ) );
    if ( c ) j.Set ( "price", RiJson::Num ( c->GetSharePrice () ) ).Set ( "change", RiJson::Num ( c->GetShareChange () ) );
    j.Set ( "status", RiJson::Str ( Str ( RiMarketStatusLabel ( name ) ) ) )
     .Set ( "owned", RiJson::Num ( showOwned ? ThePlayer ()->NumSharesOwned ( name ) : 0 ) );
    return j;
}

void SharesView ( const Shown &s, RiJson &out )
{
    LList <const char *> &list = SharesListPeek::List ( (SharesListScreenInterface *) s.ui );
    bool showOwned = Remote ()->security_level < 10;
    RiJson items = RiJson::Array ();
    for ( int i = 0; i < list.Size (); ++i ) items.Push ( ShareRow ( i, list.GetData ( i ), showOwned ) );
    out.Set ( "computer", RiJson::Str ( s.comp->name.str () ) ).Set ( "count", RiJson::Num ( list.Size () ) )
       .Set ( "can_filter", RiJson::Bool ( EclGetButton ( (char *) "shareslistscreen_filter" ) != NULL ) )
       .Set ( "filter", RiJson::Str ( Trim ( Caption ( "shareslistscreen_filtertext" ) ) ) ).Set ( "items", items );
}

bool Cmd_SharesList ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_SHARESLISTSCREEN, "a share list (the stock market's Browse shares)" ) ) return false;
    SharesView ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "shares.list", Cmd_SharesList, "", RI_CMD_NEEDS_GAME,
                      "The share list screen: computer, count, can_filter, filter, items [{row, company, price, change (% this quarter), status, owned}]" );

bool Cmd_SharesFilter ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_SHARESLISTSCREEN, "a share list (the stock market's Browse shares)" ) ) return false;
    Button *box = EclGetButton ( (char *) "shareslistscreen_filtertext" );
    if ( !box || !EclGetButton ( (char *) "shareslistscreen_filter" ) ) return reply.Fail ( "no_filter", "this list is short and has no filter" );
    std::string text = args.GetString ( "text", "" );
    box->SetCaption ( text.c_str () );               // typing
    Click ( "shareslistscreen_filter" );             // FilterClick
    SharesView ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "shares.filter", Cmd_SharesFilter, "text:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Type into the share list's filter box and press Filter (\"\" shows all); the reply is shares.list" );

void ShareViewInto ( SharesViewScreenInterface *v, RiJson &out );

bool Cmd_SharesOpen ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_SHARESLISTSCREEN, "a share list (the stock market's Browse shares)" ) ) return false;
    std::string company = args.GetString ( "company", "" );
    LList <const char *> &list = SharesListPeek::List ( (SharesListScreenInterface *) s.ui );
    int at = -1;
    for ( int i = 0; i < list.Size (); ++i ) if ( company == Str ( list.GetData ( i ) ) ) { at = i; break; }
    if ( at < 0 ) return reply.Fail ( "not_listed", "'" + company + "' is not on the list (see shares.list)" );
    SharesListPeek::Offset ( at );                   // scrolled so the company is the top row
    if ( !Click ( "shareslistscreen_share 0" ) ) return reply.Fail ( "not_ready", "the list has no rows" );
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    if ( !ui || !ui->IsVisible () || ui->ScreenID () != SCREEN_SHARESVIEWSCREEN ) return reply.Fail ( "no_screen", "the list did not open the share view" );
    ShareViewInto ( (SharesViewScreenInterface *) ui, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "shares.open", Cmd_SharesOpen, "company:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Click a company on the share list; the share view screen opens (the reply is share.view)" );

// ---- share.view / share.trade ----

const int kLot = 10;     // the screen's Buy / Sell trade 10 shares a click

void ShareViewInto ( SharesViewScreenInterface *v, RiJson &out )
{
    std::string name = Trim ( SharesViewPeek::Company ( v ) );
    Company *c = name.empty () ? NULL : game->GetWorld ()->GetCompany ( name.c_str () );
    RiJson history = RiJson::Array ();
    for ( int i = 0; i < 12; ++i ) {
        char d [40], n [40];
        snprintf ( d, sizeof ( d ), "sharesviewscreen_date %d", i );
        snprintf ( n, sizeof ( n ), "sharesviewscreen_numbers %d", i );
        int price = 0;
        sscanf ( Caption ( n ).c_str (), "%d", &price );
        history.Push ( RiJson::Object ().Set ( "date", RiJson::Str ( Trim ( Caption ( d ) ) ) ).Set ( "price", RiJson::Num ( price ) ) );
    }
    bool buttons = EclGetButton ( (char *) "sharesviewscreen_buy" ) != NULL;
    out.Set ( "company", RiJson::Str ( c ? name : std::string () ) ).Set ( "history", history ).Set ( "lot", RiJson::Num ( kLot ) )
       .Set ( "trade_buttons", RiJson::Bool ( buttons ) );
    if ( c ) {
        Player *p = ThePlayer ();
        int owned = p->NumSharesOwned ( name.c_str () ), paid = p->SharesPricePaid ( name.c_str () ), price = c->GetSharePrice ();
        out.Set ( "price", RiJson::Num ( price ) ).Set ( "change", RiJson::Num ( c->GetShareChange () ) )
           .Set ( "status", RiJson::Str ( Str ( RiMarketStatusLabel ( name.c_str () ) ) ) )
           .Set ( "can_trade", RiJson::Bool ( buttons && RiMarketCanTrade ( name.c_str () ) ) )
           .Set ( "owned", RiJson::Num ( owned ) ).Set ( "paid", RiJson::Num ( paid ) ).Set ( "value", RiJson::Num ( (double) owned * price ) )
           .Set ( "profit", RiJson::Num ( (double) owned * price - paid ) ).Set ( "balance", RiJson::Num ( p->GetBalance () ) )
           .Set ( "owned_text", RiJson::Str ( Trim ( Caption ( "sharesviewscreen_owned" ) ) ) )
           .Set ( "profit_text", RiJson::Str ( Trim ( Caption ( "sharesviewscreen_profit" ) ) ) );
    }
}

bool Cmd_ShareView ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_SHARESVIEWSCREEN, "a share's view screen (shares.open)" ) ) return false;
    ShareViewInto ( (SharesViewScreenInterface *) s.ui, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "share.view", Cmd_ShareView, "", RI_CMD_NEEDS_GAME,
                      "The share view screen: company, history [{date, price}] newest first, price, change, status, can_trade, lot, owned, paid, value, profit, balance" );

bool Cmd_ShareTrade ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_SHARESVIEWSCREEN, "a share's view screen (shares.open)" ) ) return false;
    SharesViewScreenInterface *v = (SharesViewScreenInterface *) s.ui;
    std::string action = args.GetString ( "action", "" );
    if ( action != "buy" && action != "sell" ) return reply.Fail ( "bad_args", "action is buy or sell" );
    std::string name = Trim ( SharesViewPeek::Company ( v ) );
    if ( name.empty () || !game->GetWorld ()->GetCompany ( name.c_str () ) ) return reply.Fail ( "no_company", "the screen shows no company" );
    const char *button = action == "buy" ? "sharesviewscreen_buy" : "sharesviewscreen_sell";
    if ( !EclGetButton ( (char *) button ) ) return reply.Fail ( "read_only", "this screen has no Buy / Sell (log in as a trader, not admin)" );
    if ( !RiMarketCanTrade ( name.c_str () ) ) return reply.Fail ( "not_trading", name + " is not trading" );
    Player *p = ThePlayer ();
    int before = p->NumSharesOwned ( name.c_str () ), balance = p->GetBalance ();
    if ( action == "sell" && before < kLot ) return reply.Fail ( "no_shares", "you own fewer than 10 shares in " + name );
    Click ( button );                                // BuyClick / SellClick: Player::TradeShares ( company, +-10 )
    int after = p->NumSharesOwned ( name.c_str () );
    if ( after == before ) return reply.Fail ( action == "buy" ? "no_money" : "refused", action == "buy" ? "you cannot afford 10 shares in " + name : "the sale did not go through" );
    ShareViewInto ( v, reply.result );
    reply.result.Set ( "traded", RiJson::Num ( after - before ) ).Set ( "cost", RiJson::Num ( balance - p->GetBalance () ) );
    return true;
}
RI_REGISTER_COMMAND ( "share.trade", Cmd_ShareTrade, "action:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The share view's Buy or Sell (10 shares); the reply is share.view plus traded and cost (negative = proceeds)" );

}   // namespace
