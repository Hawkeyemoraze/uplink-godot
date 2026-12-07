// ReImagined (phase 6): Revelation plot scenes from data. See plotdata.h and plotops.h.

#include "stdafx.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"
#include "world/agent.h"
#include "world/world.h"
#include "world/person.h"
#include "world/computer/computer.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/namegenerator.h"

#include "reimagined/data/rijson.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/localization/localization.h"
#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotaccess.h"
#include "reimagined/plot/plotops.h"

namespace {

std::vector<std::string> g_report;

void Note ( int act, int scene, const char *how )
{
    char line [64];
    snprintf ( line, sizeof ( line ), "plotscene[%d.%d]=%s", act, scene, how );
    g_report.push_back ( line );
}

// ---- registry -----------------------------------------------------------------

std::map<std::string, RiPlotOpFn> &Ops ()
{
    static std::map<std::string, RiPlotOpFn> ops;
    return ops;
}

// ---- scenes -------------------------------------------------------------------

struct Scene
{
    std::string source;
    RiJson      ops;
};

bool g_loaded = false;
std::map<int, Scene> g_scenes;          // key act * 1000 + scene

int Key ( int act, int scene ) { return act * 1000 + scene; }

void SceneFile ( const RiJson &root, const std::string &source, int layer, void * )
{
    (void) layer;
    const RiJson *plot = root.Get ( "plot" );
    const RiJson *list = plot ? plot->Get ( "scenes" ) : NULL;
    if ( !list && plot && plot->Has ( "missions" ) ) return;       // a special missions file (plotmissions.cpp)
    if ( !list && plot && ( plot->Has ( "complete" ) || plot->Has ( "replies" ) ) ) return;  // checks / replies only (plotops_complete.cpp, plotops_replies.cpp)
    if ( !list || !list->IsArray () ) { printf ( "DATA : %s: expected { \"plot\": { \"scenes\": [...] } }\n", source.c_str () ); return; }
    for ( size_t i = 0; i < list->items.size (); ++i ) {
        const RiJson &s = list->items [i];
        int act = s.GetInt ( "act", 0 ), scene = s.GetInt ( "scene", 0 );
        if ( act <= 0 || act >= 100 || scene <= 0 ) {
            printf ( "DATA : %s:%d: a plot scene needs \"act\" (1-99) and \"scene\" (1 or more)\n", source.c_str (), s.line );
            continue;
        }
        if ( s.GetBool ( "remove", false ) ) { g_scenes.erase ( Key ( act, scene ) ); continue; }
        const RiJson *ops = s.Get ( "do" );
        if ( !ops || !ops->IsArray () ) { printf ( "DATA : %s:%d: scene %d.%d has no \"do\" list\n", source.c_str (), s.line, act, scene ); continue; }
        Scene sc;
        char where [32];
        snprintf ( where, sizeof ( where ), " scene %d.%d", act, scene );
        sc.source = source + where;
        sc.ops = *ops;
        g_scenes [Key ( act, scene )] = sc;
    }
}

void Load ()
{
    if ( g_loaded ) return;
    g_loaded = true;
    g_scenes.clear ();
    RiForEachDataFile ( "data/plot/", SceneFile, NULL );
}

}   // namespace

bool RiPlotFromCode ()
{
    const char *e = getenv ( "RI_PLOT_FROM_CODE" );
    return e && *e && strcmp ( e, "0" ) != 0;
}

void RiPlotReportLine ( const std::string &line ) { g_report.push_back ( line ); }

// ---- PlotGenerator friend -------------------------------------------------------

Mission *RiPlotAccess::GenerateMission ( PlotGenerator &p, int id )
{
    switch ( id ) {
        case SPECIALMISSION_TRACER:             return p.GenerateMission_Tracer ();
        case SPECIALMISSION_TAKEMETOYOURLEADER: return p.GenerateMission_TakeMeToYourLeader ();
        case SPECIALMISSION_ARCINFILTRATION:    return p.GenerateMission_ARCInfiltration ();
        case SPECIALMISSION_COUNTERATTACK:      return p.GenerateMission_CounterAttack ();
        case SPECIALMISSION_MAIDENFLIGHT:       return p.GenerateMission_MaidenFlight ();
        case SPECIALMISSION_DARWIN:             return p.GenerateMission_Darwin ();
        case SPECIALMISSION_SAVEITFORTHEJURY:   return p.GenerateMission_SaveItForTheJury ();
        case SPECIALMISSION_SHINYHAMMER:        return p.GenerateMission_ShinyHammer ();
        case SPECIALMISSION_GRANDTOUR:          return p.GenerateMission_GrandTour ();
        default:                                return NULL;
    }
}

