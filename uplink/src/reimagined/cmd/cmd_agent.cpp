// ReImagined: game commands for the agent's own things (docs/reimagined/COMMANDS.md):
// gateway software, mail, missions, the Uplink software shop and heat. The actions share their
// game path with the text bot through agent_ops.h. Smoke mode "cmdagent".

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>

#include "vanbakel.h"

#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/computer/databank.h"
#include "world/company/mission.h"
#include "world/generator/missiongenerator.h"

#include "reimagined/bot/bot.h"
#include "reimagined/cmd/agent_ops.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/heat/heat.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;                 // running or paused in the game
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

std::string Str ( const char *s ) { return s ? s : ""; }

double Number ( const RiJson &args, const char *key, double def )
{
    const RiJson *v = args.Get ( key );
    return v && v->type == RiJson::NUMBER ? v->number : def;
}

RiJson SoftwareJson ( const RiSoftwareItem &it )
{
    RiJson j = RiJson::Object ();
    j.Set ( "index", RiJson::Num ( it.index ) ).Set ( "title", RiJson::Str ( it.title ) ).Set ( "version", RiJson::Num ( it.version ) )
     .Set ( "size", RiJson::Num ( it.size ) ).Set ( "type", RiJson::Str ( it.program ? "program" : "data" ) )
     .Set ( "software_type", RiJson::Str ( RiSoftwareTypeName ( it.softwareType ) ) )
     .Set ( "encrypted", RiJson::Num ( it.encrypted ) ).Set ( "compressed", RiJson::Num ( it.compressed ) )
     .Set ( "slot", RiJson::Num ( it.slot ) );
    return j;
}

// ---- software ----

bool Cmd_SoftwareList ( const RiJson &, RiCmdReply &reply )
{
    std::vector<RiSoftwareItem> items;
    int total = 0, used = 0;
    RiAgentSoftware ( items, &total, &used );
    RiJson list = RiJson::Array ();
    for ( size_t i = 0; i < items.size (); ++i ) list.Push ( SoftwareJson ( items [i] ) );
    reply.result.Set ( "items", list ).Set ( "memory", RiJson::Num ( total ) ).Set ( "used", RiJson::Num ( used ) );
    return true;
}
RI_REGISTER_COMMAND ( "software.list", Cmd_SoftwareList, "", RI_CMD_NEEDS_GAME,
                      "Programs and data in gateway memory: index, title, version, size, type, slot; memory and used slots" );

bool Cmd_SoftwareRun ( const RiJson &args, RiCmdReply &reply )
{
    std::string title = args.GetString ( "title", "" );
    float version = (float) Number ( args, "version", 0 );
    float ran = 0;
    int pid = -1;
    switch ( RiAgentRunSoftware ( title, version, ran, &pid ) ) {
        case RI_RUN_OK:          break;
        case RI_RUN_NOT_PROGRAM: return reply.Fail ( "not_program", "'" + title + "' is data, not a program" );
        case RI_RUN_REFUSED:     return reply.Fail ( "refused", "the task manager did not start '" + title + "' (task limit or damaged copy)" );
        case RI_RUN_NO_GAME:     return reply.Fail ( "no_game", "no task manager" );
        default:                 return reply.Fail ( "not_owned", "you do not own '" + title + "' at that version (see software.list)" );
    }
    reply.result.Set ( "title", RiJson::Str ( title ) ).Set ( "version", RiJson::Num ( ran ) ).Set ( "pid", RiJson::Num ( pid ) );
    return true;
}
RI_REGISTER_COMMAND ( "software.run", Cmd_SoftwareRun, "title:string,version:number?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Start a gateway program through the task manager (highest version unless given); click its target next" );

// ---- mail ----

RiJson MessageHead ( Message *m, int i )
{
    RiJson j = RiJson::Object ();
    Data *d = m->GetData ();
    j.Set ( "index", RiJson::Num ( i ) ).Set ( "from", RiJson::Str ( Str ( m->from ) ) ).Set ( "subject", RiJson::Str ( Str ( m->GetSubject () ) ) )
     .Set ( "date", RiJson::Str ( Str ( m->date.GetLongString () ) ) );
    if ( d ) j.Set ( "attachment", RiJson::Str ( Str ( d->title ) ) );
    return j;
}

