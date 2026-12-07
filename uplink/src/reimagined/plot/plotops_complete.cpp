// ReImagined (phase 6, story beats in data): the special mission completion checks
// (PlotGenerator::IsMissionComplete_Tracer, _TakeMeToYourLeader, _ARCInfiltration, _MaidenFlight,
// _Darwin, _SaveItForTheJury, _ShinyHammer), read from the "complete" list in data/plot/*.json, and
// the ops and conditions they use. The checks themselves (files on a computer, logs, news, a
// computer's state) are small ops here that mirror the C++ in world/generator/plotgenerator.cpp
// lookup for lookup, in the same order; the mails, plot state changes and scheduling are data.
// See plotreplies.h and docs/reimagined/PLOTDATA.md, "Mission completion checks".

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
#include "world/person.h"
#include "world/vlocation.h"
#include "world/message.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/logbank.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/namegenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotops.h"
#include "reimagined/plot/plotaccess.h"
#include "reimagined/plot/plotreplies.h"

#include "mmgr.h"

namespace {

// ---- the check being run ---------------------------------------------------------

// The C++ locals a check keeps between its steps (foundsize, success) and its return value.
struct Check
{
    std::map<std::string, int> locals;
    bool                       result;
};

Check *g_check = NULL;

std::vector<std::string> g_report;

struct Def
{
    std::string source;
    RiJson      ops;
};

bool g_loaded = false;
std::map<int, Def> g_defs;      // key SPECIALMISSION_*

const char *IdName ( int id )
{
    switch ( id ) {
        case SPECIALMISSION_TRACER:             return "SPECIALMISSION_TRACER";
        case SPECIALMISSION_TAKEMETOYOURLEADER: return "SPECIALMISSION_TAKEMETOYOURLEADER";
        case SPECIALMISSION_ARCINFILTRATION:    return "SPECIALMISSION_ARCINFILTRATION";
        case SPECIALMISSION_MAIDENFLIGHT:       return "SPECIALMISSION_MAIDENFLIGHT";
        case SPECIALMISSION_DARWIN:             return "SPECIALMISSION_DARWIN";
        case SPECIALMISSION_SAVEITFORTHEJURY:   return "SPECIALMISSION_SAVEITFORTHEJURY";
        case SPECIALMISSION_SHINYHAMMER:        return "SPECIALMISSION_SHINYHAMMER";
        default:                                return NULL;
    }
}

int IdFromName ( const std::string &name )
{
    for ( int id = 0; id < 16; ++id ) {
        const char *n = IdName ( id );
        if ( n && name == n ) return id;
    }
    return -1;
}

void CompleteFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    (void) layer;
    const RiJson *plot = root.Get ( "plot" );
    const RiJson *list = plot ? plot->Get ( "complete" ) : NULL;
    if ( !list ) return;                                    // a scenes, missions or replies file
    if ( !list->IsArray () ) { printf ( "DATA : %s: \"complete\" must be a list\n", source.c_str () ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &c = list->items [i];
        int id = IdFromName ( c.GetString ( "id", "" ) );
        if ( id < 0 ) {
            printf ( "DATA : %s:%d: a completion check needs \"id\": one of the seven SPECIALMISSION_* with an IsMissionComplete_*\n",
                     source.c_str (), c.line );
            continue;
        }
        if ( c.GetBool ( "remove", false ) ) { g_defs.erase ( id ); continue; }
        const RiJson *ops = c.Get ( "do" );
        if ( !ops || !ops->IsArray () ) { printf ( "DATA : %s:%d: check %s has no \"do\" list\n", source.c_str (), c.line, IdName ( id ) ); continue; }
        Def d;
        d.source = source + " check " + IdName ( id );
        d.ops = *ops;
        g_defs [id] = d;
    }
}

void Load ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    g_defs.clear ();
    RiForEachDataFile ( "data/plot/", CompleteFile, NULL );
}