bool RiPlotAccess::IncompatibleSaveGameAssert ( bool condition, const char *file, int line )
{
    return game->GetWorld ()->plotgenerator.UplinkIncompatibleSaveGameAssert ( condition, file, line );
}

// ---- interpreter ---------------------------------------------------------------

bool RiPlotRegisterOp ( const char *name, RiPlotOpFn fn )
{
    if ( Ops ().count ( name ) ) { printf ( "DATA : plot op \"%s\" registered twice\n", name ); return false; }
    Ops () [name] = fn;
    return true;
}

void RiPlotWarn ( RiPlotCtx &ctx, const char *fmt, ... )
{
    char msg [512];
    va_list ap;
    va_start ( ap, fmt );
    vsnprintf ( msg, sizeof ( msg ), fmt, ap );
    va_end ( ap );
    printf ( "DATA : %s: %s\n", ctx.where.c_str (), msg );
}

void RiPlotFail ( RiPlotCtx &ctx, const char *what )
{
    RiPlotWarn ( ctx, "%s; scene stopped", what );
    RiPlotAccess::IncompatibleSaveGameAssert ( false, ctx.where.c_str (), 0 );
    ctx.abort = true;
}

void RiPlotRunOps ( const RiJson &list, RiPlotCtx &ctx )
{
    if ( list.IsObject () ) {
        if ( list.members.size () != 1 ) { RiPlotWarn ( ctx, "line %d: an op is an object with one key", list.line ); return; }
        const std::string &name = list.members [0].first;
        std::map<std::string, RiPlotOpFn>::iterator it = Ops ().find ( name );
        if ( it == Ops ().end () ) { RiPlotWarn ( ctx, "line %d: unknown plot op \"%s\"", list.line, name.c_str () ); return; }
        it->second ( list.members [0].second, ctx );
        return;
    }
    if ( !list.IsArray () ) { RiPlotWarn ( ctx, "line %d: expected an op list", list.line ); return; }
    for ( size_t i = 0; i < list.items.size () && !ctx.abort; ++i ) RiPlotRunOps ( list.items [i], ctx );
}

// ---- values --------------------------------------------------------------------

std::string RiPlotText ( const RiJson *v, RiPlotCtx &ctx )
{
    if ( !v || v->IsNull () ) return "";
    if ( v->IsString () ) return RiUtf8ToLatin1 ( v->string );
    if ( v->IsNumber () ) { char b [32]; snprintf ( b, sizeof ( b ), "%g", v->number ); return b; }
    if ( v->IsArray () ) {
        std::string out;
        for ( size_t i = 0; i < v->items.size () && !ctx.abort; ++i ) out += RiPlotText ( &v->items [i], ctx );
        return out;
    }
    if ( v->IsObject () ) {
        if ( v->Has ( "ut" ) ) {
            std::string key = v->GetString ( "ut", "" ), en = RiUtf8ToLatin1 ( v->GetString ( "en", "" ) );
            return UT ( key.c_str (), en.c_str () );
        }
        if ( v->Has ( "handle" ) ) {            // { "handle": { "name": "PLAYER" } } is the player's handle
            Person *p = RiPlotPerson ( v->Get ( "handle" ), ctx );
            if ( !p ) return "";
            if ( p->GetOBJECTID () != OID_AGENT && p->GetOBJECTID () != OID_PLAYER ) { RiPlotWarn ( ctx, "line %d: %s is not an agent", v->line, p->name.c_str () ); return p->name.str (); }
            return ( (Agent *) p )->handle.str ();
        }
        if ( v->Has ( "name" ) ) {
            Person *p = RiPlotPerson ( v->Get ( "name" ), ctx );
            return p ? p->name : "";
        }
        if ( v->Has ( "var" ) ) {
            double n = 0; std::string t;
            std::string name = v->GetString ( "var", "" );
            if ( !RiPlotGetVar ( name, ctx, &n, &t ) ) return "";
            return t;
        }
        if ( v->Has ( "ip" ) ) {
            Computer *c = RiPlotComputer ( v->Get ( "ip" ), ctx );
            return c ? c->ip : "";
        }
    }
    RiPlotWarn ( ctx, "line %d: not a text value", v->line );
    return "";
}