bool Cmd_MessagesList ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    RiJson list = RiJson::Array ();
    for ( int i = 0; p && i < p->messages.Size (); ++i )
        if ( p->messages.ValidIndex ( i ) && p->messages.GetData ( i ) ) list.Push ( MessageHead ( p->messages.GetData ( i ), i ) );
    reply.result.Set ( "items", list );
    return true;
}
RI_REGISTER_COMMAND ( "messages.list", Cmd_MessagesList, "", RI_CMD_NEEDS_GAME, "The agent's mail: index, from, subject, date, attachment title if any" );

bool Cmd_MessageRead ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    int i = args.GetInt ( "index", -1 );
    if ( !p || !p->messages.ValidIndex ( i ) || !p->messages.GetData ( i ) ) return reply.Fail ( "no_message", "no mail at that index (see messages.list)" );
    Message *m = p->messages.GetData ( i );
    reply.result = MessageHead ( m, i );
    reply.result.Set ( "to", RiJson::Str ( Str ( m->to ) ) ).Set ( "body", RiJson::Str ( Str ( m->GetBody () ) ) );
    RiJson links = RiJson::Array ();
    for ( int k = 0; k < m->links.Size (); ++k ) if ( m->links.ValidIndex ( k ) && m->links.GetData ( k ) ) links.Push ( RiJson::Str ( m->links.GetData ( k ) ) );
    reply.result.Set ( "links", links );
    RiJson codes = RiJson::Array ();          // access codes the mail carries, keyed by computer ip (as the classic mail view lists them)
    DArray<char *> *cv = m->codes.ConvertToDArray ();
    DArray<char *> *ci = m->codes.ConvertIndexToDArray ();
    for ( int k = 0; cv && ci && k < cv->Size (); ++k ) {
        if ( !cv->ValidIndex ( k ) || !ci->ValidIndex ( k ) || !cv->GetData ( k ) || !ci->GetData ( k ) ) continue;
        RiJson c = RiJson::Object ();
        c.Set ( "ip", RiJson::Str ( ci->GetData ( k ) ) ).Set ( "code", RiJson::Str ( cv->GetData ( k ) ) );
        codes.Push ( c );
    }
    delete cv;
    delete ci;
    reply.result.Set ( "codes", codes );
    return true;
}
RI_REGISTER_COMMAND ( "message.read", Cmd_MessageRead, "index:int", RI_CMD_NEEDS_GAME, "One mail in full: from, to, subject, date, body, attachment, links, codes [{ip, code}]" );

// ---- missions ----

// Mission::GetDetails / GetFullDetails assert when the text is unset, and some missions (story,
// features) never set it. Read the fields without the assert.
struct MissionText : public Mission
{
    static std::string Details ( Mission *m )     { return Str ( m->*( &MissionText::details ) ); }
    static std::string FullDetails ( Mission *m ) { return Str ( m->*( &MissionText::fulldetails ) ); }
};

bool Cmd_MissionsList ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    RiJson list = RiJson::Array ();
    for ( int i = 0; p && i < p->missions.Size (); ++i ) {
        Mission *m = p->missions.ValidIndex ( i ) ? p->missions.GetData ( i ) : NULL;
        if ( !m ) continue;
        RiJson j = RiJson::Object ();
        j.Set ( "index", RiJson::Num ( i ) ).Set ( "employer", RiJson::Str ( Str ( m->employer ) ) ).Set ( "contact", RiJson::Str ( Str ( m->contact ) ) )
         .Set ( "pay", RiJson::Num ( m->payment ) ).Set ( "description", RiJson::Str ( Str ( m->description ) ) )
         .Set ( "details", RiJson::Str ( MissionText::Details ( m ) ) ).Set ( "full_details", RiJson::Str ( MissionText::FullDetails ( m ) ) );
        if ( m->GetDueDate () ) j.Set ( "due", RiJson::Str ( Str ( m->GetDueDate ()->GetLongString () ) ) );
        list.Push ( j );
    }
    reply.result.Set ( "items", list );
    return true;
}
RI_REGISTER_COMMAND ( "missions.list", Cmd_MissionsList, "", RI_CMD_NEEDS_GAME, "Accepted missions: index, employer, contact, pay, description, details, full_details, due" );

