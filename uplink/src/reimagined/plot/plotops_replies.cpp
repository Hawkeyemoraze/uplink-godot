// ReImagined (phase 6, story beats in data): the replies when the player mails ARC or Arunmor
// (PlotGenerator::PlayerContactsARC / PlayerContactsARUNMOR), read from the "replies" list in
// data/plot/*.json, and the ops and mail conditions they use. Each mirrors the C++ it replaced in
// world/generator/plotgenerator.cpp check for check, in the same order. See plotreplies.h,
// plotops.h and docs/reimagined/PLOTDATA.md.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/generator/plotgenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/plot/plotops.h"
#include "reimagined/plot/plotaccess.h"
#include "reimagined/plot/plotreplies.h"

#include "mmgr.h"

// ---- PlotGenerator friend -------------------------------------------------------

bool RiPlotAccess::IsMissionComplete ( PlotGenerator &p, int id )
{
    switch ( id ) {
        case SPECIALMISSION_TRACER:             return p.IsMissionComplete_Tracer ();
        case SPECIALMISSION_TAKEMETOYOURLEADER: return p.IsMissionComplete_TakeMeToYourLeader ();
        case SPECIALMISSION_ARCINFILTRATION:    return p.IsMissionComplete_ARCInfiltration ();
        case SPECIALMISSION_MAIDENFLIGHT:       return p.IsMissionComplete_MaidenFlight ();
        case SPECIALMISSION_DARWIN:             return p.IsMissionComplete_Darwin ();
        case SPECIALMISSION_SAVEITFORTHEJURY:   return p.IsMissionComplete_SaveItForTheJury ();
        case SPECIALMISSION_SHINYHAMMER:        return p.IsMissionComplete_ShinyHammer ();
        default:                                return false;
    }
}

namespace {

// ---- the reply being run ---------------------------------------------------------

Message *g_msg = NULL;        // the player's mail (the C++ "msg" parameter)
bool     g_handled = false;   // the C++ return value; "reply" sets it

std::vector<std::string> g_report;

struct Reply
{
    std::string source;
    RiJson      ops;
};

bool g_loaded = false;
std::map<std::string, Reply> g_replies;     // key "ARC" / "ARUNMOR"

void ReplyFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    (void) layer;
    const RiJson *plot = root.Get ( "plot" );
    const RiJson *list = plot ? plot->Get ( "replies" ) : NULL;
    if ( !list ) return;                                    // a scenes-only file
    if ( !list->IsArray () ) { printf ( "DATA : %s: \"replies\" must be a list\n", source.c_str () ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &r = list->items [i];
        std::string to = r.GetString ( "to", "" );
        if ( to != "ARC" && to != "ARUNMOR" ) {
            printf ( "DATA : %s:%d: a plot reply needs \"to\": \"ARC\" or \"ARUNMOR\"\n", source.c_str (), r.line );
            continue;
        }
        if ( r.GetBool ( "remove", false ) ) { g_replies.erase ( to ); continue; }
        const RiJson *ops = r.Get ( "do" );
        if ( !ops || !ops->IsArray () ) { printf ( "DATA : %s:%d: reply to %s has no \"do\" list\n", source.c_str (), r.line, to.c_str () ); continue; }
        Reply rp;
        rp.source = source + " reply to " + to;
        rp.ops = *ops;
        g_replies [to] = rp;
    }
}

void Load ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    g_replies.clear ();
    RiForEachDataFile ( "data/plot/", ReplyFile, NULL );
}

bool FromCode ()
{
    const char *e = getenv ( "RI_PLOT_FROM_CODE" );
    return e && *e && strcmp ( e, "0" ) != 0;
}

void Note ( const char *to, const char *how )
{
    g_report.push_back ( std::string ( "plotreply[" ) + to + "]=" + how );
}

Message *Msg ( RiPlotCtx &ctx )
{
    if ( !g_msg ) RiPlotWarn ( ctx, "a mail op outside a reply (no player mail)" );
    return g_msg;
}

void RunBranch ( const RiJson &a, bool yes, RiPlotCtx &ctx )
{
    const RiJson *branch = a.Get ( yes ? "then" : "else" );
    if ( branch ) RiPlotRunOps ( *branch, ctx );
}

// ---- mail conditions ---------------------------------------------------------------

