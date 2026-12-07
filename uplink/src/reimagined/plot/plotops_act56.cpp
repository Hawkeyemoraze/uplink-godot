// ReImagined (phase 6): plot ops for acts 5 and 6 (the Revelation launch, ARC busted, game over,
// the aftermath). Each mirrors the C++ it replaced in PlotGenerator::Run_Act5Scene* and
// Run_Act6Scene*, call for call. See plotops.h and docs/reimagined/PLOTDATA.md.

#include "stdafx.h"

#include <stdio.h>
#include <string.h>

#include <string>

#include "eclipse.h"

#include "app/globals.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/message.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/worldgenerator.h"
#include "world/generator/numbergenerator.h"
#include "world/scheduler/runplotsceneevent.h"

#include "reimagined/story/story_game.h"
#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotops.h"
#include "reimagined/plot/plotaccess.h"

#include "mmgr.h"

namespace {

// A number, or { "var": plot variable } (read as a float, like the PlotGenerator members).
float Number ( const RiJson *v, float def, RiPlotCtx &ctx )
{
    if ( !v ) return def;
    if ( v->IsNumber () ) return (float) v->number;
    if ( v->IsObject () && v->Has ( "var" ) ) {
        double n = 0; std::string t;
        if ( RiPlotGetVar ( v->GetString ( "var", "" ), ctx, &n, &t ) ) return (float) n;
        return def;
    }
    RiPlotWarn ( ctx, "line %d: expected a number or { \"var\": name }", v->line );
    return def;
}

// The plot variable "name" as a float (version_revelation, version_faith).
float VarFloat ( const std::string &name, RiPlotCtx &ctx )
{
    double n = 0; std::string t;
    RiPlotGetVar ( name, ctx, &n, &t );
    return (float) n;
}

// COMPUTER_TYPE_* names (a bitfield: an array is OR-ed together).
int ComputerTypes ( const RiJson *v, RiPlotCtx &ctx )
{
    if ( !v ) return COMPUTER_TYPE_ANY;
    if ( v->IsNumber () ) return (int) v->number;
    if ( v->IsArray () ) {
        int t = 0;
        for ( size_t i = 0; i < v->items.size (); ++i ) t |= ComputerTypes ( &v->items [i], ctx );
        return t;
    }
    if ( v->IsString () ) {
        const std::string &s = v->string;
        if ( s == "COMPUTER_TYPE_PUBLICACCESSSERVER" )      return COMPUTER_TYPE_PUBLICACCESSSERVER;
        if ( s == "COMPUTER_TYPE_INTERNALSERVICESMACHINE" ) return COMPUTER_TYPE_INTERNALSERVICESMACHINE;
        if ( s == "COMPUTER_TYPE_CENTRALMAINFRAME" )        return COMPUTER_TYPE_CENTRALMAINFRAME;
        if ( s == "COMPUTER_TYPE_PUBLICBANKSERVER" )        return COMPUTER_TYPE_PUBLICBANKSERVER;
        if ( s == "COMPUTER_TYPE_PERSONALCOMPUTER" )        return COMPUTER_TYPE_PERSONALCOMPUTER;
        if ( s == "COMPUTER_TYPE_VOICEPHONESYSTEM" )        return COMPUTER_TYPE_VOICEPHONESYSTEM;
        if ( s == "COMPUTER_TYPE_LAN" )                     return COMPUTER_TYPE_LAN;
        if ( s == "COMPUTER_TYPE_ANY" )                     return COMPUTER_TYPE_ANY;
    }
    RiPlotWarn ( ctx, "line %d: unknown computer type", v->line );
    return 0;
}

// { "revelation_fail_special_missions": [ SPECIALMISSION_*, ... ] }  PlayerFailsSpecialMission, in order
void OpFailSpecialMissions ( const RiJson &a, RiPlotCtx &ctx )
{
    for ( size_t i = 0; i < a.items.size (); ++i )
        RiPlotAccess::PlayerFailsSpecialMission ( *ctx.plot, RiPlotConst ( &a.items [i], -1, ctx ) );
}

// { "revelation_complete_special_mission": SPECIALMISSION_* }  PlayerCompletesSpecialMission
void OpCompleteSpecialMission ( const RiJson &a, RiPlotCtx &ctx )
{
    RiPlotAccess::PlayerCompletesSpecialMission ( *ctx.plot, RiPlotConst ( &a, -1, ctx ) );
}

// { "revelation_mail_with_program": { "to", "from", "subject", "body",
//     "data": { "title", "type": DATATYPE_*, "size", "encrypted", "compressed", "version": n | { "var": name },
//               "softwaretype": SOFTWARETYPE_* } } }
// new Data, SetTitle, SetDetails; new Message ... AttachData; Send (Run_Act5Scene2).
void OpMailWithProgram ( const RiJson &a, RiPlotCtx &ctx )
{
    const RiJson *d = a.Get ( "data" );
    if ( !d ) { RiPlotWarn ( ctx, "line %d: revelation_mail_with_program needs \"data\"", a.line ); return; }
    std::string title = RiPlotText ( d->Get ( "title" ), ctx );
    std::string to = RiPlotText ( a.Get ( "to" ), ctx );
    std::string from = RiPlotText ( a.Get ( "from" ), ctx );
    std::string subject = RiPlotText ( a.Get ( "subject" ), ctx );
    std::string body = RiPlotText ( a.Get ( "body" ), ctx );
    if ( ctx.abort ) return;
    Data *data = new Data ();
    data->SetTitle ( (char *) title.c_str () );
    data->SetDetails ( RiPlotConst ( d->Get ( "type" ), DATATYPE_DATA, ctx ), d->GetInt ( "size", 1 ), d->GetInt ( "encrypted", 0 ),
                       d->GetInt ( "compressed", 0 ), Number ( d->Get ( "version" ), 1.0f, ctx ),
                       RiPlotConst ( d->Get ( "softwaretype" ), SOFTWARETYPE_NONE, ctx ) );
    Message *msg = new Message ();
    msg->SetTo ( (char *) to.c_str () );
    msg->SetFrom ( (char *) from.c_str () );
    msg->SetSubject ( (char *) subject.c_str () );
    msg->SetBody ( (char *) body.c_str () );
    msg->AttachData ( data );
    msg->Send ();
}

// { "plot_game_speed_normal": true }  game->SetGameSpeed ( GAMESPEED_NORMAL ) and the four hud_speed redraws
void OpGameSpeedNormal ( const RiJson &a, RiPlotCtx &ctx )
{
    (void) a; (void) ctx;
    game->SetGameSpeed ( GAMESPEED_NORMAL );
    EclDirtyButton ( (char *) "hud_speed 0" );
    EclDirtyButton ( (char *) "hud_speed 1" );
    EclDirtyButton ( (char *) "hud_speed 2" );
    EclDirtyButton ( (char *) "hud_speed 3" );
}

// { "revelation_launch_random": { "count": 3, "types": [ COMPUTER_TYPE_*, ... ], "version": n | { "var": name },
//                                 "player_responsible": false, "success": 2 } }
// count times: WorldGenerator::GetRandomComputer ( types ), then RunRevelation ( ip, version, resp, success ).
// The version is read again for each launch, as the C++ loop reads version_revelation each time.
// The C++ asserts on a missing computer; here it warns and skips that launch (no assert on a random pick).
void OpLaunchRandom ( const RiJson &a, RiPlotCtx &ctx )
{
    int count = a.GetInt ( "count", 1 );
    int types = ComputerTypes ( a.Get ( "types" ), ctx );
    bool resp = a.GetBool ( "player_responsible", false );
    for ( int i = 0; i < count; ++i ) {
        Computer *comp = WorldGenerator::GetRandomComputer ( types );
        if ( !comp ) { RiPlotWarn ( ctx, "revelation_launch_random: no computer of types %d", types ); continue; }
        float version = Number ( a.Get ( "version" ), 1.0f, ctx );
        if ( a.Has ( "success" ) ) ctx.plot->RunRevelation ( comp->ip, version, resp, a.GetInt ( "success", 0 ) );
        else ctx.plot->RunRevelation ( comp->ip, version, resp );
    }
}

// { "faith_on_random_infected": { "version": n | { "var": name }, "player_responsible": false } }
// If any system is infected: RunFaith on infected [ RandomNumber ( infected.Size () ) ] (Run_Act5Scene5).
void OpFaithRandomInfected ( const RiJson &a, RiPlotCtx &ctx )
{
    PlotGenerator &p = *ctx.plot;
    if ( p.infected.Size () <= 0 ) return;
    int pos = NumberGenerator::RandomNumber ( p.infected.Size () );
    char *ip = p.infected.GetData ( pos );
    if ( !ip ) { RiPlotWarn ( ctx, "faith_on_random_infected: no infected entry %d", pos ); return; }
    p.RunFaith ( ip, Number ( a.Get ( "version" ), 1.0f, ctx ), a.GetBool ( "player_responsible", false ) );
}

// { "schedule_launch_gap": { "act": 5, "scene": 5, "ahead": "version_faith", "behind": "version_revelation", "min": 1 } }
// minutes = (int) ( 3 - ( ahead - behind ) ), at least "min" when given; RunPlotSceneEvent that many minutes from now.
// Float arithmetic as in the C++ (both members are floats).
void OpScheduleLaunchGap ( const RiJson &a, RiPlotCtx &ctx )
{
    float ahead = VarFloat ( a.GetString ( "ahead", "" ), ctx );
    float behind = VarFloat ( a.GetString ( "behind", "" ), ctx );
    int minutes = (int) ( 3 - ( ahead - behind ) );
    if ( a.Has ( "min" ) && minutes < a.GetInt ( "min", 1 ) ) minutes = a.GetInt ( "min", 1 );
    Date rundate;
    rundate.SetDate ( &(game->GetWorld ()->date) );
    rundate.AdvanceMinute ( minutes );
    RunPlotSceneEvent *rns = new RunPlotSceneEvent ();
    rns->SetActAndScene ( a.GetInt ( "act", 0 ), a.GetInt ( "scene", 0 ) );
    rns->SetRunDate ( &rundate );
    game->GetWorld ()->scheduler.ScheduleEvent ( rns );
}

// { "story_takes_over_outbreak_stop": true }  if ( RiStoryTakesOverOutbreak () ) return;  (B3 hook, Run_Act5Scene2)
void OpStoryTakesOverOutbreak ( const RiJson &a, RiPlotCtx &ctx )
{
    (void) a;
    if ( RiStoryTakesOverOutbreak () ) ctx.abort = true;
}

// { "story_outbreak_contained_scene56": true }
// if ( RiStoryContainsOutbreak () ) { Run_Act5Scene6 (); return; }  (B3 hook, Run_Act5Scene7)
// Scene 5.6 runs from data when data has it (as Run_Scene would), else its C++.
void OpStoryOutbreakContained ( const RiJson &a, RiPlotCtx &ctx )
{
    (void) a;
    if ( !RiStoryContainsOutbreak () ) return;
    if ( !RiPlotRunSceneFromData ( 5, 6 ) ) RiPlotAccess::RunAct5Scene6 ( *ctx.plot );
    ctx.abort = true;
}

// { "story_ending_reached": "arc_busted" }  RiStoryEndingReached ( id )  (B3, recorded for New Game+)
void OpStoryEndingReached ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string id = RiPlotText ( &a, ctx );
    RiStoryEndingReached ( id.c_str () );
}