std::string RiPlotPersonName ( const std::string &ref, RiPlotCtx &ctx )
{
    double n; std::string t;
    if ( ref == "act1scene3agent" || ref == "act1scene4agent" || ref == "act2scene1agent" ||
         ref == "saveitforthejury_guytobeframed" ) {
        RiPlotGetVar ( ref, ctx, &n, &t );
        return t;
    }
    return ref;
}

Person *RiPlotPerson ( const RiJson *v, RiPlotCtx &ctx )
{
    std::string name;
    if ( v && v->IsString () ) name = RiPlotPersonName ( v->string, ctx );
    else if ( v && v->IsObject () && v->Has ( "name" ) ) name = RiPlotText ( v->Get ( "name" ), ctx );
    else { RiPlotFail ( ctx, "not a person reference" ); return NULL; }
    Person *p = ( name.empty () || name == " " ) ? NULL : game->GetWorld ()->GetPerson ( (char *) name.c_str () );
    if ( !p ) { std::string m = "no person \"" + name + "\""; RiPlotFail ( ctx, m.c_str () ); }
    return p;
}

std::string RiPlotComputerName ( const RiJson *v, RiPlotCtx &ctx )
{
    if ( !v ) return "";
    if ( v->IsString () ) return RiUtf8ToLatin1 ( v->string );
    if ( v->IsObject () && v->members.size () == 1 ) {
        const std::string &kind = v->members [0].first;
        std::string arg = RiPlotText ( &v->members [0].second, ctx );
        char *a = (char *) arg.c_str ();
        if ( kind == "central_mainframe" ) return NameGenerator::GenerateCentralMainframeName ( a );
        if ( kind == "internal_services" ) return NameGenerator::GenerateInternalServicesServerName ( a );
        if ( kind == "file_server" )       return NameGenerator::GenerateFileServerName ( a );
        if ( kind == "public_access" )     return NameGenerator::GeneratePublicAccessServerName ( a );
        if ( kind == "access_terminal" )   return NameGenerator::GenerateAccessTerminalName ( a );
        if ( kind == "lan" )               return NameGenerator::GenerateLANName ( a );
        if ( kind == "bank" )              return NameGenerator::GenerateInternationalBankName ( a );
        if ( kind == "personal_pc" ) {
            std::string who = RiPlotPersonName ( RiUtf8ToLatin1 ( v->members [0].second.IsString () ? v->members [0].second.string : arg ), ctx );
            return NameGenerator::GeneratePersonalComputerName ( (char *) who.c_str () );
        }
        if ( kind == "voice_phone" ) {
            std::string who = RiPlotPersonName ( RiUtf8ToLatin1 ( v->members [0].second.IsString () ? v->members [0].second.string : arg ), ctx );
            return NameGenerator::GenerateVoicePhoneSystemName ( (char *) who.c_str () );
        }
        if ( kind == "name" ) return arg;
    }
    RiPlotWarn ( ctx, "line %d: not a computer reference", v->line );
    return "";
}

Computer *RiPlotComputer ( const RiJson *v, RiPlotCtx &ctx )
{
    std::string name = RiPlotComputerName ( v, ctx );
    Computer *c = name.empty () ? NULL : game->GetWorld ()->GetComputer ( (char *) name.c_str () );
    if ( !c ) { std::string m = "no computer \"" + name + "\""; RiPlotFail ( ctx, m.c_str () ); }
    return c;
}