// { "mail_attached": { "type": DATATYPE_*, "title": text } }
//     attached && attached->TYPE == type && strcmp ( attached->title, title ) == 0
// { "mail_attached_version_above": plot variable }   attached->version > variable (floats)
// { "mail_body_has_special_mission": SPECIALMISSION_* }
//     strstr ( msg->GetBody (), SpecialMissionDescription ( id ) )
// "all" / "any" / { "not": cond } combine them (left to right, stopping early, like && and ||);
// anything else is a plot condition (RiPlotCond).
bool MailCond ( const RiJson &c, RiPlotCtx &ctx )
{
    if ( c.IsObject () ) {
        if ( const RiJson *all = c.Get ( "all" ) ) {
            for ( size_t i = 0; i < all->items.size (); ++i ) if ( !MailCond ( all->items [i], ctx ) ) return false;
            return true;
        }
        if ( const RiJson *any = c.Get ( "any" ) ) {
            for ( size_t i = 0; i < any->items.size (); ++i ) if ( MailCond ( any->items [i], ctx ) ) return true;
            return false;
        }
        if ( !c.Has ( "var" ) ) {
            if ( const RiJson *n = c.Get ( "not" ) ) return !MailCond ( *n, ctx );
        }
        if ( const RiJson *at = c.Get ( "mail_attached" ) ) {
            Message *msg = Msg ( ctx );
            Data *attached = msg ? msg->GetData () : NULL;
            std::string title = RiPlotText ( at->Get ( "title" ), ctx );
            return attached && attached->TYPE == RiPlotConst ( at->Get ( "type" ), DATATYPE_DATA, ctx ) &&
                   strcmp ( attached->title, title.c_str () ) == 0;
        }
        if ( const RiJson *va = c.Get ( "mail_attached_version_above" ) ) {
            Message *msg = Msg ( ctx );
            Data *attached = msg ? msg->GetData () : NULL;
            if ( !attached ) { RiPlotWarn ( ctx, "line %d: mail_attached_version_above with no attachment", c.line ); return false; }
            double n = 0; std::string t;
            if ( !va->IsString () || !RiPlotGetVar ( va->string, ctx, &n, &t ) ) return false;
            return attached->version > (float) n;
        }
        if ( const RiJson *sm = c.Get ( "mail_body_has_special_mission" ) ) {
            Message *msg = Msg ( ctx );
            if ( !msg ) return false;
            int id = RiPlotConst ( sm, -1, ctx );
            return strstr ( msg->GetBody (), PlotGenerator::SpecialMissionDescription ( id ) ) != NULL;
        }
    }
    return RiPlotCond ( c, ctx );
}

// ---- ops -----------------------------------------------------------------------------

// { "reply": true | false }  "return true / false;" from PlayerContactsARC / ARUNMOR: ends the reply.
void OpReply ( const RiJson &a, RiPlotCtx &ctx )
{
    g_handled = a.IsBool () ? a.boolean : RiPlotCond ( a, ctx );
    ctx.abort = true;
}

// { "when_mail": { "cond": mail condition, "then": [...], "else": [...] } }
void OpWhenMail ( const RiJson &a, RiPlotCtx &ctx )
{
    bool yes = a.Get ( "cond" ) ? MailCond ( *a.Get ( "cond" ), ctx ) : false;
    RunBranch ( a, yes, ctx );
}

// { "set_from_mail_attachment_version": plot variable }  version_faith = attached->version;
void OpSetFromAttachmentVersion ( const RiJson &a, RiPlotCtx &ctx )
{
    Message *msg = Msg ( ctx );
    Data *attached = msg ? msg->GetData () : NULL;
    if ( !attached || !a.IsString () ) { RiPlotWarn ( ctx, "line %d: set_from_mail_attachment_version needs a variable name and an attachment", a.line ); return; }
    RiPlotSetVar ( a.string, RiJson::Num ( attached->version ), ctx );
}

// { "pay_player": { "amount": n | "PAYMENT_SPECIALMISSION_BACKFIRE", "reason": text } }
// player->ChangeBalance ( amount, reason )
void OpPayPlayer ( const RiJson &a, RiPlotCtx &ctx )
{
    const RiJson *am = a.Get ( "amount" );
    int amount = 0;
    if ( am && am->IsNumber () ) amount = (int) am->number;
    else if ( am && am->IsString () && am->string == "PAYMENT_SPECIALMISSION_BACKFIRE" ) amount = PAYMENT_SPECIALMISSION_BACKFIRE;
    else { RiPlotWarn ( ctx, "line %d: pay_player needs an amount", a.line ); return; }
    std::string reason = RiPlotText ( a.Get ( "reason" ), ctx );
    if ( ctx.abort ) return;
    game->GetWorld ()->GetPlayer ()->ChangeBalance ( amount, (char *) reason.c_str () );
}