// { "plot_win_code": { "desc": text, "extra": text } }  game->WinCode ( desc, extra )
void OpWinCode ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string desc = RiPlotText ( a.Get ( "desc" ), ctx );
    std::string extra = RiPlotText ( a.Get ( "extra" ), ctx );
    game->WinCode ( desc.c_str (), a.Has ( "extra" ) ? extra.c_str () : NULL );
}

// { "plot_game_over": text }  game->GameOver ( reason ). Put it last: the C++ returns right after.
void OpGameOver ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string reason = RiPlotText ( &a, ctx );
    if ( ctx.abort ) return;
    game->GameOver ( (char *) reason.c_str () );
}

}   // namespace

RI_PLOT_OP ( "revelation_fail_special_missions", OpFailSpecialMissions );
RI_PLOT_OP ( "revelation_complete_special_mission", OpCompleteSpecialMission );
RI_PLOT_OP ( "revelation_mail_with_program", OpMailWithProgram );
RI_PLOT_OP ( "plot_game_speed_normal", OpGameSpeedNormal );
RI_PLOT_OP ( "revelation_launch_random", OpLaunchRandom );
RI_PLOT_OP ( "faith_on_random_infected", OpFaithRandomInfected );
RI_PLOT_OP ( "schedule_launch_gap", OpScheduleLaunchGap );
RI_PLOT_OP ( "story_takes_over_outbreak_stop", OpStoryTakesOverOutbreak );
RI_PLOT_OP ( "story_outbreak_contained_scene56", OpStoryOutbreakContained );
RI_PLOT_OP ( "story_ending_reached", OpStoryEndingReached );
RI_PLOT_OP ( "plot_win_code", OpWinCode );
RI_PLOT_OP ( "plot_game_over", OpGameOver );
