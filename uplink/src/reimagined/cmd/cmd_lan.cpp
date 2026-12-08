// ReImagined: the LAN view (the local LanInterface shown while connected to a LAN computer) as
// commands (docs/reimagined/COMMANDS.md).
//   lan.state    the LAN as the view shows it: the systems you know about (position, size, type, how much
//                you know, locked, reachable), the links you know about, your connection through the LAN,
//                where you are, what is selected, the spoofed subnet, the system administrator
//   lan.select   click a system on the view (select it and extend your connection to it when its link is
//                known; a running LAN tool waiting for a target is aimed at it, as a click does)
//   lan.connect  the view's Connect button: move to the selected system and show its screen
//   lan.back     the view's Back button: drop the last system from your connection
//   lan.reset    the view's Reset button: start again from the system you entered at
//   lan.tool     start an owned LAN tool (LAN_Scan, LAN_Probe, LAN_Spoof, LAN_Force) and aim it at a system
//                (LAN_Scan: press its Go; it scans the whole LAN)
// Smoke mode "cmdlan" (cmd_lan_smoke.cpp).
//
// Every action presses the classic view's own buttons (LanSystemClick, ConnectClick, BackClick,
// CancelClick, LanScan::GoClick), so a command and a click do the same thing. The view is a local
// screen behind the HUD's LAN button: the actions open it the way that button does, and need the
// HUD_LANView upgrade, as the button does. lan.state only reads the LAN and LanMonitor.

#include <stdio.h>
#include <string.h>
#include <string>

#include "eclipse.h"
#include "vanbakel.h"

#include "app/serialise.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/lan_interface.h"
#include "interface/taskmanager/uplinktask.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/gateway.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"

#include "reimagined/cmd/agent_ops.h"
#include "reimagined/cmd/cmd.h"

#include "mmgr.h"

namespace {

const char *TypeName ( int type )
{
    static const char *kNames [LANSYSTEM_NUMTYPES] = {
        "none", "router", "hub", "switch", "terminal", "mainserver", "mailserver", "fileserver", "authentication",
        "lock", "isolationbridge", "modem", "sessionkeyserver", "radiotransmitter", "radioreceiver", "faxprinter", "logserver" };
    return type >= 0 && type < LANSYSTEM_NUMTYPES ? kNames [type] : "none";
}

const char *VisibleName ( int v )
{
    switch ( v ) {
        case LANSYSTEMVISIBLE_AWARE: return "aware";
        case LANSYSTEMVISIBLE_TYPE:  return "type";
        case LANSYSTEMVISIBLE_FULL:  return "full";
    }
    return "none";
}

const char *LinkVisibleName ( int v )
{
    switch ( v ) {
        case LANLINKVISIBLE_FROMAWARE: return "from";
        case LANLINKVISIBLE_TOAWARE:   return "to";
        case LANLINKVISIBLE_AWARE:     return "full";
    }
    return "none";
}

const char *SysAdminName ( int s )
{
    switch ( s ) {
        case SYSADMIN_CURIOUS:   return "curious";
        case SYSADMIN_SEARCHING: return "searching";
        case SYSADMIN_FOUNDYOU:  return "found";
    }
    return "asleep";
}

// The LAN computer the agent is connected to, or a refusal.
LanComputer *TheLan ( RiCmdReply &reply )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) { reply.Fail ( "not_connected", "not connected to a computer" ); return NULL; }
    VLocation *vl = p->GetRemoteHost ();
    Computer *comp = vl ? vl->GetComputer () : NULL;
    if ( !comp || comp->TYPE != COMPUTER_TYPE_LAN || comp->GetOBJECTID () != OID_LANCOMPUTER ) { reply.Fail ( "not_lan", "the computer you are connected to is not a LAN" ); return NULL; }
    return (LanComputer *) comp;
}

LocalInterface *Local ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetLocalInterface () : NULL;
}

bool ViewOpen ()
{
    LocalInterface *li = Local ();
    return li && li->InScreen () == SCREEN_LAN && EclGetButton ( (char *) "lan_background" ) != NULL;
}