bool RiPlotGetVar ( const std::string &name, RiPlotCtx &ctx, double *number, std::string *text )
{
    PlotGenerator &p = *ctx.plot;
    char buf [64];
#define RI_STR(n, expr)  if ( name == n ) { *text = ( expr ).str (); *number = 0; return true; }
#define RI_NUM(n, expr)  if ( name == n ) { *number = (double) ( expr ); snprintf ( buf, sizeof ( buf ), "%g", *number ); *text = buf; return true; }
    RI_STR ( "act1scene3agent", RiPlotAccess::Act1Scene3Agent ( p ) )
    RI_STR ( "act1scene4agent", RiPlotAccess::Act1Scene4Agent ( p ) )
    RI_STR ( "act2scene1agent", RiPlotAccess::Act2Scene1Agent ( p ) )
    RI_STR ( "saveitforthejury_guytobeframed", RiPlotAccess::SaveItForTheJuryGuy ( p ) )
    RI_STR ( "saveitforthejury_targetbankip", RiPlotAccess::SaveItForTheJuryBank ( p ) )
    RI_STR ( "tracer_lastknownip", RiPlotAccess::TracerLastKnownIp ( p ) )
    RI_NUM ( "act", RiPlotAccess::Act ( p ) )
    RI_NUM ( "scene", RiPlotAccess::Scene ( p ) )
    RI_NUM ( "playervisitsplotsites", RiPlotAccess::PlayerVisitsPlotSites ( p ) )
    RI_NUM ( "playercancelsmail", RiPlotAccess::PlayerCancelsMail ( p ) )
    RI_NUM ( "playerloyalty", RiPlotAccess::PlayerLoyalty ( p ) )
    RI_NUM ( "completed_tracer", RiPlotAccess::CompletedTracer ( p ) )
    RI_NUM ( "completed_takemetoyourleader", RiPlotAccess::CompletedTakeMeToYourLeader ( p ) )
    RI_NUM ( "completed_arcinfiltration", RiPlotAccess::CompletedArcInfiltration ( p ) )
    RI_NUM ( "completed_darwin", RiPlotAccess::CompletedDarwin ( p ) )
    RI_NUM ( "completed_saveitforthejury", RiPlotAccess::CompletedSaveItForTheJury ( p ) )
    RI_NUM ( "completed_shinyhammer", RiPlotAccess::CompletedShinyHammer ( p ) )
    RI_NUM ( "numuses_revelation", RiPlotAccess::NumUsesRevelation ( p ) )
    RI_NUM ( "version_revelation", RiPlotAccess::VersionRevelation ( p ) )
    RI_NUM ( "version_faith", RiPlotAccess::VersionFaith ( p ) )
    RI_NUM ( "revelation_releaseuncontrolled", p.revelation_releaseuncontrolled )
    RI_NUM ( "revelation_releasefailed", p.revelation_releasefailed )
    RI_NUM ( "revelation_arcbusted", p.revelation_arcbusted )
    RI_NUM ( "specialmissionscompleted", p.specialmissionscompleted )
    RI_NUM ( "infected_count", p.infected.Size () )
#undef RI_STR
#undef RI_NUM
    RiPlotWarn ( ctx, "unknown plot variable \"%s\"", name.c_str () );
    return false;
}

bool RiPlotSetVar ( const std::string &name, const RiJson &value, RiPlotCtx &ctx )
{
    PlotGenerator &p = *ctx.plot;
    double n = value.IsNumber () ? value.number : value.IsBool () ? ( value.boolean ? 1.0 : 0.0 ) : 0.0;
#define RI_STR(nm, field, size)  if ( name == nm ) { std::string t = RiPlotText ( &value, ctx ); field = t; (void) ( size ); return true; }   // RiString: no length limit
#define RI_INT(nm, ref)   if ( name == nm ) { ref = (int) n; return true; }
#define RI_BOOL(nm, ref)  if ( name == nm ) { ref = n != 0.0; return true; }
#define RI_FLT(nm, ref)   if ( name == nm ) { ref = (float) n; return true; }
    RI_STR ( "act1scene3agent", RiPlotAccess::Act1Scene3Agent ( p ), SIZE_PERSON_NAME )
    RI_STR ( "act1scene4agent", RiPlotAccess::Act1Scene4Agent ( p ), SIZE_PERSON_NAME )
    RI_STR ( "act2scene1agent", RiPlotAccess::Act2Scene1Agent ( p ), SIZE_PERSON_NAME )
    RI_STR ( "saveitforthejury_guytobeframed", RiPlotAccess::SaveItForTheJuryGuy ( p ), SIZE_PERSON_NAME )
    RI_STR ( "saveitforthejury_targetbankip", RiPlotAccess::SaveItForTheJuryBank ( p ), SIZE_VLOCATION_IP )
    RI_STR ( "tracer_lastknownip", RiPlotAccess::TracerLastKnownIp ( p ), SIZE_VLOCATION_IP )
    RI_BOOL ( "playervisitsplotsites", RiPlotAccess::PlayerVisitsPlotSites ( p ) )
    RI_BOOL ( "playercancelsmail", RiPlotAccess::PlayerCancelsMail ( p ) )
    RI_INT ( "playerloyalty", RiPlotAccess::PlayerLoyalty ( p ) )
    RI_BOOL ( "completed_tracer", RiPlotAccess::CompletedTracer ( p ) )
    RI_BOOL ( "completed_takemetoyourleader", RiPlotAccess::CompletedTakeMeToYourLeader ( p ) )
    RI_BOOL ( "completed_arcinfiltration", RiPlotAccess::CompletedArcInfiltration ( p ) )
    RI_BOOL ( "completed_darwin", RiPlotAccess::CompletedDarwin ( p ) )
    RI_BOOL ( "completed_saveitforthejury", RiPlotAccess::CompletedSaveItForTheJury ( p ) )
    RI_BOOL ( "completed_shinyhammer", RiPlotAccess::CompletedShinyHammer ( p ) )
    RI_INT ( "numuses_revelation", RiPlotAccess::NumUsesRevelation ( p ) )
    RI_FLT ( "version_revelation", RiPlotAccess::VersionRevelation ( p ) )
    RI_FLT ( "version_faith", RiPlotAccess::VersionFaith ( p ) )
    RI_BOOL ( "revelation_releaseuncontrolled", p.revelation_releaseuncontrolled )
    RI_BOOL ( "revelation_releasefailed", p.revelation_releasefailed )
    RI_BOOL ( "revelation_arcbusted", p.revelation_arcbusted )
    RI_INT ( "specialmissionscompleted", p.specialmissionscompleted )
#undef RI_STR
#undef RI_INT
#undef RI_BOOL
#undef RI_FLT
    RiPlotWarn ( ctx, "unknown or read-only plot variable \"%s\"", name.c_str () );
    return false;
}

