// ReImagined: the local IRC screen (IRCInterface, "INTERNET RELAY CHAT") as commands
// (docs/reimagined/COMMANDS.md). The Godot IRC app (godot/project/apps/irc) shows it.
//   irc.state       installed (HUD_IRC-Client), connected, the server / port / channel / nick / real name,
//                   the user list and the chat lines (IRCInterface::users and ::buffer)
//   irc.connect     type the server, port, channel, nickname and real name into the screen's boxes and
//                   press its Connect button (IRCInterface::ConnectClick)
//   irc.disconnect  press the same button while connected
//   irc.send        type a line into the screen's input box and press Post (IRCInterface::PostClick:
//                   "/action ..." and "/nick ..." work as on the screen)
// The IRC panel opens for a click if it is not open and is closed again afterwards (the chat stays
// connected; the screen only shows it). Incoming lines arrive on irclib's thread and are handed to the
// game in CCrossThreadsMessagingDevice::ProcessMessages, which IRCInterface::Update calls while the
// panel is open; irc.state calls it too, so the chat moves on while the panel is closed (Godot).
// Smoke mode "cmdirc" (a loopback IRC server; no internet needed).

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>

#include "eclipse.h"

#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/localinterface/irc_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/gateway.h"

#include "CrossThreadsMessagingDevice.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/localization/localization.h"

#include "mmgr.h"

namespace {

std::string Str ( const char *s ) { return s ? s : ""; }

Player *ThePlayer () { return RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL; }

bool Installed ( Player *p ) { return p && p->gateway.HasHUDUpgrade ( HUDUPGRADE_IRCCLIENT ); }

bool Near ( float a, float b ) { return a - b < 0.01f && b - a < 0.01f; }

// The kind of line, from the colour IRCInterface::AddText was given (COLOUR_* in irc_interface.cpp).
const char *LineKind ( UplinkIRCMessage *m )
{
    float r = m->red, g = m->green, b = m->blue;
    if ( Near ( r, 1.0f ) && Near ( g, 1.0f ) && Near ( b, 1.0f ) ) return "text";
    if ( Near ( r, 1.0f ) && Near ( g, 0.7f ) && Near ( b, 0.8f ) ) return "action";
    if ( Near ( r, 0.6f ) && Near ( g, 1.0f ) && Near ( b, 0.6f ) ) return "joinpart";
    if ( Near ( r, 1.0f ) && Near ( g, 0.8f ) && Near ( b, 0.7f ) ) return "topic";
    if ( Near ( r, 0.7f ) && Near ( g, 0.8f ) && Near ( b, 1.0f ) ) return "motd";
    if ( Near ( r, 1.0f ) && Near ( g, 0.8f ) && Near ( b, 0.8f ) ) return "mode";
    return "info";
}

// The screen's boxes as Create fills them.
struct Fields { std::string server, port, channel, nick, realname; };

Fields Defaults ( Player *p )
{
    Fields f;
    f.server = "irc.uplinkcorp.net";
    f.port = "6667";
    f.channel = Str ( UT ( "localint.irc.uplink", "#Uplink" ) );
    f.nick = p ? Str ( p->handle.c_str () ) : "";
    f.realname = Str ( UT ( "localint.irc.uplink_agent", "Uplink Agent" ) );
    return f;
}

void SetCaption ( const char *name, const std::string &text )
{
    Button *b = EclGetButton ( (char *) name );
    if ( b ) { b->SetCaption ( text.c_str () ); EclDirtyButton ( (char *) name ); }
}

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

// Opens the IRC panel (the HUD's IRC button) and closes it again when it goes out of scope.
struct Panel
{
    LocalInterface *li;
    int before;
    bool ok;
    Panel () : li ( NULL ), before ( SCREEN_NONE ), ok ( false )
    {
        li = game->GetInterface ()->GetLocalInterface ();
        if ( !li || !li->GetHUD () || !li->GetHUD ()->IsVisible () ) return;
        before = li->InScreen ();
        if ( before != SCREEN_IRC ) li->RunScreen ( SCREEN_IRC );
        ok = li->InScreen () == SCREEN_IRC;
    }
    ~Panel () { if ( li && before != SCREEN_IRC && li->InScreen () == SCREEN_IRC ) li->RunScreen ( before ); }
};

bool Cmd_IrcState ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    CCrossThreadsMessagingDevice::ProcessMessages ();           // what IRCInterface::Update does each frame

    Fields f = Defaults ( p );
    bool connected = IRCInterface::connected && IRCInterface::cIrcSession;
    if ( connected ) {
        const CIrcSessionInfo &info = IRCInterface::cIrcSession->GetInfo ();
        f.server = info.sServer;
        char port [16];
        snprintf ( port, sizeof ( port ), "%u", info.iPort );
        f.port = port;
        f.channel = IRCInterface::channelName;
        f.nick = info.sNick;
        f.realname = info.sFullName;
    }
    RiJson users = RiJson::Array ();
    for ( int i = 0; i < IRCInterface::users.Size (); ++i ) {
        UplinkIRCUser *u = IRCInterface::users.ValidIndex ( i ) ? IRCInterface::users.GetData ( i ) : NULL;
        if ( u ) users.Push ( RiJson::Object ().Set ( "name", RiJson::Str ( Str ( u->name ) ) ).Set ( "op", RiJson::Bool ( u->status == 1 ) ) );
    }
    RiJson lines = RiJson::Array ();
    for ( int i = 0; i < IRCInterface::buffer.Size (); ++i ) {
        UplinkIRCMessage *m = IRCInterface::buffer.ValidIndex ( i ) ? IRCInterface::buffer.GetData ( i ) : NULL;
        if ( m ) lines.Push ( RiJson::Object ().Set ( "user", RiJson::Str ( Str ( m->user ) ) ).Set ( "text", RiJson::Str ( Str ( m->text ) ) )
                                               .Set ( "kind", RiJson::Str ( LineKind ( m ) ) ) );
    }
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();
    reply.result.Set ( "installed", RiJson::Bool ( Installed ( p ) ) )
                .Set ( "connected", RiJson::Bool ( connected ) )
                .Set ( "online", RiJson::Bool ( connected && (bool) *IRCInterface::cIrcSession ) )     // the socket is still open
                .Set ( "server", RiJson::Str ( f.server ) ).Set ( "port", RiJson::Num ( atoi ( f.port.c_str () ) ) )
                .Set ( "channel", RiJson::Str ( f.channel ) ).Set ( "nick", RiJson::Str ( f.nick ) ).Set ( "realname", RiJson::Str ( f.realname ) )
                .Set ( "screen_open", RiJson::Bool ( li && li->InScreen () == SCREEN_IRC ) )
                .Set ( "users", users ).Set ( "lines", lines );
    return true;
}

