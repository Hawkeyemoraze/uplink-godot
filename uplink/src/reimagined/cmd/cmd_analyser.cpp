// ReImagined: the local Connection Analyser screen (AnalyserInterface) as commands
// (docs/reimagined/COMMANDS.md). The Godot Analyser app (godot/project/apps/analyser) shows it.
//   analyser.state   what the screen shows: whether the HUD_ConnectionAnalysis upgrade is installed,
//                    localhost, the remote host and its security systems (name, type, level, enabled,
//                    bypassed, secure as the screen's padlock icon, monitored as its red box) and which
//                    bypasser the agent owns for each
//   analyser.bypass  start the owned bypasser for a system and click that system on the analyser, as the
//                    player does (AnalyserInterface::SystemClick aims the task manager's target program)
// The analyser panel opens for the click if it is not open and is closed again afterwards (as cmd_tools
// does with the memory banks). Smoke mode "cmdanalyser".

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"
#include "vanbakel.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/localinterfacescreen.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/taskmanager/taskmanager.h"
#include "interface/taskmanager/uplinktask.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/securitymonitor.h"
#include "world/computer/securitysystem.h"

#include "reimagined/cmd/agent_ops.h"
#include "reimagined/cmd/cmd.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

Player *ThePlayer () { return RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL; }

Computer *Target ( Player *p )
{
    if ( !p || !p->IsConnected () ) return NULL;
    VLocation *vl = p->GetRemoteHost ();
    return vl ? vl->GetComputer () : NULL;
}

const char *TypeName ( int type )
{
    switch ( type ) {
        case SECURITY_TYPE_PROXY:      return "proxy";
        case SECURITY_TYPE_FIREWALL:   return "firewall";
        case SECURITY_TYPE_ENCRYPTION: return "encryption";
        case SECURITY_TYPE_MONITOR:    return "monitor";
    }
    return "none";
}

// The bypasser that works on a system of this type (SecurityBypass ( TYPE ) in taskmanager.cpp).
const char *BypasserFor ( int type )
{
    switch ( type ) {
        case SECURITY_TYPE_PROXY:      return "Proxy_Bypass";
        case SECURITY_TYPE_FIREWALL:   return "Firewall_Bypass";
        case SECURITY_TYPE_ENCRYPTION: return "Encryption_Bypass";
        case SECURITY_TYPE_MONITOR:    return "Monitor_Bypass";
    }
    return "";
}

// The highest version of 'title' in gateway memory, 0 if none.
float OwnedVersion ( const std::string &title )
{
    if ( title.empty () ) return 0;
    std::vector<RiSoftwareItem> items;
    RiAgentSoftware ( items );
    float best = 0;
    for ( size_t i = 0; i < items.size (); ++i )
        if ( items [i].program && items [i].title == title && items [i].version > best ) best = items [i].version;
    return best;
}

bool Installed ( Player *p ) { return p && p->gateway.HasHUDUpgrade ( HUDUPGRADE_CONNECTIONANALYSIS ); }

RiJson SystemJson ( SecuritySystem *ss, int i )
{
    std::string bypasser = BypasserFor ( ss->TYPE );
    RiJson j = RiJson::Object ();
    j.Set ( "index", RiJson::Num ( i ) ).Set ( "name", RiJson::Str ( Str ( ss->GetName () ) ) )
     .Set ( "type", RiJson::Str ( TypeName ( ss->TYPE ) ) ).Set ( "level", RiJson::Num ( ss->level ) )
     .Set ( "enabled", RiJson::Bool ( ss->enabled ) ).Set ( "bypassed", RiJson::Bool ( ss->bypassed ) )
     .Set ( "secure", RiJson::Bool ( ss->enabled && !ss->bypassed ) )                 // AnalyserInterface::Update's icon
     .Set ( "monitored", RiJson::Bool ( SecurityMonitor::IsMonitored ( i ) ) )         // ConnectionDraw's red box
     .Set ( "bypasser", RiJson::Str ( bypasser ) ).Set ( "bypasser_version", RiJson::Num ( OwnedVersion ( bypasser ) ) );
    return j;
}

