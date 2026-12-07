// ReImagined (phase 6): the plot ops used by most scenes (news, mail, scheduling, files, logs,
// screens, people). Each one mirrors the C++ it replaces in world/generator/plotgenerator.cpp,
// call for call. See plotops.h and docs/reimagined/PLOTDATA.md.

#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <map>
#include <string>

#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/scheduler/runplotsceneevent.h"
#include "interface/remoteinterface/remoteinterface.h"

#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotops.h"
#include "reimagined/plot/plotaccess.h"

#include "mmgr.h"

// ---- constants ---------------------------------------------------------------------------

int RiPlotConst ( const RiJson *v, int def, RiPlotCtx &ctx )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (int) v->number;
    if ( v->IsBool () ) return v->boolean ? 1 : 0;
    static std::map<std::string, int> table;
    if ( table.empty () ) {
#define C(x) table [#x] = x
        C ( DATATYPE_NONE ); C ( DATATYPE_DATA ); C ( DATATYPE_PROGRAM );
        C ( SOFTWARETYPE_NONE ); C ( SOFTWARETYPE_FILEUTIL ); C ( SOFTWARETYPE_HWDRIVER ); C ( SOFTWARETYPE_SECURITY );
        C ( SOFTWARETYPE_CRACKERS ); C ( SOFTWARETYPE_BYPASSER ); C ( SOFTWARETYPE_LANTOOL ); C ( SOFTWARETYPE_HUDUPGRADE );
        C ( SOFTWARETYPE_OTHER );
        C ( WIDGET_NONE ); C ( WIDGET_BASIC ); C ( WIDGET_CAPTION ); C ( WIDGET_TEXTBOX ); C ( WIDGET_PASSWORDBOX );
        C ( WIDGET_NEXTPAGE ); C ( WIDGET_IMAGE ); C ( WIDGET_IMAGEBUTTON ); C ( WIDGET_SCRIPTBUTTON ); C ( WIDGET_FIELDVALUE );
        C ( PERSON_STATUS_NONE ); C ( PERSON_STATUS_INJAIL ); C ( PERSON_STATUS_DEAD );
        C ( NEWS_TYPE_NONE ); C ( NEWS_TYPE_HACKED ); C ( NEWS_TYPE_ARREST ); C ( NEWS_TYPE_DELETED ); C ( NEWS_TYPE_STOLEN );
        C ( NEWS_TYPE_COMPUTERSHUTDOWN ); C ( NEWS_TYPE_COMPUTERDESTROYED );
        C ( SCREEN_MESSAGESCREEN ); C ( SCREEN_PASSWORDSCREEN ); C ( SCREEN_MENUSCREEN );
        C ( SCREEN_BBSSCREEN ); C ( SCREEN_DIALOGSCREEN ); C ( SCREEN_FILESERVERSCREEN ); C ( SCREEN_LINKSSCREEN );
        C ( SCREEN_LOGSCREEN ); C ( SCREEN_SWSALESSCREEN ); C ( SCREEN_HWSALESSCREEN ); C ( SCREEN_RECORDSCREEN );
        C ( SCREEN_USERIDSCREEN ); C ( SCREEN_ACCOUNTSCREEN ); C ( SCREEN_CONTACTSCREEN ); C ( SCREEN_NEWSSCREEN );
        C ( SCREEN_CRIMINALSCREEN ); C ( SCREEN_SECURITYSCREEN ); C ( SCREEN_ACADEMICSCREEN ); C ( SCREEN_RANKINGSCREEN );
        C ( SCREEN_CONSOLESCREEN ); C ( SCREEN_SOCSECSCREEN ); C ( SCREEN_LOANSSCREEN ); C ( SCREEN_SHARESLISTSCREEN );
        C ( SCREEN_SHARESVIEWSCREEN ); C ( SCREEN_FAITHSCREEN ); C ( SCREEN_CYPHERSCREEN ); C ( SCREEN_VOICEANALYSIS );
        C ( SCREEN_COMPANYINFO ); C ( SCREEN_VOICEPHONE ); C ( SCREEN_HIGHSECURITYSCREEN ); C ( SCREEN_NEARESTGATEWAY );
        C ( SCREEN_CHANGEGATEWAY ); C ( SCREEN_CODECARD ); C ( SCREEN_DISCONNECTEDSCREEN ); C ( SCREEN_PROTOVISION );
        C ( SCREEN_NUCLEARWAR ); C ( SCREEN_RADIOTRANSMITTER );
        C ( LOG_NOTSUSPICIOUS ); C ( LOG_SUSPICIOUS ); C ( LOG_SUSPICIOUSANDNOTICED ); C ( LOG_UNDERINVESTIGATION );
        C ( LOG_TYPE_NONE ); C ( LOG_TYPE_TEXT ); C ( LOG_TYPE_CONNECTIONOPENED ); C ( LOG_TYPE_CONNECTIONCLOSED );
        C ( SPECIALMISSION_BACKFIRE ); C ( SPECIALMISSION_TRACER ); C ( SPECIALMISSION_TAKEMETOYOURLEADER );
        C ( SPECIALMISSION_ARCINFILTRATION ); C ( SPECIALMISSION_COUNTERATTACK ); C ( SPECIALMISSION_MAIDENFLIGHT );
        C ( SPECIALMISSION_DARWIN ); C ( SPECIALMISSION_SAVEITFORTHEJURY ); C ( SPECIALMISSION_SHINYHAMMER );
        C ( SPECIALMISSION_GRANDTOUR ); C ( SPECIALMISSION_MOLE ); C ( SPECIALMISSION_WARGAMES );
        C ( MISSION_SPECIAL );
        C ( PAYMENT_SPECIALMISSION_BACKFIRE ); C ( PAYMENT_SPECIALMISSION_TRACER ); C ( PAYMENT_SPECIALMISSION_TAKEMETOYOURLEADER );
        C ( PAYMENT_SPECIALMISSION_ARCINFILTRATION ); C ( PAYMENT_SPECIALMISSION_COUNTERATTACK ); C ( PAYMENT_SPECIALMISSION_MAIDENFLIGHT );
        C ( PAYMENT_SPECIALMISSION_DARWIN ); C ( PAYMENT_SPECIALMISSION_SAVEITFORTHEJURY ); C ( PAYMENT_SPECIALMISSION_SHINYHAMMER );
        C ( PAYMENT_SPECIALMISSION_GRANDTOUR ); C ( PAYMENT_SPECIALMISSION_MOLE );
        C ( COMPUTER_TYPE_PUBLICACCESSSERVER ); C ( COMPUTER_TYPE_INTERNALSERVICESMACHINE ); C ( COMPUTER_TYPE_CENTRALMAINFRAME );
        C ( COMPUTER_TYPE_PUBLICBANKSERVER ); C ( COMPUTER_TYPE_PERSONALCOMPUTER ); C ( COMPUTER_TYPE_VOICEPHONESYSTEM );
        C ( COMPUTER_TYPE_LAN );
        C ( LOG_TYPE_BOUNCEBEGIN ); C ( LOG_TYPE_BOUNCE ); C ( LOG_TYPE_DELETED ); C ( LOG_TYPE_TRANSFERTO );
#undef C
    }
    if ( v->IsString () ) {
        std::map<std::string, int>::const_iterator it = table.find ( v->string );
        if ( it != table.end () ) return it->second;
    }
    RiPlotWarn ( ctx, "line %d: unknown constant", v->line );
    return def;
}