void Note ( int id, const char *how )
{
    const char *n = IdName ( id );
    char line [96];
    if ( n ) snprintf ( line, sizeof ( line ), "plotcomplete[%s]=%s", n, how );
    else snprintf ( line, sizeof ( line ), "plotcomplete[%d]=%s", id, how );
    g_report.push_back ( line );
}

int *Local ( const std::string &name, RiPlotCtx &ctx, int line )
{
    if ( !g_check ) { RiPlotWarn ( ctx, "line %d: a completion op outside a completion check", line ); return NULL; }
    std::map<std::string, int>::iterator it = g_check->locals.find ( name );
    if ( it == g_check->locals.end () ) { RiPlotWarn ( ctx, "line %d: no local \"%s\" set earlier in this check", line, name.c_str () ); return NULL; }
    return &it->second;
}

void SetLocal ( const std::string &name, int value, RiPlotCtx &ctx, int line )
{
    if ( !g_check ) { RiPlotWarn ( ctx, "line %d: a completion op outside a completion check", line ); return; }
    g_check->locals [name] = value;
}

// The float plot variables the checks change ("version_faith", "version_revelation").
float *FloatVar ( const RiJson *v, RiPlotCtx &ctx )
{
    std::string name = v && v->IsString () ? v->string : "";
    if ( name == "version_faith" ) return &RiPlotAccess::VersionFaith ( *ctx.plot );
    if ( name == "version_revelation" ) return &RiPlotAccess::VersionRevelation ( *ctx.plot );
    RiPlotWarn ( ctx, "line %d: \"%s\" is not version_faith or version_revelation", v ? v->line : 0, name.c_str () );
    return NULL;
}

// Text: the plot text values plus { "local": name }, printed as an int (body << foundsize).
std::string Text ( const RiJson *v, RiPlotCtx &ctx )
{
    if ( v && v->IsArray () ) {
        std::string out;
        for ( size_t i = 0; i < v->items.size () && !ctx.abort; ++i ) out += Text ( &v->items [i], ctx );
        return out;
    }
    if ( v && v->IsObject () && v->Has ( "local" ) ) {
        int *n = Local ( v->GetString ( "local", "" ), ctx, v->line );
        char b [32];
        snprintf ( b, sizeof ( b ), "%d", n ? *n : 0 );
        return b;
    }
    return RiPlotText ( v, ctx );
}

double Num ( const RiJson &a, const char *key, double def )
{
    const RiJson *v = a.Get ( key );
    return v && v->IsNumber () ? v->number : def;
}

void RunBranch ( const RiJson &a, bool yes, RiPlotCtx &ctx )
{
    const RiJson *branch = a.Get ( yes ? "then" : "else" );
    if ( branch ) RiPlotRunOps ( *branch, ctx );
}

// ---- conditions ----------------------------------------------------------------------