bool Cmd_MissionComplete ( const RiJson &args, RiCmdReply &reply )
{
    int index = args.GetInt ( "index", -1 );
    std::string attach = args.GetString ( "attach", "" ), employer;
    int file = args.GetInt ( "file", -1 ), paid = 0;
    switch ( RiMissionReply ( index, attach, paid, employer, args.GetString ( "body", "" ), file ) ) {
        case RI_REPLY_OK:           break;
        case RI_REPLY_NO_MISSION:   return reply.Fail ( "no_mission", "no mission at that index (see missions.list)" );
        case RI_REPLY_NOT_OWNED:    return reply.Fail ( "not_owned", file >= 0 ? "no gateway file " + std::to_string ( file ) + ( attach.empty () ? "" : " titled '" + attach + "'" ) + " to attach (see software.list)"
                                                                       : "no file '" + attach + "' in gateway memory to attach" );
        case RI_REPLY_NO_CONTACT:   return reply.Fail ( "no_contact", "the mission's contact does not exist" );
        case RI_REPLY_NOT_ACCEPTED: return reply.Fail ( "not_accepted", "the employer did not accept it; their reply is in the mail" );
        default:                    return reply.Fail ( "no_game", "no agent" );
    }
    reply.result.Set ( "completed", RiJson::Bool ( true ) ).Set ( "employer", RiJson::Str ( employer ) ).Set ( "paid", RiJson::Num ( paid ) );
    return true;
}
RI_REGISTER_COMMAND ( "mission.complete", Cmd_MissionComplete, "index:int,attach:string?,file:int?,body:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Mail the employer that the mission is done (attach = a gateway file title, file = its software.list index, body = your answer), as Send Mail does; they check and pay" );

// ---- send mail ----

bool Cmd_MailSend ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    std::string to = args.GetString ( "to", "" ), subject = args.GetString ( "subject", "" ), body = args.GetString ( "body", "" );
    std::string attach = args.GetString ( "attach", "" );
    int re = args.GetInt ( "reply", -1 );
    if ( args.Has ( "reply" ) ) {               // answer a mail in the inbox: to its sender, "Re: " its subject
        if ( !p || !p->messages.ValidIndex ( re ) || !p->messages.GetData ( re ) ) return reply.Fail ( "no_message", "no mail at that index (see messages.list)" );
        Message *m = p->messages.GetData ( re );
        if ( to.empty () ) to = Str ( m->from );
        if ( !args.Has ( "subject" ) ) {
            subject = Str ( m->GetSubject () );
            if ( subject.compare ( 0, 4, "Re: " ) != 0 ) subject = "Re: " + subject;
        }
    }
    RiMailOutcome out;
    switch ( RiMailSend ( to, subject, body, attach, out ) ) {
        case RI_MAIL_OK:        break;
        case RI_MAIL_NO_TO:     return reply.Fail ( "no_recipient", "give 'to' (or 'reply' = an inbox index)" );
        case RI_MAIL_NOT_OWNED: return reply.Fail ( "not_owned", "no file '" + attach + "' in gateway memory to attach" );
        default:                return reply.Fail ( "no_game", "no agent" );
    }
    RiJson replies = RiJson::Array (), done = RiJson::Array (), arrived = RiJson::Array ();
    for ( size_t i = 0; i < out.replies.size (); ++i )
        if ( p->messages.ValidIndex ( out.replies [i] ) ) replies.Push ( MessageHead ( p->messages.GetData ( out.replies [i] ), out.replies [i] ) );
    for ( size_t i = 0; i < out.missionsDone.size (); ++i ) done.Push ( RiJson::Num ( out.missionsDone [i] ) );
    for ( size_t i = 0; i < out.missionsNew.size (); ++i ) arrived.Push ( RiJson::Num ( out.missionsNew [i] ) );
    reply.result.Set ( "sent", RiJson::Bool ( true ) ).Set ( "to", RiJson::Str ( to.substr ( 0, SIZE_PERSON_NAME - 1 ) ) )
                .Set ( "delivered", RiJson::Bool ( out.delivered ) ).Set ( "paid", RiJson::Num ( out.paid ) )
                .Set ( "replies", replies ).Set ( "missions_done", done ).Set ( "missions_new", arrived );
    if ( args.Has ( "reply" ) ) reply.result.Set ( "reply_to", RiJson::Num ( re ) );
    return true;
}
RI_REGISTER_COMMAND ( "message.send", Cmd_MailSend, "to:string?,subject:string?,body:string?,attach:string?,reply:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Send a mail as the Send Mail screen does (attach = a gateway file; reply = inbox index to answer). "
                      "The recipient reads it at once: replies (new inbox mail), missions_done/new, paid, delivered" );