namespace {

// ---- control ----------------------------------------------------------------------------

// { "set": { "version_revelation": 0.2, ... } }   members in order
void OpSet ( const RiJson &a, RiPlotCtx &ctx )
{
    for ( size_t i = 0; i < a.members.size (); ++i ) RiPlotSetVar ( a.members [i].first, a.members [i].second, ctx );
}

// { "require": { "person": ref } } / { "require": { "computer": ref } } / { "require": { "var_set": name } }
// The C++ checks some things at the top of a scene before doing anything; this does the same.
void OpRequire ( const RiJson &a, RiPlotCtx &ctx )
{
    for ( size_t i = 0; i < a.members.size () && !ctx.abort; ++i ) {
        const std::string &k = a.members [i].first;
        if ( k == "person" ) RiPlotPerson ( &a.members [i].second, ctx );
        else if ( k == "computer" ) RiPlotComputer ( &a.members [i].second, ctx );
        else RiPlotWarn ( ctx, "require: unknown key \"%s\"", k.c_str () );
    }
}

// { "schedule": { "act": 1, "scene": 3, "from": "now" | "start", "days": 4, "hours": 2, "hours_random": 12,
//                 "minutes": 0, "minutes_random": 0 } }
// rundate = now (or GAME_START_DATE); AdvanceDay ( days ); AdvanceHour ( RandomNumber ( hours_random ) + hours );
// AdvanceMinute ( RandomNumber ( minutes_random ) + minutes ) — each step only when its keys are given.
void OpSchedule ( const RiJson &a, RiPlotCtx &ctx )
{
    Date rundate;
    if ( a.GetString ( "from", "now" ) == "start" ) rundate.SetDate ( GAME_START_DATE );
    else rundate.SetDate ( &(game->GetWorld ()->date) );
    if ( a.Has ( "days" ) || a.Has ( "days_random" ) ) {
        int d = a.Has ( "days_random" ) ? NumberGenerator::RandomNumber ( a.GetInt ( "days_random", 1 ) ) : 0;
        rundate.AdvanceDay ( d + a.GetInt ( "days", 0 ) );
    }
    if ( a.Has ( "hours" ) || a.Has ( "hours_random" ) ) {
        int h = a.Has ( "hours_random" ) ? NumberGenerator::RandomNumber ( a.GetInt ( "hours_random", 1 ) ) : 0;
        rundate.AdvanceHour ( h + a.GetInt ( "hours", 0 ) );
    }
    if ( a.Has ( "minutes" ) || a.Has ( "minutes_random" ) ) {
        int m = a.Has ( "minutes_random" ) ? NumberGenerator::RandomNumber ( a.GetInt ( "minutes_random", 1 ) ) : 0;
        rundate.AdvanceMinute ( m + a.GetInt ( "minutes", 0 ) );
    }
    RunPlotSceneEvent *rns = new RunPlotSceneEvent ();
    rns->SetActAndScene ( a.GetInt ( "act", 0 ), a.GetInt ( "scene", 0 ) );
    rns->SetRunDate ( &rundate );
    game->GetWorld ()->scheduler.ScheduleEvent ( rns );
    (void) ctx;
}

// ---- news and mail ----------------------------------------------------------------------

// { "news": { "headline": text, "details": text, "type": NEWS_TYPE_*, "data1": text, "data2": text } }
void OpNews ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string headline = RiPlotText ( a.Get ( "headline" ), ctx );
    std::string details = RiPlotText ( a.Get ( "details" ), ctx );
    if ( ctx.abort ) return;
    News *news = new News ();
    news->SetHeadline ( (char *) headline.c_str () );
    news->SetDetails ( (char *) details.c_str () );
    if ( a.Has ( "type" ) ) {
        std::string d1 = RiPlotText ( a.Get ( "data1" ), ctx ), d2 = RiPlotText ( a.Get ( "data2" ), ctx );
        news->SetData ( RiPlotConst ( a.Get ( "type" ), NEWS_TYPE_NONE, ctx ),
                        a.Has ( "data1" ) ? (char *) d1.c_str () : NULL, a.Has ( "data2" ) ? (char *) d2.c_str () : NULL );
    }
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    UplinkAssert (cu);
    cu->CreateNews ( news );
}