bool Cmd_AnalyserState ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    Computer *comp = Target ( p );
    RiJson systems = RiJson::Array ();
    if ( comp && Installed ( p ) )
        for ( int i = 0; i < comp->security.NumSystems (); ++i )
            if ( comp->security.GetSystem ( i ) ) systems.Push ( SystemJson ( comp->security.GetSystem ( i ), i ) );
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    reply.result.Set ( "installed", RiJson::Bool ( Installed ( p ) ) )
                .Set ( "connected", RiJson::Bool ( comp != NULL ) )
                .Set ( "localhost", RiJson::Str ( Str ( p->localhost.c_str () ) ) )
                .Set ( "ip", RiJson::Str ( comp ? Str ( comp->ip.c_str () ) : "" ) )
                .Set ( "computer", RiJson::Str ( comp ? Str ( comp->name.c_str () ) : "" ) )
                .Set ( "monitoring", RiJson::Bool ( SecurityMonitor::status == 2 ) )
                .Set ( "screen_open", RiJson::Bool ( li && li->InScreen () == SCREEN_ANALYSER ) )
                .Set ( "systems", systems );
    return true;
}

bool Cmd_AnalyserBypass ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    if ( !Installed ( p ) ) return reply.Fail ( "not_installed", "the HUD_ConnectionAnalysis upgrade is not installed" );
    Computer *comp = Target ( p );
    if ( !comp ) return reply.Fail ( "not_connected", "not connected to a computer" );
    int index = args.GetInt ( "index", -1 );
    SecuritySystem *ss = index >= 0 && index < comp->security.NumSystems () ? comp->security.GetSystem ( index ) : NULL;
    if ( !ss ) return reply.Fail ( "no_system", "no security system at that index (see analyser.state)" );
    std::string title = BypasserFor ( ss->TYPE );
    if ( OwnedVersion ( title ) <= 0 ) return reply.Fail ( "not_owned", "you do not own " + ( title.empty () ? std::string ( "a bypasser for it" ) : title ) );
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    if ( !li || !li->GetHUD () || !li->GetHUD ()->IsVisible () ) return reply.Fail ( "not_ready", "the HUD is not shown" );

    // the HUD's analyser button; Update lays out the system buttons for the current remote host
    int before = li->InScreen ();
    auto restore = [&] () { if ( before != SCREEN_ANALYSER && li->InScreen () == SCREEN_ANALYSER ) li->RunScreen ( before ); };
    if ( before != SCREEN_ANALYSER ) li->RunScreen ( SCREEN_ANALYSER );
    if ( li->InScreen () == SCREEN_ANALYSER ) li->GetInterfaceScreen ()->Update ();
    char name [64];
    snprintf ( name, sizeof ( name ), "analyser_system %d", index );
    if ( !EclGetButton ( name ) ) { restore (); return reply.Fail ( "not_ready", "the analyser does not show that system (it shows at most three)" ); }

    float ran = 0;
    int pid = -1;
    RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
    if ( rr != RI_RUN_OK || pid < 0 ) { restore (); return reply.Fail ( "refused", "the task manager did not start " + title ); }
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( w && w->task && !w->task->IsInterfaceVisible () ) SvbShowTask ( pid );     // Godot never draws the HUD task manager
    game->GetInterface ()->GetTaskManager ()->SetTargetProgram ( pid );
    Button *b = EclGetButton ( name );
    if ( b ) b->MouseUp ();                                          // SystemClick aims the bypasser at the system
    restore ();

    ss = comp->security.GetSystem ( index );                         // look it up again after the click
    reply.result.Set ( "index", RiJson::Num ( index ) ).Set ( "system", RiJson::Str ( ss ? Str ( ss->GetName () ) : "" ) )
                .Set ( "title", RiJson::Str ( title ) ).Set ( "version", RiJson::Num ( ran ) ).Set ( "pid", RiJson::Num ( pid ) )
                .Set ( "level", RiJson::Num ( ss ? ss->level : 0 ) )
                .Set ( "bypassed", RiJson::Bool ( ss && ss->bypassed ) );
    return true;
}

}   // namespace

RI_REGISTER_COMMAND ( "analyser.state", Cmd_AnalyserState, "", RI_CMD_NEEDS_GAME,
                      "The Connection Analyser: installed, connected, localhost, ip, computer, monitoring, screen_open, systems [{index, name, type, level, enabled, bypassed, secure, monitored, bypasser, bypasser_version}]" );
RI_REGISTER_COMMAND ( "analyser.bypass", Cmd_AnalyserBypass, "index:int,version:number?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Start the owned bypasser for security system 'index' and click it on the analyser; bypassed = whether the version beat the system's level" );
