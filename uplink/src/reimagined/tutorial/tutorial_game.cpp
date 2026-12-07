// ReImagined (C6-b): the interactive tutorial in the running game. See tutorial_game.h.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <map>
#include <string>
#include <vector>

#include "eclipse.h"

#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/taskmanager/taskmanager.h"
#include "world/world.h"
#include "world/player.h"
#include "world/connection.h"

#include "reimagined/cond/cond.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"
#include "reimagined/data/gamedata.h"
#include "reimagined/data/rijson.h"
#include "reimagined/notes/notes_ids.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/cond/cond_game.h"
#include "reimagined/stats/lifestats.h"
#include "reimagined/tutorial/training.h"
#include "reimagined/world/worlddata.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/vlocation.h"
#include "reimagined/defense/defense_ids.h"
#include "reimagined/pentest/pentest_ids.h"
#include "reimagined/tutorial/tutorial_game.h"
#include "reimagined/tutorial/tutorial_ids.h"

#include "mmgr.h"

namespace {

RiTutData     g_data;
bool          g_loaded = false;
RiTutProgress g_progress;
std::map<std::string, long long> g_baseline;      // stat key -> value when the step began
std::map<std::string, RiCond *>  g_conds;         // "chapter/step" -> parsed until
double        g_lastPoll = 0;
double        g_askAt = 0;                        // when the entry question may be shown

void DataFileFn ( const RiJson &root, const std::string &source, int, void * )
{
    std::vector<std::string> warnings;
    RiTutMerge ( root, source, g_data, warnings );
    for ( size_t i = 0; i < warnings.size (); ++i ) printf ( "DATA : %s\n", warnings [i].c_str () );
}

// ---- save block "C6.tutorial", version 1 ------------------------------------------------------------

void State_Reset ()
{
    g_progress = RiTutProgress ();
    g_baseline.clear ();
    g_askAt = 0;
}

void State_Save ( FILE *f ) { RiWriteStr ( f, RiTutProgressToText ( g_progress ) ); }

bool State_Load ( FILE *f, int )
{
    std::string text;
    RiTutProgress p;
    if ( !RiReadStr ( f, text, 1 << 16 ) || !RiTutProgressFromText ( text, p ) ) return false;
    g_progress = p;
    g_baseline.clear ();
    return true;
}

RI_REGISTER_SAVE_EXTENSION ( "C6.tutorial", 1, State_Save, State_Load, State_Reset );

// ---- conditions ------------------------------------------------------------------------------------------

bool C_RouteLength ( const RiJson &a, const RiCondContext * )
{
    if ( !game || !game->GetWorld () || !game->GetWorld ()->people.LookupTree ( "PLAYER" ) ) return false;
    int n = game->GetWorld ()->GetPlayer ()->GetConnection ()->vlocations.Size () - 1;
    if ( n < 0 ) n = 0;
    if ( a.IsNumber () ) return n >= (int) a.number;
    return n >= (int) RiCondNum ( a, "min", 0 ) && n <= (int) RiCondNum ( a, "max", 1000 );
}
RI_REGISTER_COND ( "route_length", C_RouteLength );

// A step the game cannot check (read this, look at that): never true, the agent presses Skip step when done.
bool C_Never ( const RiJson &, const RiCondContext * ) { return false; }
RI_REGISTER_COND ( "never", C_Never );

struct ScreenName { const char *name; int code; };

int ScreenCode ( const std::string &name )
{
    static const ScreenName kNames [] = {
        { "hardware", SCREEN_HW }, { "map", SCREEN_MAP }, { "memory", SCREEN_MEMORY }, { "status", SCREEN_STATUS },
        { "email", SCREEN_EMAIL }, { "finance", SCREEN_FINANCE }, { "mission", SCREEN_MISSION }, { "sendmail", SCREEN_SENDMAIL },
        { "analyser", SCREEN_ANALYSER }, { "gateway", SCREEN_GATEWAY }, { "irc", SCREEN_IRC }, { "lan", SCREEN_LAN },
        { "notes", SCREEN_RI_NOTEPAD }, { "monitor", SCREEN_RI_C1_MONITOR }, { "audit", SCREEN_RI_PENTEST_REPORT }, { "manual", SCREEN_RI_C6_MANUAL }, { "tutorial", SCREEN_RI_C6_TUTORIAL }, { NULL, 0 } };
    for ( int i = 0; kNames [i].name; ++i ) if ( name == kNames [i].name ) return kNames [i].code;
    return atoi ( name.c_str () );
}

bool C_LocalScreen ( const RiJson &a, const RiCondContext *ctx )
{
    if ( !game || !game->GetInterface () ) return false;
    int code = ScreenCode ( RiCondArg ( a, "name", ctx ) );
    return code != 0 && game->GetInterface ()->GetLocalInterface ()->InScreen () == code;
}
RI_REGISTER_COND ( "local_screen", C_LocalScreen );

bool C_SinceStep ( const RiJson &a, const RiCondContext *ctx )
{
    std::string key = RiCondArg ( a, "stat", ctx );
    if ( key.empty () ) return false;
    std::map<std::string, long long>::const_iterator it = g_baseline.find ( key );
    long long base = it == g_baseline.end () ? RiStatGet ( key.c_str () ) : it->second;
    long long grew = RiStatGet ( key.c_str () ) - base;
    return grew >= RiCondNum ( a, "min", 1 );
}
RI_REGISTER_COND ( "since_step", C_SinceStep );

// Remember the value of every counter a step's condition compares with "since_step".
void Snapshot ( const RiJson &j )
{
    if ( j.IsObject () ) {
        const RiJson *s = j.Get ( "since_step" );
        if ( s && s->IsObject () ) { std::string k = s->GetString ( "stat", "" ); if ( !k.empty () ) g_baseline [k] = RiStatGet ( k.c_str () ); }
        for ( size_t i = 0; i < j.members.size (); ++i ) Snapshot ( j.members [i].second );
    }
    else if ( j.IsArray () ) for ( size_t i = 0; i < j.items.size (); ++i ) Snapshot ( j.items [i] );
}

void BeginStep ()
{
    g_baseline.clear ();
    const RiTutStep *s = RiTutCurrent ( RiTutGetData (), g_progress );
    if ( s ) Snapshot ( s->until );
}

bool StepMet ( const RiTutStep &s )
{
    std::string key = g_progress.chapter + "/" + s.id;
    std::map<std::string, RiCond *>::iterator it = g_conds.find ( key );
    if ( it == g_conds.end () ) it = g_conds.insert ( std::make_pair ( key, RiCondParse ( s.until, key.c_str () ) ) ).first;
    return RiCondEval ( it->second );
}

void Advance ()
{
    const RiTutData &d = RiTutGetData ();
    std::string chapter = g_progress.chapter;
    RiTutEvent e = RiTutAdvance ( d, g_progress );
    if ( e == RI_TUT_STEP ) BeginStep ();
    else if ( e == RI_TUT_CHAPTER_DONE || e == RI_TUT_ALL_DONE ) {
        RiStatAdd ( ( "c6.chapter_" + chapter ).c_str (), 1 );
        if ( e == RI_TUT_ALL_DONE ) RiStatAdd ( "c6.tutorial_completed", 1 );
    }
    RiTutPanelRefresh ();
}

int SoftwareType ( const std::string &t )
{
    if ( t == "fileutil" ) return SOFTWARETYPE_FILEUTIL;
    if ( t == "security" ) return SOFTWARETYPE_SECURITY;
    if ( t == "crackers" ) return SOFTWARETYPE_CRACKERS;
    if ( t == "bypasser" ) return SOFTWARETYPE_BYPASSER;
    if ( t == "lantool" )  return SOFTWARETYPE_LANTOOL;
    return SOFTWARETYPE_OTHER;
}

bool HasSoftware ( const std::string &name )
{
    DataBank &bank = game->GetWorld ()->GetPlayer ()->gateway.databank;
    for ( int i = 0; i < bank.GetDataSize (); ++i ) {
        Data *d = bank.GetDataFile ( i );
        if ( d && d->TYPE == DATATYPE_PROGRAM && name == d->title.str () ) return true;
    }
    return false;
}

// What a chapter needs to be playable: its practice servers (linked, so they show on the map) and any
// programs the agent does not own yet (Hardcore agents may have sold theirs).
void ChapterSetup ( const RiTutChapter &ch )
{
    if ( !game || !game->GetWorld () || !game->GetWorld ()->people.LookupTree ( "PLAYER" ) ) return;
    Player *player = game->GetWorld ()->GetPlayer ();
    for ( size_t i = 0; i < ch.servers.size (); ++i ) {
        Computer *comp = RiWorldEnsureServer ( ch.servers [i].c_str () );
        if ( comp && !player->HasLink ( comp->ip ) ) player->GiveLink ( comp->ip );
    }
    for ( size_t i = 0; i < ch.give.size (); ++i ) {
        const RiTutGive &g = ch.give [i];
        if ( HasSoftware ( g.name ) ) continue;
        Data *d = new Data ();
        d->SetTitle ( (char *) g.name.c_str () );
        d->SetDetails ( DATATYPE_PROGRAM, g.size, 0, 0, (float) g.version, SoftwareType ( g.type ) );
        if ( !player->gateway.databank.PutData ( d ) ) {
            printf ( "ReImagined: tutorial could not give %s (memory full)\n", g.name.c_str () );
            delete d;
        }
    }
}

bool GameUp ()
{
    // the HUD is up (its location display exists) and an agent is logged in
    return game && game->GetWorld () && game->GetWorld ()->people.LookupTree ( "PLAYER" ) && game->GetInterface ()
        && EclGetButton ( (char *) "hud_location" ) != NULL;
}

void Tick ()
{
    if ( !GameUp () ) return;
    double now = EclGetAccurateTime ();

    // The question for a new agent, a few seconds after the HUD came up.
    if ( !g_progress.asked && !g_progress.dontAsk && g_progress.chapter.empty () && RiStatGet ( "c6.tutorial_completed" ) == 0 ) {
        const char *smoke = RiSmokeModeName ();
        if ( !*smoke || strcmp ( smoke, "tutorial" ) == 0 ) {
            if ( g_askAt == 0 ) g_askAt = now + 4000;
            else if ( now >= g_askAt ) { g_progress.asked = true; RiTutAskCreate (); }
        }
    }

    if ( g_progress.chapter.empty () || now - g_lastPoll < 500 ) return;
    g_lastPoll = now;
    const RiTutStep *s = RiTutCurrent ( RiTutGetData (), g_progress );
    if ( !s ) { RiTutStop ( g_progress ); RiTutPanelRefresh (); return; }
    if ( StepMet ( *s ) ) Advance ();
}
RI_REGISTER_TICK ( Tick );

} // namespace