// { "mail": { "to": text, "from": text, "from_size": 32, "subject": text, "body": text,
//             "links": [ computer, ... ], "codes": [ { "computer": c, "handle": person, "password": text } ] } }
// "from_size" truncates "from" like the C++ char buffer it was built in.
void OpMail ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string to = RiPlotText ( a.Get ( "to" ), ctx );
    std::string from = RiPlotText ( a.Get ( "from" ), ctx );
    std::string subject = RiPlotText ( a.Get ( "subject" ), ctx );
    std::string body = RiPlotText ( a.Get ( "body" ), ctx );
    if ( ctx.abort ) return;
    int fromsize = a.GetInt ( "from_size", 0 );
    if ( fromsize > 0 && (int) from.size () > fromsize - 1 ) from.resize ( fromsize - 1 );
    std::vector<std::string> links;
    std::vector<std::pair<std::string, std::string> > codes;
    if ( const RiJson *l = a.Get ( "links" ) ) {
        for ( size_t i = 0; i < l->items.size () && !ctx.abort; ++i ) {
            Computer *c = RiPlotComputer ( &l->items [i], ctx );
            if ( c ) links.push_back ( c->ip.str () );
        }
    }
    if ( const RiJson *cl = a.Get ( "codes" ) ) {
        for ( size_t i = 0; i < cl->items.size () && !ctx.abort; ++i ) {
            const RiJson &cj = cl->items [i];
            Computer *c = RiPlotComputer ( cj.Get ( "computer" ), ctx );
            std::string handle = RiPlotText ( cj.Get ( "handle" ), ctx );
            std::string password = RiPlotText ( cj.Get ( "password" ), ctx );
            if ( !c || ctx.abort ) continue;
            char code [128];
            if ( cj.Has ( "handle" ) ) Computer::GenerateAccessCode ( (char *) handle.c_str (), (char *) password.c_str (), code, sizeof ( code ) );
            else Computer::GenerateAccessCode ( (char *) password.c_str (), code, sizeof ( code ) );
            codes.push_back ( std::make_pair ( std::string ( c->ip ), std::string ( code ) ) );
        }
    }
    if ( ctx.abort ) return;
    Message *msg = new Message ();
    msg->SetTo ( (char *) to.c_str () );
    msg->SetFrom ( (char *) from.c_str () );
    msg->SetSubject ( (char *) subject.c_str () );
    msg->SetBody ( (char *) body.c_str () );
    for ( size_t i = 0; i < links.size (); ++i ) msg->GiveLink ( (char *) links [i].c_str () );
    for ( size_t i = 0; i < codes.size (); ++i ) msg->GiveCode ( (char *) codes [i].first.c_str (), (char *) codes [i].second.c_str () );
    msg->Send ();
}