// { "var_is_ip_of": { "var": plot variable, "computer": c } }   strcmp ( var, comp->ip ) == 0
// { "revelation_infection": c, "at_least": n }                 comp->isinfected_revelation >= n
// { "revelation_infection": c, "above": n }                    comp->isinfected_revelation > n
// { "computer_running": c }                                    comp->isrunning
// { "databank_formatted": c }                                  comp->databank.formatted
// { "local": name, "equals": n }                               local == n
// "all" / "any" / { "not": cond } combine them (left to right, stopping early, like && and ||);
// anything else is a plot condition (RiPlotCond). A computer that is missing fails the check.
bool CompleteCond ( const RiJson &c, RiPlotCtx &ctx )
{
    if ( c.IsObject () ) {
        if ( const RiJson *all = c.Get ( "all" ) ) {
            for ( size_t i = 0; i < all->items.size (); ++i ) if ( !CompleteCond ( all->items [i], ctx ) ) return false;
            return true;
        }
        if ( const RiJson *any = c.Get ( "any" ) ) {
            for ( size_t i = 0; i < any->items.size (); ++i ) if ( CompleteCond ( any->items [i], ctx ) ) return true;
            return false;
        }
        if ( !c.Has ( "var" ) ) {
            if ( const RiJson *n = c.Get ( "not" ) ) return !CompleteCond ( *n, ctx );
        }
        if ( const RiJson *vi = c.Get ( "var_is_ip_of" ) ) {
            Computer *comp = RiPlotComputer ( vi->Get ( "computer" ), ctx );
            if ( !comp ) return false;
            double n = 0; std::string t;
            if ( !RiPlotGetVar ( vi->GetString ( "var", "" ), ctx, &n, &t ) ) return false;
            return strcmp ( t.c_str (), comp->ip ) == 0;
        }
        if ( const RiJson *ri = c.Get ( "revelation_infection" ) ) {
            Computer *comp = RiPlotComputer ( ri, ctx );
            if ( !comp ) return false;
            if ( const RiJson *al = c.Get ( "at_least" ) ) return comp->isinfected_revelation >= al->number;
            if ( const RiJson *ab = c.Get ( "above" ) ) return comp->isinfected_revelation > ab->number;
            RiPlotWarn ( ctx, "line %d: revelation_infection needs \"at_least\" or \"above\"", c.line );
            return false;
        }
        if ( const RiJson *cr = c.Get ( "computer_running" ) ) {
            Computer *comp = RiPlotComputer ( cr, ctx );
            return comp && comp->isrunning;
        }
        if ( const RiJson *df = c.Get ( "databank_formatted" ) ) {
            Computer *comp = RiPlotComputer ( df, ctx );
            return comp && comp->databank.formatted;
        }
        if ( c.Has ( "local" ) ) {
            int *n = Local ( c.GetString ( "local", "" ), ctx, c.line );
            return n && *n == c.GetInt ( "equals", 0 );
        }
    }
    return RiPlotCond ( c, ctx );
}

// ---- ops -----------------------------------------------------------------------------

// { "mission_complete_result": true | false }  "return true / false;" from IsMissionComplete_*: ends the check.
void OpResult ( const RiJson &a, RiPlotCtx &ctx )
{
    if ( g_check ) g_check->result = a.IsBool () ? a.boolean : CompleteCond ( a, ctx );
    else RiPlotWarn ( ctx, "line %d: mission_complete_result outside a completion check", a.line );
    ctx.abort = true;
}

// { "when_complete": { "cond": completion condition, "then": [...], "else": [...] } }
void OpWhenComplete ( const RiJson &a, RiPlotCtx &ctx )
{
    bool yes = a.Get ( "cond" ) ? CompleteCond ( *a.Get ( "cond" ), ctx ) : false;
    if ( ctx.abort ) return;
    RunBranch ( a, yes, ctx );
}

// { "count_found_files": { "computer": c, "title_has": text, "files": 10, "as": "foundsize" } }
// IsMissionComplete_ARCInfiltration / _Darwin: the size of the unencrypted files whose title has the
// text and reads as "<word> <index>.dat" with 0 <= index < files, each index counted once, in
// databank order.
void OpCountFoundFiles ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *ourcomp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !ourcomp ) return;
    std::string has = RiPlotText ( a.Get ( "title_has" ), ctx );
    int numfiles = a.GetInt ( "files", 10 );
    if ( numfiles < 0 ) numfiles = 0;

    int foundsize = 0;
    std::vector<bool> filefound ( (size_t) numfiles, false );

    for ( int i = 0; i < ourcomp->databank.GetDataSize (); ++i ) {
        if ( ourcomp->databank.GetDataFile (i) ) {

            Data *thisfile = ourcomp->databank.GetDataFile (i);
            UplinkAssert (thisfile);

            if ( !thisfile->encrypted ) {

                if ( strstr ( thisfile->title, has.c_str () ) != NULL &&
                     thisfile->encrypted == 0 ) {

                    // The C++ leaves thisfileindex uninitialised when the title has no number
                    // (undefined behaviour); -1 here never counts such a file.
                    char unused [64];
                    int thisfileindex = -1;

                    sscanf ( thisfile->title, "%63s %d.dat", unused, &thisfileindex );

                    if ( thisfileindex >= 0 && thisfileindex < numfiles &&
                         filefound [thisfileindex] == false ) {

                        foundsize += thisfile->size;
                        filefound [thisfileindex] = true;

                    }

                }

            }

        }
    }

    SetLocal ( a.GetString ( "as", "foundsize" ), foundsize, ctx, a.line );
}