const RiTutData &RiTutGetData ()
{
    if ( !g_loaded ) { g_loaded = true; RiForEachDataFile ( "data/tutorial/", DataFileFn, NULL ); }
    return g_data;
}

const RiTutProgress &RiTutGetProgress () { return g_progress; }
bool RiTutRunning () { return !g_progress.chapter.empty (); }
const RiTutStep *RiTutCurrentStep () { return RiTutCurrent ( RiTutGetData (), g_progress ); }

bool RiTutStartChapter ( const char *id )
{
    if ( !id || !RiTutStart ( RiTutGetData (), g_progress, id ) ) return false;
    g_progress.asked = true;
    for ( size_t i = 0; i < RiTutGetData ().chapters.size (); ++i )
        if ( RiTutGetData ().chapters [i].id == id ) ChapterSetup ( RiTutGetData ().chapters [i] );
    BeginStep ();
    g_lastPoll = 0;
    RiStatAdd ( "c6.tutorial_started", 1 );
    RiTutPanelRefresh ();
    return true;
}

void RiTutSkipStep () { if ( RiTutRunning () ) { RiStatAdd ( "c6.tutorial_skipped", 1 ); Advance (); } }

void RiTutShowMe ()
{
    const RiTutStep *s = RiTutCurrentStep ();
    if ( !s || s->showScreen.empty () || !GameUp () ) return;
    int code = ScreenCode ( s->showScreen );
    if ( code != 0 ) game->GetInterface ()->GetLocalInterface ()->RunScreen ( code );
}

void RiTutStopChapter () { RiTutStop ( g_progress ); RiTutPanelRefresh (); }

void RiTutAskLater () { g_progress.asked = true; g_progress.dontAsk = true; RiTutAskRemove (); }

void RiTutClassic ()
{
    g_progress.asked = true;
    g_progress.dontAsk = true;
    RiTutAskRemove ();
    if ( GameUp () ) game->GetInterface ()->GetTaskManager ()->RunSoftware ( (char *) "Tutorial", 1.0 );
}

bool RiIsTrainingServer ( Computer *computer )
{
    return computer && RiIsTrainingCompany ( computer->companyname );
}

std::string RiTutExpandHighlight ( const std::string &pattern )
{
    // {ip:Server Name} becomes that server's address, so a step can point at its map node ("worldmap {ip:...}")
    std::string out = pattern;
    for ( size_t at = out.find ( "{ip:" ); at != std::string::npos; at = out.find ( "{ip:" ) ) {
        size_t end = out.find ( '}', at );
        if ( end == std::string::npos ) break;
        Computer *c = RiCondFindComputer ( out.substr ( at + 4, end - at - 4 ) );
        out.replace ( at, end - at + 1, c ? c->ip : "?" );
    }
    return out;
}