// ---- people -----------------------------------------------------------------------------

// { "pick_top_agents": [ "act1scene4agent", "act1scene3agent", ... ] }
// Sorts living agents by Uplink score, highest first (same insertion order as Run_Act1Scene2),
// and stores the first, second, ... names in the listed variables.
void OpPickTopAgents ( const RiJson &a, RiPlotCtx &ctx )
{
    DArray <Person *> *allpeople = game->GetWorld ()->people.ConvertToDArray ();
    LList  <Person *> sorted;
    for ( int ip = 0; ip < allpeople->Size (); ++ip ) {
        if ( !allpeople->ValidIndex (ip) ) continue;
        Person *p = allpeople->GetData (ip);
        UplinkAssert (p);
        if ( p->GetOBJECTID () != OID_AGENT || p->GetStatus () != PERSON_STATUS_NONE ) continue;
        bool inserted = false;
        for ( int is = 0; is < sorted.Size (); ++is ) {
            Person *s = sorted.GetData (is);
            UplinkAssert (s);
            if ( p->rating.uplinkscore >= s->rating.uplinkscore ) { sorted.PutDataAtIndex ( p, is ); inserted = true; break; }
        }
        if ( !inserted ) sorted.PutDataAtEnd ( p );
    }
    delete allpeople;
    for ( size_t i = 0; i < a.items.size (); ++i ) {
        if ( !sorted.ValidIndex ( (int) i ) ) { RiPlotFail ( ctx, "not enough agents for pick_top_agents" ); return; }
        RiPlotSetVar ( a.items [i].string, RiJson::Str ( sorted.GetData ( (int) i )->name.str () ), ctx );
    }
}

