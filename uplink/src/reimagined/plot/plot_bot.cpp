// ReImagined (phase 6, story beats in data): bot command "plot", the parity harness for the
// Revelation plot scenes (docs/reimagined/BOT.md, "Plot"; tools/ci/plot-parity.sh).
//
//   plot describe                  one key=value line per piece of PlotGenerator state
//   plot report                    RiPlotDataReport (): which scenes ran from data, which from code, and
//                                  for each special mission built, "plotmission[SPECIALMISSION_*]=data|code"
//   plot data                      RiPlotDataSceneList (): one "A.S" line per scene defined in data
//   plot missions                  RiPlotDataMissionList (): one "SPECIALMISSION_*" line per special
//                                  mission defined in data (data/plot/missions.json)
//   plot run-all <arc|arunmor|none>[+] [cancelsmail] [visitsites] [revelationfile] [maidenflight]
//                                  (+: also the late act 5 branches, see RunAll)
//                                  sets the player's loyalty, then runs every scene through
//                                  PlotGenerator::Run_Scene in story order, with no game time and no
//                                  scheduler in between. After each scene it prints what changed in
//                                  the world as "scene[A.S].<key>=<value>" lines (news, mail, missions,
//                                  plot scenes waiting in the scheduler, plot state, people, computers,
//                                  story flags) and the scene's report lines.
//
//   plot mail <ARC|ARUNMOR> [attach <title> <version> [program|data]] [mission <SPECIALMISSION_*>]
//                                  mails internal@ARC.net / internal@Arunmor.net from the player (the
//                                  mission's description in the body) through PlayerContactsARC /
//                                  ARUNMOR and prints "handled=0|1", the plotreply line and what changed.
//   run-all ... [mail] [backfire]  mail: mails ARC and Arunmor at fixed points between the scenes
//                                  so every reply branch runs (see MailSteps); backfire: also sends
//                                  Arunmor Revelation in scene 2.3. Lines "mail[A.S#n].<key>=<value>".
//   run-all ... mail complete      also puts the world in the states the IsMissionComplete_* checks look
//                                  for before more mails (2.2 and 4.15, see ApplyState), so both
//                                  branches of every check run. Lines "mail[A.S#n].complete.<key>=<value>".
//   plot complete                  RiPlotCompleteList (): one "SPECIALMISSION_*" line per completion
//                                  check in data (data/plot/complete.json)
//
// The point is determinism, not story realism: the scenes run back to back in one world, so a
// scene may see state a real game never has. Both runs (data and RI_PLOT_FROM_CODE=1) see the same.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <map>
#include <string>
#include <vector>

#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/agent.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/namegenerator.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/dialogscreen.h"
#include "world/computer/computerscreen/passwordscreen.h"
#include "world/computer/computerscreen/useridscreen.h"
#include "world/computer/computerscreen/logscreen.h"
#include "world/computer/computerscreen/bbsscreen.h"
#include "world/computer/computerscreen/linksscreen.h"
#include "world/computer/computerscreen/shareslistscreen.h"
#include "world/computer/computerscreen/cypherscreen.h"
#include "world/computer/computerscreen/highsecurityscreen.h"
#include "world/computer/computerscreen/disconnectedscreen.h"
#include "world/generator/plotgenerator.h"
#include "world/scheduler/eventscheduler.h"
#include "world/scheduler/runplotsceneevent.h"

#include "reimagined/bot/bot.h"
#include "reimagined/story/story.h"
#include "reimagined/plot/plotaccess.h"
#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotreplies.h"
#include "reimagined/plot/plotops.h"