// { "add_found_share": { "var": "version_faith" | "version_revelation", "local": "foundsize", "factor": 3, "divisor": 90 } }
// int change = (int) ( factor * ((float) foundsize / (float) divisor) ); var += change;
void OpAddFoundShare ( const RiJson &a, RiPlotCtx &ctx )
{
    float *v = FloatVar ( a.Get ( "var" ), ctx );
    int *found = Local ( a.GetString ( "local", "foundsize" ), ctx, a.line );
    if ( !v || !found ) return;
    int factor = a.GetInt ( "factor", 1 );
    float divisor = (float) Num ( a, "divisor", 1.0 );
    int change = (int) ( factor * ((float) *found / divisor) );
    *v += change;
}

// { "plot_clamp_min": { "var": "version_faith", "min": 0.2 } }   if ( var < min ) var = min; (floats)
void OpClampMin ( const RiJson &a, RiPlotCtx &ctx )
{
    float *v = FloatVar ( a.Get ( "var" ), ctx );
    if ( !v ) return;
    float mn = (float) Num ( a, "min", 0.0 );
    if ( *v < mn ) *v = mn;
}

// { "complete_mail": { "to", "from", "subject", "body" } }   like "mail", texts may use { "local": name }
void OpCompleteMail ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string to = Text ( a.Get ( "to" ), ctx );
    std::string from = Text ( a.Get ( "from" ), ctx );
    std::string subject = Text ( a.Get ( "subject" ), ctx );
    std::string body = Text ( a.Get ( "body" ), ctx );
    if ( ctx.abort ) return;
    Message *msg = new Message ();
    msg->SetTo ( (char *) to.c_str () );
    msg->SetFrom ( (char *) from.c_str () );
    msg->SetSubject ( (char *) subject.c_str () );
    msg->SetBody ( (char *) body.c_str () );
    msg->Send ();
}