// { "person_status": { "person": ref, "status": PERSON_STATUS_* } }
void OpPersonStatus ( const RiJson &a, RiPlotCtx &ctx )
{
    Person *p = RiPlotPerson ( a.Get ( "person" ), ctx );
    if ( !p ) return;
    p->SetStatus ( RiPlotConst ( a.Get ( "status" ), PERSON_STATUS_NONE, ctx ) );
}

// { "connect": { "person": agent, "computer": computer } }  Agent::EstablishConnection
void OpConnect ( const RiJson &a, RiPlotCtx &ctx )
{
    Person *p = RiPlotPerson ( a.Get ( "person" ), ctx );
    Computer *c = p ? RiPlotComputer ( a.Get ( "computer" ), ctx ) : NULL;
    if ( !c ) return;
    if ( p->GetOBJECTID () != OID_AGENT ) { RiPlotWarn ( ctx, "connect: %s is not an agent", p->name.c_str () ); return; }
    ( (Agent *) p )->EstablishConnection ( c->ip );
}

// ---- computers --------------------------------------------------------------------------

// { "log": { "computer": c, "from_ip": "random_location" | text, "from_name": text, "data1": text,
//            "suspicious": LOG_*, "type": LOG_TYPE_* } }
void OpLog ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *comp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !comp ) return;
    std::string fromip = a.GetString ( "from_ip", " " );
    if ( fromip == "random_location" ) fromip = WorldGenerator::GetRandomLocation ()->ip;
    else fromip = RiPlotText ( a.Get ( "from_ip" ), ctx );
    std::string fromname = RiPlotText ( a.Get ( "from_name" ), ctx );
    std::string data1 = RiPlotText ( a.Get ( "data1" ), ctx );
    AccessLog *al = new AccessLog ();
    al->SetProperties ( &(game->GetWorld ()->date), (char *) fromip.c_str (), (char *) fromname.c_str (),
                        RiPlotConst ( a.Get ( "suspicious" ), LOG_NOTSUSPICIOUS, ctx ), RiPlotConst ( a.Get ( "type" ), LOG_TYPE_TEXT, ctx ) );
    if ( a.Has ( "data1" ) ) al->SetData1 ( (char *) data1.c_str () );
    comp->logbank.AddLog ( al );
}

// { "file": { "computer": c, "title": text, "type": DATATYPE_*, "size": n, "encrypted": n, "compressed": n,
//             "version": f, "softwaretype": SOFTWARETYPE_*, "grow_databank": n } }
// "grow_databank" makes room first (databank.SetSize ( size + n )), as Run_Act1Scene5 does.
void OpFile ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *comp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !comp ) return;
    std::string title = RiPlotText ( a.Get ( "title" ), ctx );
    int size = a.GetInt ( "size", 1 );
    const RiJson *ver = a.Get ( "version" );
    Data *data = new Data ();
    data->SetTitle ( (char *) title.c_str () );
    data->SetDetails ( RiPlotConst ( a.Get ( "type" ), DATATYPE_DATA, ctx ), size, a.GetInt ( "encrypted", 0 ), a.GetInt ( "compressed", 0 ),
                       ver && ver->IsNumber () ? (float) ver->number : 1.0f, RiPlotConst ( a.Get ( "softwaretype" ), SOFTWARETYPE_NONE, ctx ) );
    if ( a.Has ( "grow_databank" ) ) comp->databank.SetSize ( comp->databank.GetSize () + a.GetInt ( "grow_databank", 0 ) );
    comp->databank.PutData ( data );
}

