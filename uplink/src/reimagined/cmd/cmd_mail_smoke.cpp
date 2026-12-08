// ReImagined: smoke mode "cmdmail" for message.send and mission.complete {body} (cmd_agent.cpp, docs/reimagined/COMMANDS.md).
// Refusals; a mail to an unknown address bounces; answering a mail by inbox index; an attachment travels
// (a mail to the agent itself lands the file in gateway memory); a financial-records job answered with a
// wrong figure and then the right one; joining ARC by mail at act 2 scene 1 (reply, Revelation, Maiden Flight).

#include <stdio.h>
#include <string.h>
#include <string>

#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/vlocation.h"
#include "world/company/company.h"
#include "world/company/companyuplink.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/bankaccount.h"
#include "world/computer/bankcomputer.h"
#include "world/computer/databank.h"
#include "world/generator/missiongenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/plot/plotaccess.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
const RiJson *Arr ( const RiJson &r, const char *key ) { const RiJson *a = Res ( r ).Get ( key ); return a && !a->items.empty () ? a : NULL; }

bool HasReplyFrom ( const RiJson &r, const std::string &from )
{
    const RiJson *a = Res ( r ).Get ( "replies" );
    for ( size_t i = 0; a && i < a->items.size (); ++i ) if ( a->items [i].GetString ( "from", "" ) == from ) return true;
    return false;
}