// Opens the LAN view the way the HUD's LAN button does (the button is there with HUD_LANView only).
bool OpenView ( RiCmdReply &reply )
{
    if ( ViewOpen () ) return true;
    Player *p = game->GetWorld ()->GetPlayer ();
    if ( !p->gateway.HasHUDUpgrade ( HUDUPGRADE_LANVIEW ) ) return reply.Fail ( "no_lan_view", "your gateway needs the HUD_LANView upgrade to show the LAN" );
    LocalInterface *li = Local ();
    if ( !li ) return reply.Fail ( "not_ready", "no local interface" );
    li->RunScreen ( SCREEN_LAN );
    if ( !ViewOpen () ) return reply.Fail ( "not_ready", "the LAN view did not open" );
    return true;
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

RiJson IntList ( const int *v, int n )
{
    RiJson a = RiJson::Array ();
    for ( int i = 0; i < n; ++i ) if ( v [i] >= 0 ) a.Push ( RiJson::Num ( v [i] ) );
    return a;
}

void StateInto ( LanComputer *lan, RiJson &out )
{
    RiJson systems = RiJson::Array ();
    for ( int i = 0; i < lan->systems.Size (); ++i ) {
        if ( !lan->systems.ValidIndex ( i ) ) continue;
        LanComputerSystem *s = lan->systems.GetData ( i );
        if ( !s || s->visible <= LANSYSTEMVISIBLE_NONE ) continue;          // the view draws nothing for it
        bool typed = s->visible >= LANSYSTEMVISIBLE_TYPE;
        LanInterfaceObject *obj = LanInterface::GetLanInterfaceObject ( s->TYPE >= 0 && s->TYPE < LANSYSTEM_NUMTYPES ? s->TYPE : 0 );
        RiJson j = RiJson::Object ();
        j.Set ( "index", RiJson::Num ( i ) )
         .Set ( "type", RiJson::Str ( typed ? TypeName ( s->TYPE ) : "unknown" ) )
         .Set ( "name", RiJson::Str ( typed && obj && obj->name ? obj->name : "Unknown system" ) )
         .Set ( "x", RiJson::Num ( s->x ) ).Set ( "y", RiJson::Num ( s->y ) )
         .Set ( "width", RiJson::Num ( obj ? obj->width : 32 ) ).Set ( "height", RiJson::Num ( obj ? obj->height : 32 ) )
         .Set ( "visible", RiJson::Str ( VisibleName ( s->visible ) ) )
         .Set ( "locked", RiJson::Bool ( typed && s->TYPE == LANSYSTEM_LOCK && s->data1 == 1 ) )
         .Set ( "accessible", RiJson::Bool ( LanMonitor::IsAccessable ( i ) ) )
         .Set ( "in_connection", RiJson::Bool ( LanMonitor::IsInConnection ( i ) ) )
         .Set ( "has_screen", RiJson::Bool ( s->screenIndex != -1 ) );
        if ( typed ) {      // what the view highlights when the system is selected
            if ( s->TYPE == LANSYSTEM_AUTHENTICATION ) { int c [1] = { s->data1 }; j.Set ( "controls", IntList ( c, 1 ) ); }
            if ( s->TYPE == LANSYSTEM_ISOLATIONBRIDGE ) { int c [2] = { s->data1, s->data2 }; j.Set ( "controls", IntList ( c, 2 ) ); }
            if ( s->TYPE == LANSYSTEM_MAINSERVER ) { int g [3] = { s->data1, s->data2, s->data3 }; j.Set ( "guarded_by", IntList ( g, 3 ) ); }
            RiJson subnets = RiJson::Array ();
            for ( int k = 0; k < s->validSubnets.Size (); ++k )
                if ( s->validSubnets.ValidIndex ( k ) ) subnets.Push ( RiJson::Num ( s->validSubnets.GetData ( k ) ) );
            j.Set ( "valid_subnets", subnets );
        }
        systems.Push ( j );
    }

    // Links: an end the agent does not know yet is -1 and has no point.
    RiJson links = RiJson::Array ();
    for ( int i = 0; i < lan->links.Size (); ++i ) {
        if ( !lan->links.ValidIndex ( i ) ) continue;
        LanComputerLink *l = lan->links.GetData ( i );
        if ( !l || l->visible <= LANLINKVISIBLE_NONE ) continue;
        if ( !lan->systems.ValidIndex ( l->from ) || !lan->systems.ValidIndex ( l->to ) ) continue;
        bool fromKnown = l->visible == LANLINKVISIBLE_FROMAWARE || l->visible >= LANLINKVISIBLE_AWARE;
        bool toKnown   = l->visible == LANLINKVISIBLE_TOAWARE   || l->visible >= LANLINKVISIBLE_AWARE;
        LanComputerSystem *from = lan->systems.GetData ( l->from );
        LanComputerSystem *to   = lan->systems.GetData ( l->to );
        LanInterfaceObject *fo = LanInterface::GetLanInterfaceObject ( from->TYPE >= 0 && from->TYPE < LANSYSTEM_NUMTYPES ? from->TYPE : 0 );
        LanInterfaceObject *to_ = LanInterface::GetLanInterfaceObject ( to->TYPE >= 0 && to->TYPE < LANSYSTEM_NUMTYPES ? to->TYPE : 0 );
        RiJson j = RiJson::Object ();
        j.Set ( "index", RiJson::Num ( i ) )
         .Set ( "from", RiJson::Num ( fromKnown ? l->from : -1 ) ).Set ( "to", RiJson::Num ( toKnown ? l->to : -1 ) )
         .Set ( "visible", RiJson::Str ( LinkVisibleName ( l->visible ) ) )
         .Set ( "security", RiJson::Num ( l->security ) )
         .Set ( "in_connection", RiJson::Bool ( LanMonitor::IsInConnection ( l->from ) && LanMonitor::IsInConnection ( l->to ) &&
                                                ( LanMonitor::GetNodeIndex ( l->from ) - LanMonitor::GetNodeIndex ( l->to ) == 1 ||
                                                  LanMonitor::GetNodeIndex ( l->to ) - LanMonitor::GetNodeIndex ( l->from ) == 1 ) ) );
        // the points where the view draws the link ends (system position + edge fraction of its size)
        if ( fromKnown ) j.Set ( "from_point", RiJson::Array ().Push ( RiJson::Num ( (int) ( from->x + fo->width * l->fromX ) ) ).Push ( RiJson::Num ( (int) ( from->y + fo->height * l->fromY ) ) ) );
        if ( toKnown )   j.Set ( "to_point",   RiJson::Array ().Push ( RiJson::Num ( (int) ( to->x + to_->width * l->toX ) ) ).Push ( RiJson::Num ( (int) ( to->y + to_->height * l->toY ) ) ) );
        links.Push ( j );
    }

    RiJson connection = RiJson::Array ();
    for ( int i = 0; i < LanMonitor::connection.Size (); ++i )
        if ( LanMonitor::connection.ValidIndex ( i ) ) connection.Push ( RiJson::Num ( LanMonitor::connection.GetData ( i ) ) );

    Player *p = game->GetWorld ()->GetPlayer ();
    out.Set ( "computer", RiJson::Str ( lan->name.str () ) ).Set ( "ip", RiJson::Str ( lan->ip.str () ) )
       .Set ( "view_open", RiJson::Bool ( ViewOpen () ) )
       .Set ( "lan_view", RiJson::Bool ( p->gateway.HasHUDUpgrade ( HUDUPGRADE_LANVIEW ) ) )
       .Set ( "current", RiJson::Num ( LanMonitor::currentSystem ) )
       .Set ( "selected", RiJson::Num ( LanMonitor::currentSelected ) )
       .Set ( "spoof", RiJson::Num ( LanMonitor::currentSpoof ) )
       .Set ( "connection", connection )
       .Set ( "sysadmin", RiJson::Str ( SysAdminName ( LanMonitor::sysAdminState ) ) )
       .Set ( "sysadmin_at", RiJson::Num ( LanMonitor::sysAdminCurrentSystem ) )
       .Set ( "can_connect", RiJson::Bool ( LanMonitor::currentSelected != -1 && LanMonitor::currentSelected != LanMonitor::currentSystem &&
                                            LanMonitor::IsInConnection ( LanMonitor::currentSelected ) ) )
       .Set ( "can_back", RiJson::Bool ( LanMonitor::connection.Size () > 1 ) )
       .Set ( "systems", systems ).Set ( "links", links );
}

// A system the view draws (visible beyond none), or a refusal.
bool KnownSystem ( LanComputer *lan, int index, RiCmdReply &reply )
{
    if ( index < 0 || !lan->systems.ValidIndex ( index ) || !lan->systems.GetData ( index ) ||
         lan->systems.GetData ( index )->visible <= LANSYSTEMVISIBLE_NONE )
        return reply.Fail ( "no_system", "no such system on the LAN view (see lan.state systems)" );
    return true;
}

bool ClickSystem ( int index, RiCmdReply &reply )
{
    char name [64];
    snprintf ( name, sizeof ( name ), "lansystem %d", index );
    if ( !Click ( name ) ) return reply.Fail ( "not_ready", "the system is not on the LAN view" );
    return true;
}

// ---- lan.state ----

bool Cmd_State ( const RiJson &, RiCmdReply &reply )
{
    LanComputer *lan = TheLan ( reply );
    if ( !lan ) return false;
    StateInto ( lan, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "lan.state", Cmd_State, "", RI_CMD_NEEDS_GAME,
                      "The LAN you are connected to: systems you know (index, type, name, x, y, width, height, visible, locked, accessible, in_connection), links (from, to, visible, points), connection, current, selected, spoof, sysadmin, view_open" );

// ---- lan.select ----

bool Cmd_Select ( const RiJson &args, RiCmdReply &reply )
{
    LanComputer *lan = TheLan ( reply );
    if ( !lan ) return false;
    int index = args.GetInt ( "system", -1 );
    if ( !KnownSystem ( lan, index, reply ) ) return false;
    if ( !OpenView ( reply ) ) return false;
    if ( !ClickSystem ( index, reply ) ) return false;
    StateInto ( lan, reply.result );
    reply.result.Set ( "selected_now", RiJson::Bool ( LanMonitor::currentSelected == index ) );
    return true;
}
RI_REGISTER_COMMAND ( "lan.select", Cmd_Select, "system:int", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Click a system on the LAN view: selects it (and extends your connection over a known link) when you know its type; aims a LAN tool waiting for a target" );

// ---- lan.connect ----

bool Cmd_Connect ( const RiJson &args, RiCmdReply &reply )
{
    LanComputer *lan = TheLan ( reply );
    if ( !lan ) return false;
    if ( args.Has ( "system" ) ) {
        int index = args.GetInt ( "system", -1 );
        if ( !KnownSystem ( lan, index, reply ) ) return false;
        if ( !OpenView ( reply ) ) return false;
        if ( !ClickSystem ( index, reply ) ) return false;
        if ( LanMonitor::currentSelected != index ) return reply.Fail ( "not_reachable", "the system cannot be selected (probe it first: its type is not known)" );
    }
    int target = LanMonitor::currentSelected;
    if ( target == -1 ) return reply.Fail ( "nothing_selected", "select a system first (lan.select)" );
    if ( target == LanMonitor::currentSystem ) return reply.Fail ( "already_there", "you are on the selected system" );
    if ( !LanMonitor::IsInConnection ( target ) ) return reply.Fail ( "not_reachable", "no known link leads to the selected system" );
    if ( !OpenView ( reply ) ) return false;
    if ( !Click ( "lan_connect" ) ) return reply.Fail ( "not_ready", "the LAN view has no Connect button" );
    if ( LanMonitor::currentSystem != target ) return reply.Fail ( "refused", "the LAN did not let you move there" );
    // keep the reply in a local: the result points into it
    RiJson screen = RiCmdRun ( "remote.screen", RiJson::Object () );
    LanComputer *still = TheLan ( reply );
    if ( !still ) return false;
    StateInto ( still, reply.result );
    const RiJson *sr = screen.Get ( "result" );
    if ( sr ) reply.result.Set ( "screen", *sr );
    return true;
}
RI_REGISTER_COMMAND ( "lan.connect", Cmd_Connect, "system:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The LAN view's Connect: move to the selected system (or select system first) and show its screen; screen = remote.screen after" );

// ---- lan.back / lan.reset ----

bool Cmd_Back ( const RiJson &, RiCmdReply &reply )
{
    LanComputer *lan = TheLan ( reply );
    if ( !lan ) return false;
    if ( LanMonitor::connection.Size () <= 1 ) return reply.Fail ( "nothing_to_drop", "your connection is only the system you entered at" );
    if ( !OpenView ( reply ) ) return false;
    if ( !Click ( "lan_back" ) ) return reply.Fail ( "not_ready", "the LAN view has no Back button" );
    StateInto ( lan, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "lan.back", Cmd_Back, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The LAN view's Back: drop the last system from your connection through the LAN" );

bool Cmd_Reset ( const RiJson &, RiCmdReply &reply )
{
    LanComputer *lan = TheLan ( reply );
    if ( !lan ) return false;
    if ( LanMonitor::connection.Size () <= 1 ) return reply.Fail ( "nothing_to_drop", "your connection is only the system you entered at" );
    if ( !OpenView ( reply ) ) return false;
    if ( !Click ( "lan_cancel" ) ) return reply.Fail ( "not_ready", "the LAN view has no Reset button" );
    LanComputer *still = TheLan ( reply );
    if ( !still ) return false;
    StateInto ( still, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "lan.reset", Cmd_Reset, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The LAN view's Reset: back to the system you entered at, its screen shown" );

// ---- lan.tool ----

bool Cmd_Tool ( const RiJson &args, RiCmdReply &reply )
{
    std::string title = args.GetString ( "title", "" );
    bool scan = title == "LAN_Scan";
    if ( !scan && title != "LAN_Probe" && title != "LAN_Spoof" && title != "LAN_Force" )
        return reply.Fail ( "wrong_tool", "title is LAN_Scan, LAN_Probe, LAN_Spoof or LAN_Force" );
    if ( !scan && !args.Has ( "system" ) ) return reply.Fail ( "bad_args", title + " needs a system to aim at" );
    LanComputer *lan = TheLan ( reply );
    if ( !lan ) return false;
    int index = args.GetInt ( "system", -1 );
    if ( !scan && !KnownSystem ( lan, index, reply ) ) return false;
    if ( !OpenView ( reply ) ) return false;

    float ran = 0;
    int pid = -1;
    RiRunResult rr = RiAgentRunSoftware ( title, (float) args.GetInt ( "version", 0 ), ran, &pid );
    if ( rr == RI_RUN_NOT_OWNED )   return reply.Fail ( "not_owned", "you do not own " + title );
    if ( rr == RI_RUN_NOT_PROGRAM ) return reply.Fail ( "not_program", title + " is not a program" );
    if ( rr != RI_RUN_OK || pid < 0 ) return reply.Fail ( "refused", "the task manager did not start " + title );
    // The LAN tools only work while their window is shown; without the HUD's task manager (the Godot
    // front end) a new task has none.
    TaskWrapper *w = SvbGetTaskWrapper ( pid );
    if ( w && w->task && !w->task->IsInterfaceVisible () ) SvbShowTask ( pid );
    w = SvbGetTaskWrapper ( pid );
    if ( !w || !w->task || !w->task->IsInterfaceVisible () ) {
        if ( w ) SvbRemoveTask ( pid );
        return reply.Fail ( "not_ready", title + " could not open its window" );
    }
    if ( scan ) {
        char go [64];
        snprintf ( go, sizeof ( go ), "lanscan_title %d", pid );     // its Go button
        if ( !Click ( go ) ) { SvbRemoveTask ( pid ); return reply.Fail ( "not_ready", "LAN_Scan has no Go button" ); }
    }
    else if ( !ClickSystem ( index, reply ) ) {                     // the new task is the target program: the click aims it
        SvbRemoveTask ( pid );
        return false;
    }
    if ( !SvbGetTaskWrapper ( pid ) ) return reply.Fail ( "refused", title + " stopped at once" );
    reply.result.Set ( "pid", RiJson::Num ( pid ) ).Set ( "title", RiJson::Str ( title ) ).Set ( "version", RiJson::Num ( ran ) )
                .Set ( "system", RiJson::Num ( scan ? -1 : index ) );
    return true;
}
RI_REGISTER_COMMAND ( "lan.tool", Cmd_Tool, "title:string,version:number?,system:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Start an owned LAN tool and aim it as clicking does: LAN_Probe / LAN_Spoof / LAN_Force at a system, LAN_Scan over the LAN (its Go); see lan.state for what it finds" );

}   // namespace