// ---- shop ----

bool Cmd_ShopList ( const RiJson &, RiCmdReply &reply )
{
    std::vector<RiShopItem> items;
    RiShopItems ( items );
    RiJson list = RiJson::Array ();
    for ( size_t i = 0; i < items.size (); ++i ) {
        RiJson versions = RiJson::Array ();
        for ( size_t v = 0; v < items [i].versions.size (); ++v )
            versions.Push ( RiJson::Object ().Set ( "version", RiJson::Num ( items [i].versions [v].version ) )
                                             .Set ( "cost", RiJson::Num ( items [i].versions [v].cost ) )
                                             .Set ( "size", RiJson::Num ( items [i].versions [v].size ) ) );
        list.Push ( RiJson::Object ().Set ( "title", RiJson::Str ( items [i].title ) )
                                     .Set ( "software_type", RiJson::Str ( RiSoftwareTypeName ( items [i].softwareType ) ) )
                                     .Set ( "type_id", RiJson::Num ( items [i].softwareType ) )
                                     .Set ( "owned", RiJson::Bool ( items [i].owned ) ).Set ( "versions", versions ) );
    }
    reply.result.Set ( "items", list );
    return true;
}
RI_REGISTER_COMMAND ( "shop.list", Cmd_ShopList, "", RI_CMD_NEEDS_GAME, "Uplink software for sale: title, software_type, type_id, owned, versions {version, cost, size}" );

bool Cmd_ShopBuy ( const RiJson &args, RiCmdReply &reply )
{
    std::string title = args.GetString ( "title", "" ), why;
    int version = (int) Number ( args, "version", 0 ), cost = 0;
    switch ( RiShopBuy ( title, version, cost, why ) ) {
        case RI_BUY_OK:            break;
        case RI_BUY_NO_MONEY:      return reply.Fail ( "no_money", why );
        case RI_BUY_NO_MEMORY:     return reply.Fail ( "no_memory", why );
        case RI_BUY_NEEDS_UPGRADE: return reply.Fail ( "needs_upgrade", why );
        case RI_BUY_NO_GAME:       return reply.Fail ( "no_game", why );
        default:                   return reply.Fail ( "not_for_sale", why );
    }
    Player *p = ThePlayer ();
    reply.result.Set ( "title", RiJson::Str ( title ) ).Set ( "version", RiJson::Num ( version ) ).Set ( "cost", RiJson::Num ( cost ) )
                .Set ( "balance", RiJson::Num ( p ? p->GetBalance () : 0 ) );
    return true;
}
RI_REGISTER_COMMAND ( "shop.buy", Cmd_ShopBuy, "title:string,version:number?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Buy software as the shop's Purchase button does (first version unless given)" );

// ---- heat ----