bool Cmd_IrcConnect ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    if ( !Installed ( p ) ) return reply.Fail ( "not_installed", "the HUD_IRC-Client upgrade is not installed" );
    if ( IRCInterface::connected ) return reply.Fail ( "already_connected", "already connected to IRC (irc.disconnect first)" );
    int port = args.GetInt ( "port", 6667 );
    if ( port <= 0 || port > 65535 ) return reply.Fail ( "bad_args", "port must be 1..65535" );
    Fields f = Defaults ( p );
    f.server = args.GetString ( "server", f.server.c_str () );
    f.channel = args.GetString ( "channel", f.channel.c_str () );
    f.nick = args.GetString ( "nick", f.nick.c_str () );
    f.realname = args.GetString ( "realname", f.realname.c_str () );
    if ( f.server.empty () || f.channel.empty () || f.nick.empty () ) return reply.Fail ( "bad_args", "server, channel and nick must not be empty" );
    char portText [16];
    snprintf ( portText, sizeof ( portText ), "%d", port );

    Panel panel;
    if ( !panel.ok ) return reply.Fail ( "not_ready", "the HUD is not shown" );
    SetCaption ( "irc_server", f.server );
    SetCaption ( "irc_port", portText );
    SetCaption ( "irc_channel", f.channel );
    SetCaption ( "irc_nickname", f.nick );
    SetCaption ( "irc_fullname", f.realname );
    if ( !Click ( "irc_connect" ) ) return reply.Fail ( "not_ready", "the IRC screen has no Connect button" );
    if ( !IRCInterface::connected ) return reply.Fail ( "connect_failed", "could not connect to " + f.server + ":" + portText );
    reply.result.Set ( "connected", RiJson::Bool ( true ) ).Set ( "server", RiJson::Str ( f.server ) ).Set ( "port", RiJson::Num ( port ) )
                .Set ( "channel", RiJson::Str ( f.channel ) ).Set ( "nick", RiJson::Str ( f.nick ) );
    return true;
}

bool Cmd_IrcDisconnect ( const RiJson &, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    if ( !IRCInterface::connected ) return reply.Fail ( "not_connected", "not connected to IRC" );
    Panel panel;
    if ( !panel.ok ) return reply.Fail ( "not_ready", "the HUD is not shown" );
    if ( !Click ( "irc_connect" ) ) return reply.Fail ( "not_ready", "the IRC screen has no Disconnect button" );
    reply.result.Set ( "connected", RiJson::Bool ( IRCInterface::connected ) );
    return true;
}

bool Cmd_IrcSend ( const RiJson &args, RiCmdReply &reply )
{
    Player *p = ThePlayer ();
    if ( !p ) return reply.Fail ( "no_game", "no agent" );
    std::string text = args.GetString ( "text", "" );
    if ( text.empty () ) return reply.Fail ( "bad_args", "text must not be empty" );
    if ( text.size () > 400 ) text.resize ( 400 );          // PostClick builds a 512-byte IRC line
    if ( !IRCInterface::connected || !IRCInterface::cIrcSession ) return reply.Fail ( "not_connected", "not connected to IRC (irc.connect)" );
    Panel panel;
    if ( !panel.ok ) return reply.Fail ( "not_ready", "the HUD is not shown" );
    if ( !EclGetButton ( (char *) "irc_inputbox" ) ) return reply.Fail ( "not_ready", "the IRC screen has no input box" );
    SetCaption ( "irc_inputbox", " " + text );              // the box keeps a leading blank; PostClick skips it
    Click ( "irc_postbutton" );
    reply.result.Set ( "sent", RiJson::Str ( text ) );
    return true;
}

}   // namespace

RI_REGISTER_COMMAND ( "irc.state", Cmd_IrcState, "", RI_CMD_NEEDS_GAME,
                      "The IRC screen: installed, connected, online, server, port, channel, nick, realname, screen_open, users [{name, op}], lines [{user, text, kind}]" );
RI_REGISTER_COMMAND ( "irc.connect", Cmd_IrcConnect, "server:string?,port:int?,channel:string?,nick:string?,realname:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Fill the IRC screen's boxes (defaults as the screen shows them) and press Connect" );
RI_REGISTER_COMMAND ( "irc.disconnect", Cmd_IrcDisconnect, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press the IRC screen's Disconnect button" );
RI_REGISTER_COMMAND ( "irc.send", Cmd_IrcSend, "text:string", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Type a line into the IRC screen's input box and press Post (/action and /nick as on the screen)" );