// { "player_rating": { "uplink": n, "neuromancer": n } }
// rating.ChangeUplinkScore ( uplink ) then rating.ChangeNeuromancerScore ( neuromancer ), each when given.
void OpPlayerRating ( const RiJson &a, RiPlotCtx &ctx )
{
    (void) ctx;
    Player *pl = game->GetWorld ()->GetPlayer ();
    if ( a.Has ( "uplink" ) ) pl->rating.ChangeUplinkScore ( a.GetInt ( "uplink", 0 ) );
    if ( a.Has ( "neuromancer" ) ) pl->rating.ChangeNeuromancerScore ( a.GetInt ( "neuromancer", 0 ) );
}

// { "mark_special_mission_completed": SPECIALMISSION_* }  specialmissionscompleted |= ( 1 << id );
void OpMarkSpecialMissionCompleted ( const RiJson &a, RiPlotCtx &ctx )
{
    int id = RiPlotConst ( &a, -1, ctx );
    if ( id < 0 ) return;
    ctx.plot->specialmissionscompleted |= ( 1 << id );
}

// { "plot_act_scene": { "act": n, "scene": n } }  act = n; scene = n; (without running a scene)
void OpPlotActScene ( const RiJson &a, RiPlotCtx &ctx )
{
    RiPlotAccess::Act ( *ctx.plot ) = a.GetInt ( "act", RiPlotAccess::Act ( *ctx.plot ) );
    RiPlotAccess::Scene ( *ctx.plot ) = a.GetInt ( "scene", RiPlotAccess::Scene ( *ctx.plot ) );
}

// { "is_mission_complete": SPECIALMISSION_* }  PlotGenerator::IsMissionComplete_* (which runs the check from
// data/plot/complete.json when it is there, plotops_complete.cpp); result unused
void OpIsMissionComplete ( const RiJson &a, RiPlotCtx &ctx )
{
    RiPlotAccess::IsMissionComplete ( *ctx.plot, RiPlotConst ( &a, -1, ctx ) );
}

}   // namespace

RI_PLOT_OP ( "reply", OpReply );
RI_PLOT_OP ( "when_mail", OpWhenMail );
RI_PLOT_OP ( "set_from_mail_attachment_version", OpSetFromAttachmentVersion );
RI_PLOT_OP ( "pay_player", OpPayPlayer );
RI_PLOT_OP ( "player_rating", OpPlayerRating );
RI_PLOT_OP ( "mark_special_mission_completed", OpMarkSpecialMissionCompleted );
RI_PLOT_OP ( "plot_act_scene", OpPlotActScene );
RI_PLOT_OP ( "is_mission_complete", OpIsMissionComplete );

// ---- entry points --------------------------------------------------------------

int RiPlotPlayerContacts ( const char *to, Message *msg )
{
    if ( !FromCode () ) {
        Load ();
        std::map<std::string, Reply>::iterator it = g_replies.find ( to );
        if ( it != g_replies.end () ) {
            Note ( to, "data" );
            RiPlotCtx ctx;
            ctx.plot = &game->GetWorld ()->plotgenerator;
            ctx.where = it->second.source;
            ctx.abort = false;
            Message *savedMsg = g_msg;
            bool savedHandled = g_handled;
            g_msg = msg;
            g_handled = false;              // a list that ends without "reply" (or a failed lookup) = not handled
            RiPlotRunOps ( it->second.ops, ctx );
            bool handled = g_handled;
            g_msg = savedMsg;
            g_handled = savedHandled;
            return handled ? 1 : 0;
        }
    }
    Note ( to, "code" );
    return -1;
}

std::string RiPlotReplyReport ()
{
    std::string out;
    for ( size_t i = 0; i < g_report.size (); ++i ) { out += g_report [i]; out += "\n"; }
    return out;
}

void RiPlotReplyResetReport () { g_report.clear (); }

std::string RiPlotReplyList ()
{
    Load ();
    std::string out;
    for ( std::map<std::string, Reply>::iterator it = g_replies.begin (); it != g_replies.end (); ++it )
        out += "reply " + it->first + "\n";
    return out;
}