bool Cmd_AgentHeat ( const RiJson &args, RiCmdReply &reply )
{
    int n = args.GetInt ( "top", 20 );
    if ( n < 0 ) n = 0;
    std::vector<RiHeatEntry> top;
    RiHeatTop ( n, top );
    RiJson list = RiJson::Array ();
    for ( size_t i = 0; i < top.size (); ++i ) list.Push ( RiJson::Object ().Set ( "key", RiJson::Str ( top [i].key ) ).Set ( "heat", RiJson::Num ( top [i].heat ) ) );
    reply.result.Set ( "total", RiJson::Num ( RiHeatTotal () ) ).Set ( "top", list );
    return true;
}
RI_REGISTER_COMMAND ( "agent.heat", Cmd_AgentHeat, "top:int?", RI_CMD_NEEDS_GAME, "Notoriety: total and the hottest keys (default 20)" );

// ---- smoke mode "cmdagent" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

const char *PROOF = "ri-cmdagent-proof";
const char *MAILBODY = "Smoke test: a mail for message.read";

std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ).substr ( 0, 700 ); }

bool OwnsAt ( const std::string &title, int version )
{
    RiJson r = RiCmdRun ( "software.list", RiJson::Object () );
    const RiJson *res = r.Get ( "result" );
    const RiJson *items = res ? res->Get ( "items" ) : NULL;
    for ( size_t i = 0; items && i < items->items.size (); ++i )
        if ( items->items [i].GetString ( "title", "" ) == title && items->items [i].GetInt ( "version", -1 ) == version ) return true;
    return false;
}