// { "screen": { "computer": c, "index": n, "delete_existing": true, "type": "password" | "menu" | "generic" | "dialog" | "message",
//               "main_title": text (default the computer's name), "sub_title": text, ... } }
//   password: "password", "difficulty", "next"
//   menu:     "options": [ [ caption, tooltip, next ], ... ]
//   generic:  "screen_type": SCREEN_*, "next"
//   dialog:   "widgets": [ widget, ... ] (see OpWidgets)
//   message:  "text", "button", "next"
void AddWidget ( DialogScreen *ds, const RiJson &w, RiPlotCtx &ctx );

void OpScreen ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *comp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !comp ) return;
    int index = a.GetInt ( "index", -1 );
    std::string type = a.GetString ( "type", "" );
    std::string main = a.Has ( "main_title" ) ? RiPlotText ( a.Get ( "main_title" ), ctx ) : std::string ( comp->name );
    std::string sub = RiPlotText ( a.Get ( "sub_title" ), ctx );
    if ( a.GetBool ( "delete_existing", false ) && index >= 0 ) {
        ComputerScreen *existing = comp->GetComputerScreen ( index );
        if ( existing ) delete existing;
    }
    ComputerScreen *cs = NULL;
    if ( type == "password" ) {
        PasswordScreen *ps = new PasswordScreen ();
        ps->SetMainTitle ( (char *) main.c_str () );
        ps->SetSubTitle ( (char *) sub.c_str () );
        std::string pw = RiPlotText ( a.Get ( "password" ), ctx );
        ps->SetPassword ( (char *) pw.c_str () );
        ps->SetDifficulty ( a.GetInt ( "difficulty", 1 ) );
        ps->SetNextPage ( a.GetInt ( "next", -1 ) );
        cs = ps;
    } else if ( type == "menu" ) {
        MenuScreen *ms = new MenuScreen ();
        ms->SetMainTitle ( (char *) main.c_str () );
        ms->SetSubTitle ( (char *) sub.c_str () );
        if ( const RiJson *opts = a.Get ( "options" ) ) {
            for ( size_t i = 0; i < opts->items.size (); ++i ) {
                const RiJson &o = opts->items [i];
                if ( !o.IsArray () || o.items.size () < 3 ) { RiPlotWarn ( ctx, "line %d: menu option is [ caption, tooltip, next ]", o.line ); continue; }
                std::string cap = RiPlotText ( &o.items [0], ctx ), tip = RiPlotText ( &o.items [1], ctx );
                if ( o.items.size () >= 4 ) ms->AddOption ( (char *) cap.c_str (), (char *) tip.c_str (), (int) o.items [2].number, (int) o.items [3].number );
                else ms->AddOption ( (char *) cap.c_str (), (char *) tip.c_str (), (int) o.items [2].number );
            }
        }
        cs = ms;
    } else if ( type == "generic" ) {
        GenericScreen *gs = new GenericScreen ();
        gs->SetMainTitle ( (char *) main.c_str () );
        gs->SetSubTitle ( (char *) sub.c_str () );
        gs->SetScreenType ( RiPlotConst ( a.Get ( "screen_type" ), 0, ctx ) );
        gs->SetNextPage ( a.GetInt ( "next", -1 ) );
        cs = gs;
    } else if ( type == "dialog" ) {
        DialogScreen *ds = new DialogScreen ();
        ds->SetMainTitle ( (char *) main.c_str () );
        ds->SetSubTitle ( (char *) sub.c_str () );
        if ( const RiJson *ws = a.Get ( "widgets" ) )
            for ( size_t i = 0; i < ws->items.size (); ++i ) AddWidget ( ds, ws->items [i], ctx );
        cs = ds;
    } else if ( type == "message" ) {
        MessageScreen *ms = new MessageScreen ();
        ms->SetMainTitle ( (char *) main.c_str () );
        ms->SetSubTitle ( (char *) sub.c_str () );
        std::string text = RiPlotText ( a.Get ( "text" ), ctx );
        ms->SetTextMessage ( (char *) text.c_str () );
        if ( a.Has ( "button" ) ) { std::string b = RiPlotText ( a.Get ( "button" ), ctx ); ms->SetButtonMessage ( (char *) b.c_str () ); }
        if ( a.Has ( "next" ) ) ms->SetNextPage ( a.GetInt ( "next", -1 ) );
        cs = ms;
    } else {
        RiPlotWarn ( ctx, "line %d: unknown screen type \"%s\"", a.line, type.c_str () );
        return;
    }
    comp->AddComputerScreen ( cs, index );
}