bool RiPlotCond ( const RiJson &c, RiPlotCtx &ctx )
{
    if ( c.IsBool () ) return c.boolean;
    if ( !c.IsObject () ) { RiPlotWarn ( ctx, "line %d: not a condition", c.line ); return false; }
    if ( const RiJson *all = c.Get ( "all" ) ) {
        for ( size_t i = 0; i < all->items.size (); ++i ) if ( !RiPlotCond ( all->items [i], ctx ) ) return false;
        return true;
    }
    if ( const RiJson *any = c.Get ( "any" ) ) {
        for ( size_t i = 0; i < any->items.size (); ++i ) if ( RiPlotCond ( any->items [i], ctx ) ) return true;
        return false;
    }
    if ( c.Has ( "var" ) ) {
        double n = 0; std::string t;
        if ( !RiPlotGetVar ( c.GetString ( "var", "" ), ctx, &n, &t ) ) return false;
        const RiJson *eq = c.Get ( "equals" );
        const RiJson *ne = c.Get ( "not" );
        const RiJson *cmp = eq ? eq : ne;
        bool same = false;
        if ( !cmp ) same = n != 0.0;                                     // { "var": "x" } = true when non-zero
        else if ( cmp->IsString () ) same = t == RiUtf8ToLatin1 ( cmp->string );
        else if ( cmp->IsBool () ) same = ( n != 0.0 ) == cmp->boolean;
        else if ( cmp->IsNumber () ) same = n == cmp->number;
        if ( const RiJson *mn = c.Get ( "min" ) ) return n >= mn->number;
        if ( const RiJson *mx = c.Get ( "max" ) ) return n <= mx->number;
        return ne ? !same : same;
    }
    if ( const RiJson *n = c.Get ( "not" ) ) return !RiPlotCond ( *n, ctx );
    RiPlotWarn ( ctx, "line %d: unknown condition", c.line );
    return false;
}

// ---- entry points --------------------------------------------------------------

bool RiPlotRunSceneFromData ( int act, int scene )
{
    if ( RiPlotFromCode () ) return false;
    Load ();
    std::map<int, Scene>::iterator it = g_scenes.find ( Key ( act, scene ) );
    if ( it == g_scenes.end () ) return false;
    Note ( act, scene, "data" );
    RiPlotCtx ctx;
    ctx.plot = &game->GetWorld ()->plotgenerator;
    ctx.where = it->second.source;
    ctx.abort = false;
    RiPlotRunOps ( it->second.ops, ctx );
    return true;
}

std::string RiPlotDataReport ()
{
    std::string out;
    for ( size_t i = 0; i < g_report.size (); ++i ) { out += g_report [i]; out += "\n"; }
    return out;
}

void RiPlotDataResetReport () { g_report.clear (); }

void RiPlotNoteCode ( int act, int scene ) { Note ( act, scene, "code" ); }

int RiPlotDataSceneCount () { Load (); return (int) g_scenes.size (); }

std::string RiPlotDataSceneList ()
{
    Load ();
    std::string out;
    for ( std::map<int, Scene>::iterator it = g_scenes.begin (); it != g_scenes.end (); ++it ) {
        char line [32];
        snprintf ( line, sizeof ( line ), "%d.%d\n", it->first / 1000, it->first % 1000 );
        out += line;
    }
    return out;
}