std::string s_title;
int s_version = 0, s_cost = 0, s_pay = 0;
long long s_cursor = 0;

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    if ( stage == 0 ) {
        RiJson sw = RiCmdRun ( "software.list", RiJson::Object () );
        FAILIF ( !sw.GetBool ( "ok", false ) || sw.Get ( "result" )->GetInt ( "memory", 0 ) <= 0, "software.list: %s", W ( sw ).c_str () );

        // the cheapest plain program not yet owned
        RiJson shop = RiCmdRun ( "shop.list", RiJson::Object () );
        FAILIF ( !shop.GetBool ( "ok", false ), "shop.list: %s", W ( shop ).c_str () );
        const RiJson *items = shop.Get ( "result" )->Get ( "items" );
        FAILIF ( !items || items->items.empty (), "shop.list is empty: %s", W ( shop ).c_str () );
        int best = -1, bestCost = 0;
        for ( size_t i = 0; i < items->items.size (); ++i ) {
            const RiJson &it = items->items [i];
            std::string type = it.GetString ( "software_type", "" );
            const RiJson *vs = it.Get ( "versions" );
            if ( it.GetBool ( "owned", true ) || type == "hudupgrade" || type == "bypasser" || type == "lantool" || !vs || vs->items.empty () ) continue;
            int c = vs->items [0].GetInt ( "cost", 0 );
            if ( c > 0 && ( best < 0 || c < bestCost ) ) { best = (int) i; bestCost = c; }
        }
        FAILIF ( best < 0, "nothing plain and unowned for sale: %s", W ( shop ).c_str () );
        s_title = items->items [best].GetString ( "title", "" );
        s_version = items->items [best].Get ( "versions" )->items [0].GetInt ( "version", 0 );
        RiJson buyArgs = RiJson::Object ().Set ( "title", RiJson::Str ( s_title ) );

        // no money: empty the account, try, then fund it well
        char why [] = "Smoke test: cmdagent";
        p->ChangeBalance ( -p->GetBalance (), why );
        RiJson poor = RiCmdRun ( "shop.buy", buyArgs );
        FAILIF ( Code ( poor ) != "no_money", "shop.buy with 0c: %s", W ( poor ).c_str () );
        p->ChangeBalance ( 100000, why );

        // bad input comes back as codes
        RiJson r;
        r = RiCmdRun ( "shop.buy", RiJson::Object ().Set ( "title", RiJson::Str ( "No_Such_Program" ) ) );
        FAILIF ( Code ( r ) != "not_for_sale", "shop.buy unknown title: %s", W ( r ).c_str () );
        r = RiCmdRun ( "shop.buy", RiJson::Object ().Set ( "title", RiJson::Str ( s_title ) ).Set ( "version", RiJson::Num ( 999 ) ) );
        FAILIF ( Code ( r ) != "not_for_sale", "shop.buy unknown version: %s", W ( r ).c_str () );
        r = RiCmdRun ( "shop.buy", RiJson::Object () );
        FAILIF ( Code ( r ) != "bad_args", "shop.buy without title: %s", W ( r ).c_str () );
        r = RiCmdRun ( "software.run", RiJson::Object ().Set ( "title", RiJson::Str ( "No_Such_Program" ) ) );
        FAILIF ( Code ( r ) != "not_owned", "software.run unknown: %s", W ( r ).c_str () );
        r = RiCmdRun ( "message.read", RiJson::Object ().Set ( "index", RiJson::Num ( 9999 ) ) );
        FAILIF ( Code ( r ) != "no_message", "message.read 9999: %s", W ( r ).c_str () );
        r = RiCmdRun ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( 9999 ) ) );
        FAILIF ( Code ( r ) != "no_mission", "mission.complete 9999: %s", W ( r ).c_str () );

        // read the event stream up to here; the purchase must show up after this cursor
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;

        RiJson bought = RiCmdRun ( "shop.buy", buyArgs );
        FAILIF ( !bought.GetBool ( "ok", false ), "shop.buy %s: %s", s_title.c_str (), W ( bought ).c_str () );
        s_cost = bought.Get ( "result" )->GetInt ( "cost", 0 );
        FAILIF ( s_cost <= 0 || bought.Get ( "result" )->GetInt ( "balance", -1 ) != p->GetBalance (), "shop.buy result: %s", W ( bought ).c_str () );
        FAILIF ( !OwnsAt ( s_title, s_version ), "%s v%d not in software.list after shop.buy", s_title.c_str (), s_version );
        // the watcher reports the net change since the last read, so read right after the purchase
        RiJson ev = RiEventsSince ( s_cursor );
        bool price = false, txn = false;
        for ( size_t i = 0; ev.Get ( "events" ) && i < ev.Get ( "events" )->items.size (); ++i ) {
            const RiJson &e = ev.Get ( "events" )->items [i];
            if ( e.GetString ( "type", "" ) == "agent.balance" && e.Get ( "data" ) && e.Get ( "data" )->GetInt ( "change", 0 ) == -s_cost ) price = true;
            if ( e.GetString ( "type", "" ) == "agent.transaction" && e.Get ( "data" ) && e.Get ( "data" )->GetInt ( "amount", 0 ) == -s_cost
                 && e.Get ( "data" )->GetInt ( "balance", -1 ) == p->GetBalance () && !e.Get ( "data" )->GetString ( "description", "" ).empty () ) txn = true;
        }
        FAILIF ( !price, "no agent.balance -%d for the purchase: %s", s_cost, W ( ev ).c_str () );
        FAILIF ( !txn, "no agent.transaction -%d with balance and description: %s", s_cost, W ( ev ).c_str () );
        std::string viaBot = RiBotExecute ( "shop" );
        FAILIF ( viaBot.find ( s_title + "|" ) == std::string::npos || viaBot.find ( "|owned" ) == std::string::npos, "bot shop: %s", viaBot.substr ( 0, 600 ).c_str () );

        // run it; the task manager has a new task (left running, as a player would)
        int tasks = SvbNumTasks ();
        r = RiCmdRun ( "software.run", RiJson::Object ().Set ( "title", RiJson::Str ( s_title ) ) );
        FAILIF ( !r.GetBool ( "ok", false ) || SvbNumTasks () != tasks + 1, "software.run %s (tasks %d -> %d): %s", s_title.c_str (), tasks, SvbNumTasks (), W ( r ).c_str () );

        // a mail we know, read back in full
        Message *mail = new Message ();
        char to [] = "PLAYER", from [] = "internal@Uplink.net", subject [] = "Smoke test: cmdagent", body [64];
        snprintf ( body, sizeof ( body ), "%s", MAILBODY );
        mail->SetTo ( to ); mail->SetFrom ( from ); mail->SetSubject ( subject ); mail->SetBody ( body );
        char code [] = "smoke-code";
        mail->GiveLink ( IP_INTERNIC );
        mail->GiveCode ( IP_INTERNIC, code );
        mail->Send ();
        RiJson ml = RiCmdRun ( "messages.list", RiJson::Object () );
        const RiJson *mitems = ml.GetBool ( "ok", false ) ? ml.Get ( "result" )->Get ( "items" ) : NULL;
        FAILIF ( !mitems || mitems->items.empty (), "messages.list: %s", W ( ml ).c_str () );
        int last = mitems->items.back ().GetInt ( "index", -1 );
        RiJson rd = RiCmdRun ( "message.read", RiJson::Object ().Set ( "index", RiJson::Num ( last ) ) );
        FAILIF ( !rd.GetBool ( "ok", false ) || rd.Get ( "result" )->GetString ( "body", "" ).find ( MAILBODY ) == std::string::npos
                 || rd.Get ( "result" )->GetString ( "subject", "" ) != subject, "message.read %d: %s", last, W ( rd ).c_str () );
        const RiJson *rl = rd.Get ( "result" )->Get ( "links" ), *rc = rd.Get ( "result" )->Get ( "codes" );
        FAILIF ( !rl || rl->items.size () != 1 || rl->items [0].string != IP_INTERNIC, "message.read links: %s", W ( rd ).c_str () );
        FAILIF ( !rc || rc->items.size () != 1 || rc->items [0].GetString ( "ip", "" ) != IP_INTERNIC
                 || rc->items [0].GetString ( "code", "" ) != code, "message.read codes: %s", W ( rd ).c_str () );

        // a mission we know: deliver a file to internal@Uplink.net
        Mission *m = new Mission ();
        char employer [] = "Uplink", contact [] = "internal@Uplink.net", ip [] = "127.0.0.1", file [64], desc [] = "Smoke test: deliver the cmdagent proof file";
        snprintf ( file, sizeof ( file ), "%s", PROOF );
        m->SetTYPE ( MISSION_STEALFILE );
        m->SetCompletion ( ip, file, NULL, NULL, NULL );
        m->SetEmployer ( employer ); m->SetContact ( contact ); m->SetDescription ( desc );
        m->SetPayment ( 1200, 1200 );
        char details [] = "Send us the file named in the description.", full [] = "Attach ri-cmdagent-proof and mail internal@Uplink.net.";
        m->SetDetails ( details ); m->SetFullDetails ( full );      // Mission::GetDetails asserts when they are unset
        p->GiveMission ( m );
        m = NULL;                                       // the player owns it now; look it up by index below
        RiJson mi = RiCmdRun ( "missions.list", RiJson::Object () );
        const RiJson *mis = mi.GetBool ( "ok", false ) ? mi.Get ( "result" )->Get ( "items" ) : NULL;
        int mindex = -1;
        for ( size_t i = 0; mis && i < mis->items.size (); ++i )
            if ( mis->items [i].GetString ( "description", "" ) == desc && mis->items [i].GetInt ( "pay", 0 ) == 1200 ) mindex = mis->items [i].GetInt ( "index", -1 );
        FAILIF ( mindex < 0, "missions.list lacks the smoke mission: %s", W ( mi ).c_str () );
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;       // mission.added is read; what follows is the completion
        r = RiCmdRun ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( mindex ) ) );
        FAILIF ( Code ( r ) != "not_accepted", "mission.complete without the file: %s", W ( r ).c_str () );
        r = RiCmdRun ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( mindex ) ).Set ( "attach", RiJson::Str ( PROOF ) ) );
        FAILIF ( Code ( r ) != "not_owned", "mission.complete attaching a file we lack: %s", W ( r ).c_str () );
        // an encrypted copy first, then the decrypted one under the same title (R41): "file" picks the copy
        Data *locked = new Data ();
        locked->SetTitle ( file );
        locked->SetDetails ( DATATYPE_DATA, 1, 2, 0 );
        FAILIF ( !p->gateway.databank.PutData ( locked ), "no gateway room for the encrypted proof file" );
        Data *proof = new Data ();
        proof->SetTitle ( file );
        proof->SetDetails ( DATATYPE_DATA, 1, 0, 0 );
        FAILIF ( !p->gateway.databank.PutData ( proof ), "no gateway room for the proof file" );
        int lockedAt = -1, proofAt = -1;
        RiJson copies = RiCmdRun ( "software.list", RiJson::Object () );
        const RiJson *swi = copies.GetBool ( "ok", false ) ? copies.Get ( "result" )->Get ( "items" ) : NULL;
        for ( size_t i = 0; swi && i < swi->items.size (); ++i ) {
            if ( swi->items [i].GetString ( "title", "" ) != PROOF ) continue;
            ( swi->items [i].GetInt ( "encrypted", 0 ) > 0 ? lockedAt : proofAt ) = swi->items [i].GetInt ( "index", -1 );
        }
        FAILIF ( lockedAt < 0 || proofAt < 0 || lockedAt > proofAt, "software.list: both proof copies, encrypted first: %s", W ( copies ).c_str () );
        r = RiCmdRun ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( mindex ) ).Set ( "attach", RiJson::Str ( "nope" ) ).Set ( "file", RiJson::Num ( proofAt ) ) );
        FAILIF ( Code ( r ) != "not_owned", "mission.complete file %d titled 'nope': %s", proofAt, W ( r ).c_str () );
        r = RiCmdRun ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( mindex ) ).Set ( "file", RiJson::Num ( 9999 ) ) );
        FAILIF ( Code ( r ) != "not_owned", "mission.complete file 9999: %s", W ( r ).c_str () );
        r = RiCmdRun ( "mission.complete", RiJson::Object ().Set ( "index", RiJson::Num ( mindex ) ).Set ( "attach", RiJson::Str ( PROOF ) ).Set ( "file", RiJson::Num ( proofAt ) ) );
        FAILIF ( !r.GetBool ( "ok", false ) || r.Get ( "result" )->GetInt ( "paid", 0 ) != 1200, "mission.complete: %s", W ( r ).c_str () );
        s_pay = 1200;
        return 300;
    }
    if ( stage == 1 ) {
        RiJson ev = RiEventsSince ( s_cursor );
        const RiJson *events = ev.Get ( "events" );
        bool pay = false, removed = false;
        int replies = 0;        // the employer answers both mails: "not completed", then "completed"
        for ( size_t i = 0; events && i < events->items.size (); ++i ) {
            const RiJson &e = events->items [i];
            const RiJson *d = e.Get ( "data" );
            std::string type = e.GetString ( "type", "" );
            if ( type == "agent.balance" && d && d->GetInt ( "change", 0 ) == s_pay ) pay = true;
            if ( type == "mission.removed" ) removed = true;
            if ( type == "message.received" && d && d->GetString ( "from", "" ) == "internal@Uplink.net" ) ++replies;
        }
        FAILIF ( !pay || !removed || replies != 2, "mission events (pay %d removed %d replies %d): %s", pay, removed, replies, W ( ev ).c_str () );
        RiJson heat = RiCmdRun ( "agent.heat", RiJson::Object ().Set ( "top", RiJson::Num ( 5 ) ) );
        FAILIF ( !heat.GetBool ( "ok", false ) || heat.Get ( "result" )->GetInt ( "total", -1 ) != RiHeatTotal (), "agent.heat: %s", W ( heat ).c_str () );
        RiSmokeLog ( "cmdagent: bought %s v%d for %dc, mission paid %dc", s_title.c_str (), s_version, s_cost, s_pay );
        return 0;
    }
    return 0;
}

bool Smoke_AfterLoad ( std::string &error )
{
    if ( !OwnsAt ( s_title, s_version ) ) { error = "purchase lost on load: " + s_title; return false; }
    if ( !OwnsAt ( PROOF, 1 ) ) { error = "proof file lost on load"; return false; }
    return true;
}

const RiSmokeMode kMode = { "cmdagent", Smoke_Stage, Smoke_AfterLoad, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