// widget: { "name", "type": WIDGET_*, "x", "y", "w", "h", "caption": text, "tooltip": text,
//           "data1", "data2", "string1", "string2" }   data1..string2 present = the long AddWidget
void AddWidget ( DialogScreen *ds, const RiJson &w, RiPlotCtx &ctx )
{
    std::string name = w.GetString ( "name", "" );
    std::string cap = RiPlotText ( w.Get ( "caption" ), ctx ), tip = RiPlotText ( w.Get ( "tooltip" ), ctx );
    int type = RiPlotConst ( w.Get ( "type" ), WIDGET_NONE, ctx );
    int x = w.GetInt ( "x", 0 ), y = w.GetInt ( "y", 0 ), wd = w.GetInt ( "w", 0 ), ht = w.GetInt ( "h", 0 );
    if ( w.Has ( "data1" ) || w.Has ( "data2" ) || w.Has ( "string1" ) || w.Has ( "string2" ) ) {
        std::string s1 = RiPlotText ( w.Get ( "string1" ), ctx ), s2 = RiPlotText ( w.Get ( "string2" ), ctx );
        ds->AddWidget ( (char *) name.c_str (), type, x, y, wd, ht, (char *) cap.c_str (), (char *) tip.c_str (),
                        w.GetInt ( "data1", 0 ), w.GetInt ( "data2", 0 ),
                        w.Has ( "string1" ) ? (char *) s1.c_str () : NULL, w.Has ( "string2" ) ? (char *) s2.c_str () : NULL );
    } else {
        ds->AddWidget ( (char *) name.c_str (), type, x, y, wd, ht, (char *) cap.c_str (), (char *) tip.c_str () );
    }
}

// { "widgets": { "computer": c, "screen": n, "add": [ widget, ... ], "remove": [ name, ... ] } }
// Adds first, then removes (write two ops for the other order).
void OpWidgets ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *comp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !comp ) return;
    ComputerScreen *cs = comp->GetComputerScreen ( a.GetInt ( "screen", 0 ) );
    if ( !cs || cs->GetOBJECTID () != OID_DIALOGSCREEN ) { RiPlotFail ( ctx, "widgets: that screen is not a dialog" ); return; }
    DialogScreen *ds = (DialogScreen *) cs;
    if ( const RiJson *add = a.Get ( "add" ) )
        for ( size_t i = 0; i < add->items.size (); ++i ) AddWidget ( ds, add->items [i], ctx );
    if ( const RiJson *rem = a.Get ( "remove" ) )
        for ( size_t i = 0; i < rem->items.size (); ++i ) ds->RemoveWidget ( (char *) rem->items [i].string.c_str () );
}

// ---- missions and the virus -------------------------------------------------------------