// { "framed_check": { "as": "success" } }
// IsMissionComplete_SaveItForTheJury up to its three outcomes: 2 if a suspicious "connection opened"
// log on the target bank traces back to the framed man's personal computer (that log, and its
// internal copy, are set back to LOG_NOTSUSPICIOUS) or if Uplink's news has his arrest for that
// bank, 1 if a log traces back to someone else, else 0.
void OpFramedCheck ( const RiJson &a, RiPlotCtx &ctx )
{
    PlotGenerator &p = *ctx.plot;

    // Look up the persons computer

    Person *poorsod = game->GetWorld ()->GetPerson ( RiPlotAccess::SaveItForTheJuryGuy ( p ) );
    if ( !poorsod ) { RiPlotFail ( ctx, "no person saveitforthejury_guytobeframed" ); return; }

    std::string personalcomputername = NameGenerator::GeneratePersonalComputerName ( poorsod->name );
    if ( personalcomputername.size () > MAX_COMPUTERNAME - 1 ) personalcomputername.resize ( MAX_COMPUTERNAME - 1 );

    Computer *personalComputer = game->GetWorld ()->GetComputer ( (char *) personalcomputername.c_str () );
    UplinkAssert (personalComputer);

    // Lookup the bank he was supposed to be framed for

    VLocation *vl = game->GetWorld ()->GetVLocation ( RiPlotAccess::SaveItForTheJuryBank ( p ) );
    UplinkAssert (vl);
    Computer *comp = vl->GetComputer ();
    UplinkAssert (comp);

    // Look through logs on that system
    // See if any trace back to him

    int success = 0;

    for ( int il = 0; il < comp->logbank.logs.Size (); ++il ) {
        if ( comp->logbank.logs.ValidIndex (il) ) {

            AccessLog *al = comp->logbank.logs.GetData (il);
            UplinkAssert (al);

            if ( al->SUSPICIOUS != LOG_NOTSUSPICIOUS &&
                 al->TYPE == LOG_TYPE_CONNECTIONOPENED ) {

                VLocation *vlf = game->GetWorld ()->GetVLocation ( al->fromip );
                Computer *fromcomp = NULL;
                if ( vlf )
                    fromcomp = vlf->GetComputer ();

                if ( fromcomp ) {

                    const char *traced_ip = fromcomp->logbank.TraceLog ( (char *) comp->ip.c_str (), (char *) fromcomp->ip.c_str (), &(al->date), 10 );

                    if ( traced_ip ) {

                        if ( strcmp ( traced_ip, personalComputer->ip ) == 0 ) {

                            // Now investigated - so set it back to LOG_NOTSUSPICIOUS

                            al->SetSuspicious ( LOG_NOTSUSPICIOUS );
                            if ( comp->logbank.internallogs.ValidIndex (il) )
                                comp->logbank.internallogs.GetData (il)->SetSuspicious ( LOG_NOTSUSPICIOUS );

                            success = 2;
                            break;

                        }
                        else {

                            success = 1;

                        }

                    }

                }

            }

        }
    }

    if ( success != 2 ) {

        CompanyUplink *uplink = (CompanyUplink *) game->GetWorld ()->GetCompany ( (char *) "Uplink" );
        UplinkAssert (uplink);

        for ( int i = 0; i < uplink->news.Size (); ++i ) {

            News *news = uplink->news.GetData (i);
            UplinkAssert (news);

            if ( news->NEWSTYPE == NEWS_TYPE_ARREST && news->data1 && strcmp ( news->data1, poorsod->name ) == 0 ) {

                if ( news->data2 && strcmp ( news->data2, comp->ip ) == 0 ) {

                    success = 2;
                    break;

                }

            }

        }

    }

    SetLocal ( a.GetString ( "as", "success" ), success, ctx, a.line );
}

}   // namespace

RI_PLOT_OP ( "mission_complete_result", OpResult );
RI_PLOT_OP ( "when_complete", OpWhenComplete );
RI_PLOT_OP ( "count_found_files", OpCountFoundFiles );
RI_PLOT_OP ( "add_found_share", OpAddFoundShare );
RI_PLOT_OP ( "plot_clamp_min", OpClampMin );
RI_PLOT_OP ( "complete_mail", OpCompleteMail );
RI_PLOT_OP ( "framed_check", OpFramedCheck );

// ---- entry points --------------------------------------------------------------

int RiPlotIsMissionComplete ( PlotGenerator &p, int id )
{
    if ( !RiPlotFromCode () ) {
        Load ();
        std::map<int, Def>::iterator it = g_defs.find ( id );
        if ( it != g_defs.end () ) {
            Note ( id, "data" );
            RiPlotCtx ctx;
            ctx.plot = &p;
            ctx.where = it->second.source;
            ctx.abort = false;
            Check check;
            check.result = false;           // a list that ends without a result (or a failed lookup) = false
            Check *saved = g_check;
            g_check = &check;
            RiPlotRunOps ( it->second.ops, ctx );
            g_check = saved;
            return check.result ? 1 : 0;
        }
    }
    Note ( id, "code" );
    return -1;
}

std::string RiPlotCompleteReport ()
{
    std::string out;
    for ( size_t i = 0; i < g_report.size (); ++i ) { out += g_report [i]; out += "\n"; }
    return out;
}

void RiPlotCompleteResetReport () { g_report.clear (); }

std::string RiPlotCompleteList ()
{
    Load ();
    std::string out;
    for ( std::map<int, Def>::iterator it = g_defs.begin (); it != g_defs.end (); ++it ) {
        out += IdName ( it->first );
        out += "\n";
    }
    return out;
}