namespace {

typedef std::map<std::string, std::string> Facts;

std::string Esc ( const char *s )
{
    if ( !s ) return "(null)";
    std::string out;
    for ( const char *p = s; *p; ++p ) {
        if ( *p == '\n' ) out += "\\n";
        else if ( *p == '\r' ) out += "\\r";
        else if ( *p == '\\' ) out += "\\\\";
        else out += *p;
    }
    return out;
}

std::string Int ( int v ) { char b [32]; snprintf ( b, sizeof b, "%d", v ); return b; }
std::string Flt ( float v ) { char b [64]; snprintf ( b, sizeof b, "%.4f", (double) v ); return b; }
std::string Idx ( const std::string &k, int i ) { return k + "[" + Int ( i ) + "]"; }
std::string DateStr ( Date &d ) { return Esc ( d.GetLongString () ); }

void Put ( Facts &f, const std::string &k, const std::string &v ) { f [k] = v; }
void PutS ( Facts &f, const std::string &k, const char *v ) { f [k] = Esc ( v ); }

// A key for the n-th item with this name in a list: "<prefix>[<name>#n]".
std::string Occurrence ( std::map<std::string, int> &seen, const std::string &prefix, const char *name )
{
    std::string n = Esc ( name );
    int k = seen [prefix + n]++;
    return prefix + "[" + n + "#" + Int ( k ) + "]";
}

std::string Links ( LList<char *> &links )
{
    std::string out;
    for ( int i = 0; i < links.Size (); ++i ) out += ( i ? "," : "" ) + Esc ( links.GetData ( i ) );
    return out;
}

std::string Codes ( BTree<char *> &codes )
{
    std::string out;
    DArray<char *> *keys = codes.ConvertIndexToDArray ();
    DArray<char *> *vals = codes.ConvertToDArray ();
    for ( int i = 0; i < keys->Size (); ++i ) {
        if ( !keys->ValidIndex ( i ) || !vals->ValidIndex ( i ) ) continue;
        if ( !out.empty () ) out += ",";
        out += Esc ( keys->GetData ( i ) ) + ":" + Esc ( vals->GetData ( i ) );
    }
    delete keys;
    delete vals;
    return out;
}

std::string DataLine ( Data *d )
{
    if ( !d ) return "none";
    return Esc ( d->title ) + " type " + Int ( d->TYPE ) + " size " + Int ( d->size ) + " enc " + Int ( d->encrypted ) +
           " comp " + Int ( d->compressed ) + " version " + Flt ( d->version ) + " software " + Int ( d->softwareTYPE );
}

// ---- plot state ---------------------------------------------------------------------------

void DescribePlot ( Facts &f, const std::string &p )
{
    PlotGenerator &pg = game->GetWorld ()->plotgenerator;
    Put  ( f, p + "act", Int ( RiPlotAccess::Act ( pg ) ) );
    Put  ( f, p + "scene", Int ( RiPlotAccess::Scene ( pg ) ) );
    PutS ( f, p + "act1scene3agent", RiPlotAccess::Act1Scene3Agent ( pg ) );
    PutS ( f, p + "act1scene4agent", RiPlotAccess::Act1Scene4Agent ( pg ) );
    PutS ( f, p + "act2scene1agent", RiPlotAccess::Act2Scene1Agent ( pg ) );
    PutS ( f, p + "saveitforthejury_guytobeframed", RiPlotAccess::SaveItForTheJuryGuy ( pg ) );
    PutS ( f, p + "saveitforthejury_targetbankip", RiPlotAccess::SaveItForTheJuryBank ( pg ) );
    PutS ( f, p + "tracer_lastknownip", RiPlotAccess::TracerLastKnownIp ( pg ) );
    Put  ( f, p + "playervisitsplotsites", Int ( RiPlotAccess::PlayerVisitsPlotSites ( pg ) ) );
    Put  ( f, p + "playercancelsmail", Int ( RiPlotAccess::PlayerCancelsMail ( pg ) ) );
    Put  ( f, p + "playerloyalty", Int ( RiPlotAccess::PlayerLoyalty ( pg ) ) );
    Put  ( f, p + "completed_tracer", Int ( RiPlotAccess::CompletedTracer ( pg ) ) );
    Put  ( f, p + "completed_takemetoyourleader", Int ( RiPlotAccess::CompletedTakeMeToYourLeader ( pg ) ) );
    Put  ( f, p + "completed_arcinfiltration", Int ( RiPlotAccess::CompletedArcInfiltration ( pg ) ) );
    Put  ( f, p + "completed_darwin", Int ( RiPlotAccess::CompletedDarwin ( pg ) ) );
    Put  ( f, p + "completed_saveitforthejury", Int ( RiPlotAccess::CompletedSaveItForTheJury ( pg ) ) );
    Put  ( f, p + "completed_shinyhammer", Int ( RiPlotAccess::CompletedShinyHammer ( pg ) ) );
    Put  ( f, p + "numuses_revelation", Int ( RiPlotAccess::NumUsesRevelation ( pg ) ) );
    Put  ( f, p + "version_revelation", Flt ( RiPlotAccess::VersionRevelation ( pg ) ) );
    Put  ( f, p + "version_faith", Flt ( RiPlotAccess::VersionFaith ( pg ) ) );
    Put  ( f, p + "specialmissionscompleted", Int ( pg.specialmissionscompleted ) );
    Put  ( f, p + "infected", Links ( pg.infected ) );
    Put  ( f, p + "revelation_releaseuncontrolled", Int ( pg.revelation_releaseuncontrolled ) );
    Put  ( f, p + "revelation_releasefailed", Int ( pg.revelation_releasefailed ) );
    Put  ( f, p + "revelation_arcbusted", Int ( pg.revelation_arcbusted ) );
}

std::string FactsText ( const Facts &f, const std::string &prefix = "" )
{
    std::string out;
    for ( Facts::const_iterator it = f.begin (); it != f.end (); ++it ) out += prefix + it->first + "=" + it->second + "\n";
    return out;
}

// ---- the world the scenes touch -----------------------------------------------------------

// Mission::GetDetails and GetFullDetails assert on NULL (the tutorial's test mission has none), so the
// text fields are read through member pointers, which a derived class may take legally.
struct MissionText : Mission {
    static char *Mission::*Details ()     { return &MissionText::details; }
    static char *Mission::*FullDetails () { return &MissionText::fulldetails; }
};

struct MessageText : Message {
    static char *Message::*Subject () { return &MessageText::subject; }
    static char *Message::*Body ()    { return &MessageText::body; }
};

void DescribeMission ( Facts &f, const std::string &k, Mission *m )
{
    Put  ( f, k + ".type", Int ( m->TYPE ) );
    PutS ( f, k + ".employer", m->employer );
    PutS ( f, k + ".contact", m->contact );
    PutS ( f, k + ".details", m->*MissionText::Details () );
    PutS ( f, k + ".fulldetails", m->*MissionText::FullDetails () );
    PutS ( f, k + ".whysomuchmoney", m->GetWhySoMuchMoney () );
    PutS ( f, k + ".howsecure", m->GetHowSecure () );
    PutS ( f, k + ".whoisthetarget", m->GetWhoIsTheTarget () );
    Put  ( f, k + ".createdate", DateStr ( m->createdate ) );
    Put  ( f, k + ".duedate", m->GetDueDate () ? DateStr ( *m->GetDueDate () ) : std::string ( "none" ) );
    Put  ( f, k + ".completion", Esc ( m->completionA ) + " | " + Esc ( m->completionB ) + " | " + Esc ( m->completionC ) +
                                 " | " + Esc ( m->completionD ) + " | " + Esc ( m->completionE ) );
    Put  ( f, k + ".payment", Int ( m->payment ) + " max " + Int ( m->maxpayment ) + " method " + Int ( m->paymentmethod ) );
    Put  ( f, k + ".difficulty", Int ( m->difficulty ) );
    Put  ( f, k + ".rating", "min " + Int ( m->minuplinkrating ) + " accept " + Int ( m->acceptrating ) + " npcpriority " + Int ( m->npcpriority ) );
    Put  ( f, k + ".links", Links ( m->links ) );
    Put  ( f, k + ".codes", Codes ( m->codes ) );
}

void DescribeScreen ( Facts &f, const std::string &k, ComputerScreen *cs )
{
    if ( !cs ) { Put ( f, k, "none" ); return; }
    PutS ( f, k + ".title", cs->maintitle );
    PutS ( f, k + ".subtitle", cs->subtitle );
    Put  ( f, k + ".oid", Int ( cs->GetOBJECTID () ) );
    if ( MessageScreen *s = dynamic_cast<MessageScreen *> ( cs ) ) {
        PutS ( f, k + ".text", s->textmessage );
        PutS ( f, k + ".button", s->buttonmessage );
        Put  ( f, k + ".next", Int ( s->nextpage ) );
        Put  ( f, k + ".mailthistome", Int ( s->mailthistome ) );
    }
    else if ( PasswordScreen *s = dynamic_cast<PasswordScreen *> ( cs ) ) {
        PutS ( f, k + ".password", s->password );
        Put  ( f, k + ".difficulty", Int ( s->difficulty ) );
        Put  ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( UserIDScreen *s = dynamic_cast<UserIDScreen *> ( cs ) ) {
        Put ( f, k + ".difficulty", Int ( s->difficulty ) );
        Put ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( CypherScreen *s = dynamic_cast<CypherScreen *> ( cs ) ) {
        Put ( f, k + ".difficulty", Int ( s->difficulty ) );
        Put ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( HighSecurityScreen *s = dynamic_cast<HighSecurityScreen *> ( cs ) ) {
        for ( int i = 0; i < s->systems.Size (); ++i ) {
            MenuScreenOption *o = s->systems.GetData ( i );
            if ( o ) Put ( f, Idx ( k + ".system", i ), Esc ( o->caption.c_str () ) + " | " + Esc ( o->tooltip.c_str () ) +
                           " -> " + Int ( o->nextpage ) + " security " + Int ( o->security ) );
        }
        Put ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( MenuScreen *s = dynamic_cast<MenuScreen *> ( cs ) ) {
        for ( int i = 0; i < s->NumOptions (); ++i )
            Put ( f, Idx ( k + ".option", i ), Esc ( s->GetCaption ( i ) ) + " | " + Esc ( s->GetTooltip ( i ) ) +
                  " -> " + Int ( s->GetNextPage ( i ) ) + " security " + Int ( s->GetSecurity ( i ) ) );
    }
    else if ( DialogScreen *s = dynamic_cast<DialogScreen *> ( cs ) ) {
        for ( int i = 0; i < s->widgets.Size (); ++i ) {
            DialogScreenWidget *w = s->widgets.GetData ( i );
            if ( !w ) continue;
            char b [160];
            snprintf ( b, sizeof b, " | type %d at %d,%d size %dx%d data %d,%d", w->WIDGETTYPE, w->x, w->y, w->width, w->height, w->data1, w->data2 );
            Put ( f, Idx ( k + ".widget", i ), Esc ( w->GetName () ) + " | " + Esc ( w->GetCaption () ) + " | " + Esc ( w->GetTooltip () ) +
                  " | " + Esc ( w->GetStringData1 () ) + " | " + Esc ( w->GetStringData2 () ) + b );
        }
        PutS ( f, k + ".returnkey", s->returnkeybutton );
        PutS ( f, k + ".escapekey", s->escapekeybutton );
    }
    else if ( LogScreen *s = dynamic_cast<LogScreen *> ( cs ) ) {
        Put ( f, k + ".target", Int ( s->TARGET ) );
        Put ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( LinksScreen *s = dynamic_cast<LinksScreen *> ( cs ) ) {
        Put ( f, k + ".links", Int ( s->SCREENTYPE ) );
        Put ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( BBSScreen *s = dynamic_cast<BBSScreen *> ( cs ) ) {
        Put ( f, k + ".next", Int ( s->nextpage ) );
        Put ( f, k + ".contact", Int ( s->contactpage ) );
    }
    else if ( SharesListScreen *s = dynamic_cast<SharesListScreen *> ( cs ) ) {
        Put ( f, k + ".shares", Int ( s->SCREENTYPE ) );
        Put ( f, k + ".next", Int ( s->nextpage ) );
        Put ( f, k + ".view", Int ( s->viewpage ) );
    }
    else if ( DisconnectedScreen *s = dynamic_cast<DisconnectedScreen *> ( cs ) ) {
        PutS ( f, k + ".text", s->textmessage );
        Put  ( f, k + ".next", Int ( s->nextpage ) );
    }
    else if ( GenericScreen *s = dynamic_cast<GenericScreen *> ( cs ) ) {
        Put ( f, k + ".screentype", Int ( s->SCREEN_TYPE ) );
        Put ( f, k + ".next", Int ( s->nextpage ) );
    }
}

void DescribeFiles ( Facts &f, const std::string &k, DataBank &db )
{
    int files = 0, n = db.NumDataFiles ();
    for ( int i = 0; files < n && i < 100000; ++i ) {
        Data *d = db.GetDataFile ( i );
        if ( !d ) continue;
        Put ( f, Idx ( k + ".file", files++ ), DataLine ( d ) );
    }
    Put ( f, k + ".databank_size", Int ( db.GetSize () ) );
}

void DescribeComputer ( Facts &f, Computer *comp )
{
    std::string k = std::string ( "computer[" ) + Esc ( comp->name ) + "]";
    PutS ( f, k + ".company", comp->companyname );
    PutS ( f, k + ".ip", comp->ip );
    Put  ( f, k + ".type", Int ( comp->TYPE ) );
    Put  ( f, k + ".trace", Int ( comp->tracespeed ) + " action " + Int ( comp->traceaction ) );
    Put  ( f, k + ".flags", "targetable " + Int ( comp->istargetable ) + " open " + Int ( comp->isexternallyopen ) + " running " + Int ( comp->isrunning ) );
    Put  ( f, k + ".infected_revelation", Flt ( comp->isinfected_revelation ) );
    for ( int i = 0; i < comp->screens.Size (); ++i )
        DescribeScreen ( f, Idx ( k + ".screen", i ), comp->screens.ValidIndex ( i ) ? comp->screens.GetData ( i ) : NULL );
    DescribeFiles ( f, k, comp->databank );
    for ( int i = 0; i < comp->logbank.logs.Size (); ++i ) {
        if ( !comp->logbank.logs.ValidIndex ( i ) ) continue;
        AccessLog *al = comp->logbank.logs.GetData ( i );
        if ( !al ) continue;
        Put ( f, Idx ( k + ".log", i ), DateStr ( al->date ) + " | " + Esc ( al->fromip ) + " | " + Esc ( al->fromname ) +
              " | " + Esc ( al->data1 ) + " | " + Esc ( al->data2 ) + " | " + Esc ( al->data3 ) +
              " | type " + Int ( al->TYPE ) + " suspicious " + Int ( al->SUSPICIOUS ) );
    }
}

void Snapshot ( Facts &f )
{
    World *w = game->GetWorld ();
    DescribePlot ( f, "plot." );
    Put ( f, "game.speed", Int ( game->GameSpeed () ) );
    Put ( f, "game.codewon", Int ( game->IsCodeWon () ) );

    const std::map<std::string, int> &flags = RiStoryFlags ();
    for ( std::map<std::string, int>::const_iterator it = flags.begin (); it != flags.end (); ++it )
        Put ( f, "story.flag[" + Esc ( it->first.c_str () ) + "]", Int ( it->second ) );

    std::map<std::string, int> seen;
    CompanyUplink *cu = (CompanyUplink *) w->GetCompany ( (char *) "Uplink" );
    if ( cu ) {
        for ( int i = 0; i < cu->news.Size (); ++i ) {
            News *n = cu->news.GetData ( i );
            if ( !n ) continue;
            std::string k = Occurrence ( seen, "news", n->headline );
            PutS ( f, k + ".details", n->GetDetails () );
            Put  ( f, k + ".date", DateStr ( n->date ) );
            Put  ( f, k + ".data", Int ( n->NEWSTYPE ) + " | " + Esc ( n->data1 ) + " | " + Esc ( n->data2 ) );
        }
        for ( int i = 0; i < cu->missions.Size (); ++i ) {
            Mission *m = cu->missions.GetData ( i );
            if ( m ) DescribeMission ( f, Occurrence ( seen, "bbs", m->description ), m );
        }
    }

    Player *pl = w->GetPlayer ();
    Put ( f, "player.balance", Int ( pl->GetBalance () ) );
    Put ( f, "player.rating", "uplink " + Int ( pl->rating.uplinkscore ) + " neuromancer " + Int ( pl->rating.neuromancerscore ) +
                              " credit " + Int ( pl->rating.creditrating ) );
    Put ( f, "player.links", Links ( pl->links ) );
    Put ( f, "player.codes", Codes ( pl->codes ) );
    DescribeFiles ( f, "player.gateway", pl->gateway.databank );
    for ( int i = 0; i < pl->messages.Size (); ++i ) {
        Message *m = pl->messages.GetData ( i );
        if ( !m ) continue;
        std::string k = Occurrence ( seen, "message", m->*MessageText::Subject () );
        PutS ( f, k + ".from", m->from );
        PutS ( f, k + ".to", m->to );
        PutS ( f, k + ".body", m->*MessageText::Body () );
        Put  ( f, k + ".date", DateStr ( m->date ) );
        Put  ( f, k + ".links", Links ( m->links ) );
        Put  ( f, k + ".codes", Codes ( m->codes ) );
        Put  ( f, k + ".data", DataLine ( m->GetData () ) );
    }
    for ( int i = 0; i < pl->missions.Size (); ++i ) {
        Mission *m = pl->missions.GetData ( i );
        if ( m ) DescribeMission ( f, Occurrence ( seen, "mission", m->description ), m );
    }

    std::map<std::string, std::vector<std::string> > sched;
    for ( int i = 0; i < w->scheduler.events.Size (); ++i ) {
        RunPlotSceneEvent *e = dynamic_cast<RunPlotSceneEvent *> ( w->scheduler.events.GetData ( i ) );
        if ( e ) sched [Int ( e->act ) + "." + Int ( e->scene )].push_back ( DateStr ( e->rundate ) );
    }
    for ( std::map<std::string, std::vector<std::string> >::iterator it = sched.begin (); it != sched.end (); ++it ) {
        std::sort ( it->second.begin (), it->second.end () );
        std::string v;
        for ( size_t i = 0; i < it->second.size (); ++i ) v += ( i ? ", " : "" ) + it->second [i];
        Put ( f, "schedule[" + it->first + "]", v );
    }

    DArray<Person *> *people = w->people.ConvertToDArray ();
    for ( int i = 0; i < people->Size (); ++i ) {
        if ( !people->ValidIndex ( i ) ) continue;
        Person *p = people->GetData ( i );
        if ( p && p->GetStatus () != PERSON_STATUS_NONE ) Put ( f, "person[" + Esc ( p->name ) + "].status", Int ( p->GetStatus () ) );
    }
    delete people;

    DArray<Computer *> *comps = w->computers.ConvertToDArray ();
    for ( int i = 0; i < comps->Size (); ++i )
        if ( comps->ValidIndex ( i ) && comps->GetData ( i ) ) DescribeComputer ( f, comps->GetData ( i ) );
    delete comps;
}

// Changed and added facts as "<prefix><key>=<value>", removed ones as "<prefix><key>=<removed>".
std::string Diff ( const Facts &before, const Facts &after, const std::string &prefix )
{
    std::string out;
    Facts::const_iterator b = before.begin (), a = after.begin ();
    while ( b != before.end () || a != after.end () ) {
        if ( a == after.end () || ( b != before.end () && b->first < a->first ) ) { out += prefix + b->first + "=<removed>\n"; ++b; }
        else if ( b == before.end () || a->first < b->first ) { out += prefix + a->first + "=" + a->second + "\n"; ++a; }
        else { if ( a->second != b->second ) out += prefix + a->first + "=" + a->second + "\n"; ++a; ++b; }
    }
    return out;
}

// Every scene PlotGenerator::Run_Scene knows, in story order. 5.7 (the uncontrolled release,
// game over) runs last.
const int kScenes [][2] = {
    { 1, 1 }, { 1, 2 }, { 1, 3 }, { 1, 4 }, { 1, 5 }, { 1, 7 }, { 1, 8 },
    { 2, 1 }, { 2, 2 }, { 2, 3 },
    { 3, 1 }, { 3, 2 }, { 3, 3 }, { 3, 4 },
    { 4, 1 }, { 4, 2 }, { 4, 3 }, { 4, 4 }, { 4, 5 }, { 4, 6 }, { 4, 7 }, { 4, 8 }, { 4, 9 }, { 4, 10 },
    { 4, 11 }, { 4, 12 }, { 4, 13 }, { 4, 14 }, { 4, 15 },
    { 5, 1 }, { 5, 2 }, { 5, 3 }, { 5, 4 }, { 5, 5 }, { 5, 6 },
    { 6, 1 }, { 6, 2 }, { 6, 3 },
    { 5, 7 },
};

// ---- the player's mail to ARC / Arunmor ------------------------------------------------------

struct MailSpec
{
    std::string to;             // "ARC" | "ARUNMOR"
    std::string attach;         // attached file title ("" = none)
    float       version;
    bool        program;        // DATATYPE_PROGRAM, else DATATYPE_DATA
    int         mission;        // SPECIALMISSION_* named in the body, -1 = none
    MailSpec ( const char *t, int m = -1 ) : to ( t ), version ( 1.0f ), program ( true ), mission ( m ) {}
    MailSpec ( const char *t, const char *a, float v, bool prog ) : to ( t ), attach ( a ), version ( v ), program ( prog ), mission ( -1 ) {}
};

// Mails the company as the player would (Person::Update hands a player's mail to these two), then
// prints "<prefix>handled=", the reply report line and what changed in the world.
std::string SendMail ( const MailSpec &m, const std::string &prefix )
{
    PlotGenerator &pg = game->GetWorld ()->plotgenerator;
    Facts before, after;
    Snapshot ( before );
    std::string body = "Harness mail";
    if ( m.mission >= 0 ) body = body + "\n" + PlotGenerator::SpecialMissionDescription ( m.mission );
    Message *msg = new Message ();
    msg->SetFrom ( (char *) "PLAYER" );
    msg->SetTo ( (char *) ( m.to == "ARC" ? "internal@ARC.net" : "internal@Arunmor.net" ) );
    msg->SetSubject ( (char *) "Harness mail" );
    msg->SetBody ( (char *) body.c_str () );
    if ( !m.attach.empty () ) {
        Data *data = new Data ();
        data->SetTitle ( (char *) m.attach.c_str () );
        data->SetDetails ( m.program ? DATATYPE_PROGRAM : DATATYPE_DATA, 3, 0, 0, m.version, m.program ? SOFTWARETYPE_OTHER : SOFTWARETYPE_NONE );
        msg->AttachData ( data );           // copies it
        delete data;
    }
    RiPlotReplyResetReport ();
    RiPlotCompleteResetReport ();
    bool handled = m.to == "ARC" ? pg.PlayerContactsARC ( msg ) : pg.PlayerContactsARUNMOR ( msg );
    delete msg;
    std::string out = prefix + "mail=" + m.to + ( m.attach.empty () ? "" : " attach " + m.attach + " " + Flt ( m.version ) +
                      ( m.program ? " program" : " data" ) ) + ( m.mission >= 0 ? " mission " + Int ( m.mission ) : "" ) + "\n";
    out += prefix + "handled=" + Int ( handled ) + "\n";
    std::string report = RiPlotReplyReport () + RiPlotCompleteReport ();
    size_t pos = 0;
    while ( pos < report.size () ) {
        size_t nl = report.find ( '\n', pos );
        if ( nl == std::string::npos ) nl = report.size ();
        if ( nl > pos ) out += prefix + report.substr ( pos, nl - pos ) + "\n";
        pos = nl + 1;
    }
    Snapshot ( after );
    return out + Diff ( before, after, prefix );
}

// The mails run-all sends after scene <id> with "mail" (and "backfire"), chosen so that every
// branch of PlayerContactsARC / ARUNMOR runs in one of the parity runs. "sinkhole" / "completed"
// mark harness steps around them (see RunMails).
MailSpec State ( const char *name ) { MailSpec m ( "state" ); m.attach = name; return m; }

void MailSteps ( const std::string &id, bool backfire, bool complete, std::vector<MailSpec> &out )
{
    if ( id == "1.1" || id == "5.1" ) {                     // acts 1 and 5: not handled
        out.push_back ( MailSpec ( "ARC" ) );
        out.push_back ( MailSpec ( "ARUNMOR" ) );
    }
    else if ( id == "2.1" ) {
        out.push_back ( MailSpec ( "sinkhole" ) );          // B3 Sinkhole (flag on until the next ARUNMOR mail):
        out.push_back ( MailSpec ( "ARC" ) );               //   neither company answers
        out.push_back ( MailSpec ( "ARUNMOR" ) );
        out.push_back ( MailSpec ( "ARUNMOR" ) );           // 2.1: Arunmor has nothing to say
        out.push_back ( MailSpec ( "ARC" ) );               // 2.1: the player accepts ARC's offer
    }
    else if ( id == "2.2" ) {
        if ( complete ) {                                   // Maiden Flight check, Arunmor not infected: not complete
            out.push_back ( State ( "arunmor_clean" ) );
            out.push_back ( MailSpec ( "ARC" ) );
            out.push_back ( State ( "arunmor_restore" ) );
        }
        out.push_back ( MailSpec ( "ARC" ) );               // Maiden Flight check
    }
    else if ( id == "2.3" ) {
        out.push_back ( MailSpec ( "ARC" ) );               // Maiden Flight check
        out.push_back ( MailSpec ( "ARUNMOR" ) );           // no attachment
        out.push_back ( MailSpec ( "ARUNMOR", "Revelation", 1.0f, false ) );        // not a program
        out.push_back ( MailSpec ( "ARUNMOR", "RevelationCore", 1.0f, true ) );     // another title
        if ( backfire ) out.push_back ( MailSpec ( "ARUNMOR", "Revelation", 1.0f, true ) );
    }
    else if ( id == "3.1" ) {
        out.push_back ( MailSpec ( "ARC" ) );               // act 3: not handled
        out.push_back ( MailSpec ( "ARUNMOR" ) );           // no attachment
        out.push_back ( MailSpec ( "ARUNMOR", "Revelation", 5.0f, true ) );         // newer (unless loyal to Arunmor)
        out.push_back ( MailSpec ( "ARUNMOR", "Revelation", 5.0f, true ) );         // the same again: older
        out.push_back ( MailSpec ( "ARUNMOR", "Revelation", 9.0f, false ) );        // not a program
    }
    else if ( id == "4.15" ) {
        for ( int round = 0; round < 2; ++round ) {
            if ( round == 1 ) out.push_back ( MailSpec ( "completed" ) );   // the completed_* flags set
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_DARWIN ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SAVEITFORTHEJURY ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SHINYHAMMER ) );
            out.push_back ( MailSpec ( "ARC" ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_TRACER ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_TAKEMETOYOURLEADER ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_ARCINFILTRATION ) );
            out.push_back ( MailSpec ( "ARUNMOR" ) );
        }
        if ( complete ) {                                   // the other branch of each check
            out.push_back ( State ( "reset_completed" ) );
            out.push_back ( State ( "arunmor_infection_-1" ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_TAKEMETOYOURLEADER ) );    // not infected: no
            out.push_back ( State ( "arunmor_infection_0" ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_TAKEMETOYOURLEADER ) );    // >= 0.0: complete
            out.push_back ( State ( "tracer_hit" ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_TRACER ) );                // ping from ARC: complete
            out.push_back ( State ( "revelation_files" ) );
            out.push_back ( MailSpec ( "ARUNMOR", SPECIALMISSION_ARCINFILTRATION ) );       // files found
            out.push_back ( State ( "darwin_files" ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_DARWIN ) );                    // files found
            out.push_back ( State ( "framed_other" ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SAVEITFORTHEJURY ) );          // the wrong person
            out.push_back ( State ( "framed_him" ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SAVEITFORTHEJURY ) );          // traced to him
            out.push_back ( State ( "reset_completed" ) );
            out.push_back ( State ( "arrest_news" ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SAVEITFORTHEJURY ) );          // his arrest in the news
            const char *lan [3] = { "lan_0_1", "lan_0_0", "lan_1_1" };
            for ( int i = 0; i < 3; ++i ) {
                out.push_back ( State ( "reset_completed" ) );
                out.push_back ( State ( lan [i] ) );
                out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SHINYHAMMER ) );           // the three successes
            }
            out.push_back ( State ( "reset_completed" ) );
            out.push_back ( State ( "lan_1_0" ) );
            out.push_back ( MailSpec ( "ARC", SPECIALMISSION_SHINYHAMMER ) );               // total failure
        }
    }
}

// ---- harness states for the completion checks ("complete") ---------------------------------
// Each changes the world directly, the same way in the data and code runs (no random numbers).

void PutHarnessFile ( Computer *comp, const std::string &title, int size, int encrypted )
{
    Data *data = new Data ();
    data->SetTitle ( (char *) title.c_str () );
    data->SetDetails ( DATATYPE_DATA, size, encrypted, 0, 1.0f, SOFTWARETYPE_NONE );
    comp->databank.SetSize ( comp->databank.GetSize () + size );
    if ( !comp->databank.PutData ( data ) ) delete data;
}

// Files for IsMissionComplete_ARCInfiltration / _Darwin: an encrypted one (skipped), index 2 twice
// (counted once), index 10 (out of range), a lowercase title (no match) and index 7.
void PutHarnessFiles ( Computer *comp, const std::string &word )
{
    PutHarnessFile ( comp, word + " 2.dat", 9, 1 );
    PutHarnessFile ( comp, word + " 2.dat", 10, 0 );
    PutHarnessFile ( comp, word + " 2.dat", 11, 0 );
    PutHarnessFile ( comp, word + " 10.dat", 4, 0 );
    std::string lower = word;
    for ( size_t i = 0; i < lower.size (); ++i ) if ( lower [i] >= 'A' && lower [i] <= 'Z' ) lower [i] = (char) ( lower [i] - 'A' + 'a' );
    PutHarnessFile ( comp, lower + " 3.dat", 5, 0 );
    PutHarnessFile ( comp, word + " 7.dat", 50, 0 );
}

Computer *NamedComputer ( const std::string &name ) { return game->GetWorld ()->GetComputer ( (char *) name.c_str () ); }

void AddSuspiciousConnection ( Computer *bank, Computer *from )
{
    AccessLog *al = new AccessLog ();
    al->SetProperties ( &(game->GetWorld ()->date), from->ip, (char *) "harness", LOG_SUSPICIOUS, LOG_TYPE_CONNECTIONOPENED );
    bank->logbank.AddLog ( al );
}

void AddArrestNews ( const char *name, const char *ip )
{
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
    if ( !cu ) return;
    News *news = new News ();
    news->SetHeadline ( (char *) "Harness arrest" );
    news->SetDetails ( (char *) "Harness arrest" );
    news->SetData ( NEWS_TYPE_ARREST, (char *) name, (char *) ip );
    cu->CreateNews ( news );
}

// Returns false when something the state needs is not in this world (nothing changed).
bool ApplyState ( const std::string &name )
{
    PlotGenerator &pg = game->GetWorld ()->plotgenerator;
    static float savedInfection = 0.0f;
    Computer *arunmorIs = NamedComputer ( NameGenerator::GenerateInternalServicesServerName ( (char *) "Arunmor" ) );
    if ( name == "arunmor_clean" || name == "arunmor_restore" || name.compare ( 0, 18, "arunmor_infection_" ) == 0 ) {
        if ( !arunmorIs ) return false;
        if ( name == "arunmor_clean" ) { savedInfection = arunmorIs->isinfected_revelation; arunmorIs->isinfected_revelation = 0.0f; }
        else if ( name == "arunmor_restore" ) arunmorIs->isinfected_revelation = savedInfection;
        else arunmorIs->isinfected_revelation = (float) atof ( name.c_str () + 18 );
        return true;
    }
    if ( name == "tracer_hit" ) {
        Computer *arcIs = NamedComputer ( NameGenerator::GenerateInternalServicesServerName ( (char *) "ARC" ) );
        if ( !arcIs ) return false;
        UplinkStrncpy ( RiPlotAccess::TracerLastKnownIp ( pg ), arcIs->ip, SIZE_VLOCATION_IP );
        return true;
    }
    if ( name == "revelation_files" || name == "darwin_files" ) {
        Computer *fs = NamedComputer ( NameGenerator::GenerateFileServerName ( (char *) ( name == "darwin_files" ? "ARC" : "Arunmor" ) ) );
        if ( !fs ) return false;
        PutHarnessFiles ( fs, name == "darwin_files" ? "DARWIN" : "REVELATION" );
        return true;
    }
    if ( name == "framed_other" || name == "framed_him" || name == "arrest_news" ) {
        Person *guy = game->GetWorld ()->GetPerson ( RiPlotAccess::SaveItForTheJuryGuy ( pg ) );
        VLocation *vl = game->GetWorld ()->GetVLocation ( RiPlotAccess::SaveItForTheJuryBank ( pg ) );
        Computer *bank = vl ? vl->GetComputer () : NULL;
        if ( !guy || !bank ) return false;
        std::string pcname = NameGenerator::GeneratePersonalComputerName ( guy->name );
        if ( pcname.size () > MAX_COMPUTERNAME - 1 ) pcname.resize ( MAX_COMPUTERNAME - 1 );
        Computer *pc = NamedComputer ( pcname );
        if ( name == "framed_him" ) {
            if ( !pc ) return false;
            AddSuspiciousConnection ( bank, pc );
            return true;
        }
        if ( name == "arrest_news" ) {
            AddArrestNews ( guy->name, "0.0.0.0" );         // his arrest, another bank
            AddArrestNews ( guy->name, bank->ip );
            return true;
        }
        // Someone else's personal computer: the first other one in the world's (sorted) list.
        Computer *other = NULL;
        DArray<Computer *> *comps = game->GetWorld ()->computers.ConvertToDArray ();
        for ( int i = 0; i < comps->Size () && !other; ++i ) {
            if ( !comps->ValidIndex ( i ) ) continue;
            Computer *c = comps->GetData ( i );
            if ( c && c->TYPE == COMPUTER_TYPE_PERSONALCOMPUTER && c != pc ) other = c;
        }
        delete comps;
        if ( !other ) return false;
        AddSuspiciousConnection ( bank, other );
        return true;
    }
    if ( name.compare ( 0, 4, "lan_" ) == 0 && name.size () == 7 ) {
        Computer *lan = NamedComputer ( NameGenerator::GenerateLANName ( (char *) "Arunmor" ) );
        if ( !lan ) return false;
        lan->isrunning = name [4] == '1';
        lan->databank.formatted = name [6] == '1';
        return true;
    }
    return false;
}

std::string RunMails ( const std::string &id, bool backfire, bool complete )
{
    std::vector<MailSpec> steps;
    MailSteps ( id, backfire, complete, steps );
    PlotGenerator &pg = game->GetWorld ()->plotgenerator;
    std::string out;
    bool sinkhole = false, completed = false, states = false;
    bool saved [6] = { false, false, false, false, false, false };
    bool *flags [6] = { &RiPlotAccess::CompletedTracer ( pg ), &RiPlotAccess::CompletedTakeMeToYourLeader ( pg ),
                        &RiPlotAccess::CompletedArcInfiltration ( pg ), &RiPlotAccess::CompletedDarwin ( pg ),
                        &RiPlotAccess::CompletedSaveItForTheJury ( pg ), &RiPlotAccess::CompletedShinyHammer ( pg ) };
    for ( size_t i = 0; i < steps.size (); ++i ) {
        if ( steps [i].to == "sinkhole" ) { sinkhole = true; RiStorySetFlag ( "b3.lattice.joined", 1 ); continue; }
        if ( steps [i].to == "completed" ) {
            completed = true;
            for ( int f = 0; f < 6; ++f ) { saved [f] = *flags [f]; *flags [f] = true; }
            continue;
        }
        std::string prefix = "mail[" + id + "#" + Int ( (int) i ) + "].";
        if ( steps [i].to == "state" ) {                    // "complete": a harness state, then the checks run
            if ( steps [i].attach == "reset_completed" ) {
                for ( int f = 0; f < 6; ++f ) *flags [f] = false;
                completed = false;                          // what the checks set from here on stays
            }
            else if ( !ApplyState ( steps [i].attach ) ) out += prefix + "complete.state[" + steps [i].attach + "]=missing\n";
            states = true;
            continue;
        }
        if ( sinkhole ) prefix += "sinkhole.";
        if ( completed ) prefix += "completed.";
        if ( states ) prefix += "complete.";
        out += SendMail ( steps [i], prefix );
        if ( sinkhole && steps [i].to == "ARUNMOR" ) { sinkhole = false; RiStorySetFlag ( "b3.lattice.joined", 0 ); }
    }
    if ( sinkhole ) RiStorySetFlag ( "b3.lattice.joined", 0 );
    if ( completed ) for ( int f = 0; f < 6; ++f ) *flags [f] = saved [f];
    return out;
}

std::string RunAll ( const std::string &args )
{
    // Optional flags after the loyalty reach branches the plain run does not: "cancelsmail" and
    // "visitsites" set playercancelsmail / playervisitsplotsites, "revelationfile" puts
    // RevelationCoreV0.7 in the player's gateway (the three ARC offers in scene 2.1), "maidenflight"
    // gives the player that special mission (scene 3.1 takes it away).
    std::string loyaltyName = args.substr ( 0, args.find ( ' ' ) );
    bool cancelsMail = args.find ( " cancelsmail" ) != std::string::npos;
    bool visitsSites = args.find ( " visitsites" ) != std::string::npos;
    bool revelationFile = args.find ( " revelationfile" ) != std::string::npos;
    bool maidenFlight = args.find ( " maidenflight" ) != std::string::npos;
    bool mail = args.find ( " mail" ) != std::string::npos;
    bool backfire = args.find ( " backfire" ) != std::string::npos;
    bool complete = args.find ( " complete" ) != std::string::npos;
    // "<loyalty>+" also reaches the late act 5 branches: after 5.6 one Revelation launch (so a system
    // is infected), then 5.5 twice (revelation_releasefailed is set: reset; then the AI's next move).
    bool extra = !loyaltyName.empty () && loyaltyName [loyaltyName.size () - 1] == '+';
    std::string base = extra ? loyaltyName.substr ( 0, loyaltyName.size () - 1 ) : loyaltyName;
    int loyalty;
    if ( base == "arc" ) loyalty = -1;
    else if ( base == "arunmor" ) loyalty = 1;
    else if ( base == "none" ) loyalty = 0;
    else return "error: plot run-all <arc|arunmor|none>[+]\n";

    PlotGenerator &pg = game->GetWorld ()->plotgenerator;
    RiPlotAccess::PlayerLoyalty ( pg ) = loyalty;
    if ( cancelsMail ) RiPlotAccess::PlayerCancelsMail ( pg ) = true;
    if ( visitsSites ) RiPlotAccess::PlayerVisitsPlotSites ( pg ) = true;
    if ( revelationFile ) {
        DataBank &db = game->GetWorld ()->GetPlayer ()->gateway.databank;
        Data *data = new Data ();
        data->SetTitle ( (char *) "RevelationCoreV0.7" );
        data->SetDetails ( DATATYPE_PROGRAM, 4, 0, 0, 0.7f, SOFTWARETYPE_OTHER );
        db.SetSize ( db.GetSize () + 4 );
        if ( !db.PutData ( data ) ) delete data;
    }

    // The same date and random numbers in every run of one world, whatever ran before this command:
    // making the agent can move the clock by a second or so of real time.
    Date start;
    start.SetDate ( GAME_START_DATE );
    game->GetWorld ()->date.SetDate ( &start );
    const char *seedEnv = getenv ( "UPLINK_SEED" );
    srand ( seedEnv && *seedEnv ? (unsigned) strtoul ( seedEnv, NULL, 10 ) : 1u );

    std::string out = "loyalty=" + args + "\n";
    std::string replies = RiPlotReplyList ();          // "reply ARC" lines: plotreplydata[ARC]=1
    for ( size_t pos = 0; pos < replies.size (); ) {
        size_t nl = replies.find ( '\n', pos );
        if ( nl == std::string::npos ) nl = replies.size ();
        if ( nl > pos + 6 ) out += "plotreplydata[" + replies.substr ( pos + 6, nl - pos - 6 ) + "]=1\n";
        pos = nl + 1;
    }
    std::string checks = RiPlotCompleteList ();        // "SPECIALMISSION_*" lines: plotcompletedata[...]=1
    for ( size_t pos = 0; pos < checks.size (); ) {
        size_t nl = checks.find ( '\n', pos );
        if ( nl == std::string::npos ) nl = checks.size ();
        if ( nl > pos ) out += "plotcompletedata[" + checks.substr ( pos, nl - pos ) + "]=1\n";
        pos = nl + 1;
    }
    Facts before;
    Snapshot ( before );
    std::vector<std::pair<int, int> > order;
    // "maidenflight": a harness step before the first scene gives the player that mission, built as
    // PlayerContactsARC builds it (RiPlotBuildSpecialMission), so its fields are in the dump.
    if ( maidenFlight ) order.push_back ( std::make_pair ( 0, 1 ) );
    for ( size_t i = 0; i < sizeof ( kScenes ) / sizeof ( kScenes [0] ); ++i ) {
        order.push_back ( std::make_pair ( kScenes [i][0], kScenes [i][1] ) );
        if ( extra && kScenes [i][0] == 5 && kScenes [i][1] == 6 ) {
            order.push_back ( std::make_pair ( 0, 0 ) );        // harness step: one launch
            order.push_back ( std::make_pair ( 5, 5 ) );
            order.push_back ( std::make_pair ( 5, 5 ) );
        }
    }
    std::map<std::string, int> runs;
    for ( size_t i = 0; i < order.size (); ++i ) {
        int act = order [i].first, scene = order [i].second;
        std::string id = Int ( act ) + "." + Int ( scene );
        int n = runs [id]++;
        std::string prefix = "scene[" + id + "]." + ( n ? "run" + Int ( n + 1 ) + "." : std::string () );
        if ( act == 0 ) prefix = scene == 1 ? "harness[maidenflight]." : "harness[launch].";
        RiPlotDataResetReport ();
        if ( act == 0 && scene == 1 ) {
            Mission *m = RiPlotBuildSpecialMission ( pg, SPECIALMISSION_MAIDENFLIGHT );
            if ( m ) game->GetWorld ()->GetPlayer ()->GiveMission ( m );
        }
        else if ( act == 0 ) {
            Computer *comp = WorldGenerator::GetRandomComputer ( COMPUTER_TYPE_INTERNALSERVICESMACHINE );
            if ( comp ) pg.RunRevelation ( comp->ip, RiPlotAccess::VersionRevelation ( pg ), false, 2 );
        }
        else pg.Run_Scene ( act, scene );
        std::string report = RiPlotDataReport ();
        size_t pos = 0;
        while ( pos < report.size () ) {
            size_t nl = report.find ( '\n', pos );
            if ( nl == std::string::npos ) nl = report.size ();
            if ( nl > pos ) out += prefix + report.substr ( pos, nl - pos ) + "\n";
            pos = nl + 1;
        }
        Facts after;
        Snapshot ( after );
        out += Diff ( before, after, prefix );
        before.swap ( after );
        if ( mail && act != 0 && n == 0 ) {
            std::string mails = RunMails ( id, backfire, complete );
            if ( !mails.empty () ) { out += mails; before.clear (); Snapshot ( before ); }
        }
    }
    out += "run-all=done\n";
    return out;
}

// plot mail <ARC|ARUNMOR> [attach <title> <version> [program|data]] [mission <SPECIALMISSION_*>]
std::string Mail ( const std::string &args )
{
    std::vector<std::string> w;
    for ( size_t pos = 0; pos < args.size (); ) {
        size_t sp = args.find ( ' ', pos );
        if ( sp == std::string::npos ) sp = args.size ();
        if ( sp > pos ) w.push_back ( args.substr ( pos, sp - pos ) );
        pos = sp + 1;
    }
    const char *usage = "error: plot mail <ARC|ARUNMOR> [attach <title> <version> [program|data]] [mission <SPECIALMISSION_*>]\n";
    if ( w.empty () || ( w [0] != "ARC" && w [0] != "ARUNMOR" ) ) return usage;
    MailSpec m ( w [0].c_str () );
    for ( size_t i = 1; i < w.size (); ++i ) {
        if ( w [i] == "attach" && i + 2 < w.size () ) {
            m.attach = w [i + 1];
            m.version = (float) atof ( w [i + 2].c_str () );
            i += 2;
            if ( i + 1 < w.size () && ( w [i + 1] == "program" || w [i + 1] == "data" ) ) m.program = w [++i] == "program";
        }
        else if ( w [i] == "mission" && i + 1 < w.size () ) {
            RiPlotCtx ctx;
            ctx.plot = &game->GetWorld ()->plotgenerator;
            ctx.where = "bot plot mail";
            ctx.abort = false;
            RiJson name = RiJson::Str ( w [++i] );
            m.mission = RiPlotConst ( &name, -1, ctx );
            if ( m.mission < 0 ) return usage;
        }
        else return usage;
    }
    return SendMail ( m, "" );
}

std::string BotPlot ( const std::string &args )
{
    size_t sp = args.find ( ' ' );
    std::string cmd = args.substr ( 0, sp ), rest = sp == std::string::npos ? "" : args.substr ( sp + 1 );
    while ( !rest.empty () && rest [rest.size () - 1] == ' ' ) rest.erase ( rest.size () - 1 );
    if ( cmd == "data" ) return RiPlotDataSceneList ();
    if ( cmd == "missions" ) return RiPlotDataMissionList ();
    if ( cmd == "report" ) return RiPlotDataReport () + RiPlotReplyReport () + RiPlotCompleteReport ();
    if ( cmd == "complete" ) return RiPlotCompleteList ();
    if ( !game || !game->IsRunning () || !game->GetWorld () || !game->GetWorld ()->GetPlayer () ) return "error: no game running\n";
    if ( cmd == "describe" ) { Facts f; DescribePlot ( f, "" ); return FactsText ( f ); }
    if ( cmd == "run-all" ) return RunAll ( rest );
    if ( cmd == "mail" ) return Mail ( rest );
    return "error: plot describe|report|data|missions|complete|run-all <arc|arunmor|none>[+]|mail <ARC|ARUNMOR> ...\n";
}

struct PlotBotRegistrar { PlotBotRegistrar () { RiBotRegisterCommand ( "plot", BotPlot ); } };
static PlotBotRegistrar g_plotBot;

} // namespace