// { "special_mission": { "id": SPECIALMISSION_*, "to": "player" | "bbs" | cond } }
// RiPlotBuildSpecialMission (data/plot/missions.json, or PlotGenerator::GenerateMission_* when the
// mission is not in data), then Player::GiveMission or CompanyUplink::CreateMission. A cond gives it
// to the player when true.
void OpSpecialMission ( const RiJson &a, RiPlotCtx &ctx )
{
    int id = RiPlotConst ( a.Get ( "id" ), -1, ctx );
    Mission *m = RiPlotBuildSpecialMission ( *ctx.plot, id );
    if ( !m ) { RiPlotFail ( ctx, "special_mission: no mission made" ); return; }
    const RiJson *to = a.Get ( "to" );
    bool player = false;
    if ( !to || ( to->IsString () && to->string == "player" ) ) player = true;
    else if ( to->IsString () && to->string == "bbs" ) player = false;
    else player = RiPlotCond ( *to, ctx );
    if ( player ) {
        game->GetWorld ()->GetPlayer ()->GiveMission ( m );
    } else {
        CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
        UplinkAssert ( cu );
        cu->CreateMission ( m );
    }
}

// { "run_revelation": { "computer": c, "version": number | { "var": name }, "player_responsible": false, "success": n } }
// PlotGenerator::RunRevelation ( ip, version, playerresponsible[, success] ) ("success" absent = the 3-argument form).
void OpRunRevelation ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *comp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !comp ) return;
    const RiJson *v = a.Get ( "version" );
    float version = 1.0f;
    if ( v && v->IsNumber () ) version = (float) v->number;
    else if ( v && v->IsObject () ) { double n = 0; std::string t; RiPlotGetVar ( v->GetString ( "var", "" ), ctx, &n, &t ); version = (float) n; }
    bool resp = a.GetBool ( "player_responsible", false );
    if ( a.Has ( "success" ) ) ctx.plot->RunRevelation ( comp->ip, version, resp, a.GetInt ( "success", 0 ) );
    else ctx.plot->RunRevelation ( comp->ip, version, resp );
}

// { "add": { "numuses_revelation": 1 } }  ++ / += on numeric plot variables
void OpAdd ( const RiJson &a, RiPlotCtx &ctx )
{
    for ( size_t i = 0; i < a.members.size (); ++i ) {
        double n = 0; std::string t;
        if ( !RiPlotGetVar ( a.members [i].first, ctx, &n, &t ) ) continue;
        RiPlotSetVar ( a.members [i].first, RiJson::Num ( n + a.members [i].second.number ), ctx );
    }
}

}   // namespace

// { "when": { "cond": c, "then": [...], "else": [...] } }
namespace {
void OpIfThen ( const RiJson &a, RiPlotCtx &ctx )
{
    bool yes = RiPlotCond ( a.Get ( "cond" ) ? *a.Get ( "cond" ) : RiJson::Bool ( false ), ctx );
    const RiJson *branch = a.Get ( yes ? "then" : "else" );
    if ( branch ) RiPlotRunOps ( *branch, ctx );
}
}

RI_PLOT_OP ( "when", OpIfThen );
RI_PLOT_OP ( "set", OpSet );
RI_PLOT_OP ( "require", OpRequire );
RI_PLOT_OP ( "schedule", OpSchedule );
RI_PLOT_OP ( "news", OpNews );
RI_PLOT_OP ( "mail", OpMail );
RI_PLOT_OP ( "pick_top_agents", OpPickTopAgents );
RI_PLOT_OP ( "person_status", OpPersonStatus );
RI_PLOT_OP ( "connect", OpConnect );
RI_PLOT_OP ( "log", OpLog );
RI_PLOT_OP ( "file", OpFile );
RI_PLOT_OP ( "screen", OpScreen );
RI_PLOT_OP ( "widgets", OpWidgets );
RI_PLOT_OP ( "special_mission", OpSpecialMission );
RI_PLOT_OP ( "run_revelation", OpRunRevelation );
RI_PLOT_OP ( "add", OpAdd );