// A financial-records job on some bank, taken off the BBS into the agent's list. Returns its index.
int GiveFinancialJob ( Player *p, Mission *&out )
{
    out = NULL;
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    DArray<VLocation *> *locs = game->GetWorld ()->locations.ConvertToDArray ();
    for ( int i = 0; locs && i < locs->Size () && !out; ++i ) {
        Computer *c = locs->ValidIndex ( i ) && locs->GetData ( i ) ? locs->GetData ( i )->GetComputer () : NULL;
        if ( !c || c->GetOBJECTID () != OID_BANKCOMPUTER || c->TYPE != COMPUTER_TYPE_PUBLICBANKSERVER ) continue;
        for ( int t = 0; t < 4 && !out; ++t ) {
            Company *e = WorldGenerator::GetRandomCompany ();
            if ( !e || strcmp ( e->name, "Uplink" ) == 0 ) continue;
            Mission *m = MissionGenerator::Generate_FindData_FinancialRecord ( e, c );
            if ( !m ) continue;
            for ( int k = 0; cu && k < cu->missions.Size (); ++k )
                if ( cu->missions.GetData ( k ) == m ) { cu->missions.RemoveData ( k ); p->GiveMission ( m ); out = m; break; }
        }
    }
    delete locs;
    for ( int i = 0; out && i < p->missions.Size (); ++i ) if ( p->missions.GetData ( i ) == out ) return i;
    return -1;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );

    // refusals
    FAILIF ( Code ( Run ( "message.send", RiJson::Object ().Set ( "body", RiJson::Str ( "hi" ) ) ) ) != "no_recipient", "a mail with no recipient not refused" );
    FAILIF ( Code ( Run ( "message.send", RiJson::Object ().Set ( "to", RiJson::Str ( "PLAYER" ) ).Set ( "attach", RiJson::Str ( "No_Such_File" ) ) ) ) != "not_owned",
             "an attachment the agent does not have not refused" );
    FAILIF ( Code ( Run ( "message.send", RiJson::Object ().Set ( "reply", RiJson::Num ( 9999 ) ) ) ) != "no_message", "replying to a missing mail not refused" );

    // unknown address: the mail server bounces it
    RiJson b = Run ( "message.send", RiJson::Object ().Set ( "to", RiJson::Str ( "nobody@nowhere.net" ) ).Set ( "subject", RiJson::Str ( "hello" ) ).Set ( "body", RiJson::Str ( "anyone?" ) ) );
    FAILIF ( !b.GetBool ( "ok", false ) || Res ( b ).GetBool ( "delivered", true ) || !HasReplyFrom ( b, "MAIL SERVER" ), "bounce: %s", W ( b ).c_str () );
    int bounce = (int) Arr ( b, "replies" )->items [0].GetInt ( "index", -1 );

    // answer that mail by index: goes to its sender with "Re: " in front
    RiJson r = Run ( "message.send", RiJson::Object ().Set ( "reply", RiJson::Num ( bounce ) ).Set ( "body", RiJson::Str ( "sorry" ) ) );
    FAILIF ( !r.GetBool ( "ok", false ) || Res ( r ).GetString ( "to", "" ) != "MAIL SERVER" || Res ( r ).GetInt ( "reply_to", -1 ) != bounce, "reply: %s", W ( r ).c_str () );

    // an attachment travels: a mail to the agent itself puts a copy in gateway memory
    DataBank &db = p->gateway.databank;
    std::string file;
    for ( int i = 0; i < db.GetDataSize () && file.empty (); ++i ) if ( db.GetDataFile ( i ) ) file = db.GetDataFile ( i )->title.str ();
    FAILIF ( file.empty (), "nothing in gateway memory to attach" );
    int copiesBefore = 0, copiesAfter = 0;
    for ( int i = 0; i < db.GetDataSize (); ++i ) if ( db.GetDataFile ( i ) && file == db.GetDataFile ( i )->title.str () ) ++copiesBefore;
    RiJson a = Run ( "message.send", RiJson::Object ().Set ( "to", RiJson::Str ( "PLAYER" ) ).Set ( "subject", RiJson::Str ( "note to self" ) ).Set ( "attach", RiJson::Str ( file ) ) );
    const RiJson *ar = Arr ( a, "replies" );
    FAILIF ( !a.GetBool ( "ok", false ) || !Res ( a ).GetBool ( "delivered", false ) || !ar || ar->items [0].GetString ( "attachment", "" ) != file, "attach: %s", W ( a ).c_str () );
    for ( int i = 0; i < db.GetDataSize (); ++i ) if ( db.GetDataFile ( i ) && file == db.GetDataFile ( i )->title.str () ) ++copiesAfter;
    FAILIF ( copiesAfter != copiesBefore + 1 && db.FindValidPlacement ( db.GetDataFile ( 0 ) ) != -1, "the attached '%s' did not land in memory (%d -> %d copies)", file.c_str (), copiesBefore, copiesAfter );

    // a job that asks for an answer: wrong figure refused, right one paid
    Mission *job = NULL;
    int ji = GiveFinancialJob ( p, job );
    FAILIF ( ji < 0, "no financial-records job could be generated" );
    char ip [64] = ""; int acc = -1;
    sscanf ( job->completionA.c_str (), "%63s %d", ip, &acc );
    char accs [16]; snprintf ( accs, sizeof ( accs ), "%d", acc );
    BankAccount *ba = BankAccount::GetAccount ( ip, accs );
    FAILIF ( !ba, "job names no account (%s)", job->completionA.c_str () );
    std::string field = job->completionB.str (), answer;
    if ( field == "Balance" ) answer = std::to_string ( ba->balance );
    else if ( field == "Loan" ) answer = std::to_string ( ba->loan );
    else answer = job->completionC.str ();
    RiJson wrong = Run ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( ji ) ).Set ( "body", RiJson::Str ( "nothing found, sorry" ) ) );
    FAILIF ( Code ( wrong ) != "not_accepted", "a wrong %s answer: %s", field.c_str (), W ( wrong ).c_str () );
    int idx = -1;
    for ( int i = 0; i < p->missions.Size (); ++i ) if ( p->missions.GetData ( i ) == job ) idx = i;
    FAILIF ( idx < 0, "the job left the list after a wrong answer" );
    RiJson right = Run ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( idx ) ).Set ( "body", RiJson::Str ( "The figure is " + answer + "." ) ) );
    FAILIF ( !right.GetBool ( "ok", false ) || Res ( right ).GetInt ( "paid", 0 ) <= 0, "the right %s answer (%s): %s", field.c_str (), answer.c_str (), W ( right ).c_str () );

    // joining ARC by mail at act 2 scene 1
    PlotGenerator &plot = game->GetWorld ()->plotgenerator;
    RiPlotAccess::Act ( plot ) = 2;
    RiPlotAccess::Scene ( plot ) = 1;
    RiJson arc = Run ( "message.send", RiJson::Object ().Set ( "to", RiJson::Str ( "internal@ARC.net" ) ).Set ( "subject", RiJson::Str ( "Your offer" ) ).Set ( "body", RiJson::Str ( "I accept." ) ) );
    FAILIF ( !arc.GetBool ( "ok", false ) || !HasReplyFrom ( arc, "internal@ARC.net" ) || !Arr ( arc, "missions_new" ), "ARC: %s", W ( arc ).c_str () );
    FAILIF ( RiPlotAccess::Scene ( plot ) != 2 || !db.GetData ( "Revelation" ), "after joining ARC: act %d scene %d, Revelation %s",
             RiPlotAccess::Act ( plot ), RiPlotAccess::Scene ( plot ), db.GetData ( "Revelation" ) ? "in memory" : "missing" );

    RiSmokeLog ( "cmdmail: bounce, reply, attachment '%s', %s answer %s paid %d, joined ARC", file.c_str (), field.c_str (), answer.c_str (),
                 (int) Res ( right ).GetInt ( "paid", 0 ) );
    return 0;
}

const RiSmokeMode kMode = { "cmdmail", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
