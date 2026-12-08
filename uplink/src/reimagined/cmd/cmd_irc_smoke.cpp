// ReImagined: smoke mode "cmdirc" for irc.state / irc.connect / irc.send / irc.disconnect (cmd_irc.cpp,
// docs/reimagined/COMMANDS.md). No internet: a tiny IRC server on 127.0.0.1 (a thread here, built on
// irclib's own Socket class so it works on Windows and Linux) welcomes the agent, answers the JOIN with
// a names list (an op and a user) and a line from that user, and records what the client sends.
// Checks the user list and the line through irc.state, that irc.send reaches the server as a PRIVMSG
// to the channel, that irc.disconnect sends QUIT, and the refusals (not_installed, not_connected,
// bad_args, connect_failed, already_connected). Every click goes through the IRC screen's buttons; the
// panel is closed again after each.

#include <stdio.h>
#include <string.h>
#include <atomic>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "game/game.h"
#include "interface/interface.h"
#include "interface/localinterface/localinterface.h"
#include "interface/localinterface/irc_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/computer/gateway.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

const char *CHANNEL = "#ri-smoke";
const char *NICK = "rismoke";
const char *HELLO = "hello agent, this is the smoke test";
const char *REPLY = "hi from the smoke test";

// ---- the loopback IRC server ----

struct FakeServer
{
    Socket listener;
    int port;
    std::mutex mu;
    std::vector<std::string> got;       // lines received from the client
    std::atomic<bool> finished;
    FakeServer () : port ( 0 ), finished ( false ) {}

    void Record ( const std::string &line ) { std::lock_guard<std::mutex> lock ( mu ); got.push_back ( line ); }
    bool Got ( const std::string &prefix )
    {
        std::lock_guard<std::mutex> lock ( mu );
        for ( size_t i = 0; i < got.size (); ++i ) if ( got [i].compare ( 0, prefix.size (), prefix ) == 0 ) return true;
        return false;
    }
    std::string All ()
    {
        std::lock_guard<std::mutex> lock ( mu );
        std::string s;
        for ( size_t i = 0; i < got.size (); ++i ) s += got [i] + " | ";
        return s.substr ( 0, 600 );
    }

    bool Start ()
    {
        for ( int p = 46667; p < 46767; ++p ) {
            if ( !listener.Create () ) return false;
            if ( listener.Bind ( InetAddr ( "127.0.0.1", (WORD) p ) ) && listener.Listen () ) { port = p; return true; }
            listener.Close ();
        }
        return false;
    }

    static void Send ( Socket &c, const std::string &s ) { c.Send ( (const unsigned char *) s.c_str (), (int) s.size () ); }

    void Serve ()
    {
        InetAddr from;
        Socket c = listener.Accept ( from );
        if ( !c ) { finished = true; return; }
        std::string buf, nick = NICK;
        char tmp [1024];
        bool quit = false;
        while ( !quit ) {
            int n = c.Receive ( (unsigned char *) tmp, (int) sizeof ( tmp ) );
            if ( n <= 0 ) break;
            buf.append ( tmp, n );
            size_t e;
            while ( !quit && ( e = buf.find ( '\n' ) ) != std::string::npos ) {
                std::string line = buf.substr ( 0, e );
                buf.erase ( 0, e + 1 );
                if ( !line.empty () && line [line.size () - 1] == '\r' ) line.erase ( line.size () - 1 );
                std::string cmd = line.substr ( 0, line.find ( ' ' ) );
                for ( size_t k = 0; k < cmd.size (); ++k ) if ( cmd [k] >= 'a' && cmd [k] <= 'z' ) cmd [k] = (char) ( cmd [k] - 'a' + 'A' );
                std::string rest = line.size () > cmd.size () ? line.substr ( cmd.size () + 1 ) : "";
                Record ( cmd + " " + rest );
                if ( cmd == "NICK" ) nick = rest;
                else if ( cmd == "USER" ) Send ( c, ":ri.smoke 001 " + nick + " :Welcome to the smoke test\r\n" );
                else if ( cmd == "JOIN" ) {
                    std::string chan = rest.empty () || rest [0] != ':' ? rest : rest.substr ( 1 );
                    Send ( c, ":" + nick + "!agent@smoke JOIN :" + chan + "\r\n" );
                    Send ( c, ":ri.smoke 353 " + nick + " = " + chan + " :" + nick + " @riop rialice\r\n" );
                    Send ( c, ":ri.smoke 366 " + nick + " " + chan + " :End of /NAMES list.\r\n" );
                    Send ( c, ":rialice!alice@smoke PRIVMSG " + chan + " :" + HELLO + "\r\n" );
                }
                else if ( cmd == "QUIT" ) quit = true;
            }
        }
        c.Close ();
        listener.Close ();
        finished = true;
    }
};

WinsockInit *s_winsock = NULL;
FakeServer *s_server = NULL;         // left allocated: its detached thread may outlive a failed run
int s_phase = 0, s_wait = 0;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ).substr ( 0, 900 ); }

bool HasUser ( const RiJson &st, const char *name, bool op )
{
    const RiJson *u = st.Get ( "result" ) ? st.Get ( "result" )->Get ( "users" ) : NULL;
    for ( size_t i = 0; u && i < u->items.size (); ++i )
        if ( u->items [i].GetString ( "name", "" ) == name && u->items [i].GetBool ( "op", !op ) == op ) return true;
    return false;
}

bool HasLine ( const RiJson &st, const char *user, const char *text )
{
    const RiJson *l = st.Get ( "result" ) ? st.Get ( "result" )->Get ( "lines" ) : NULL;
    for ( size_t i = 0; l && i < l->items.size (); ++i )
        if ( ( !user || l->items [i].GetString ( "user", "" ) == user ) && l->items [i].GetString ( "text", "" ).find ( text ) != std::string::npos ) return true;
    return false;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    LocalInterface *li = game->GetInterface ()->GetLocalInterface ();

    switch ( s_phase ) {
    case 0: {
        if ( !p->gateway.HasHUDUpgrade ( HUDUPGRADE_IRCCLIENT ) ) {
            RiJson ni = Run ( "irc.state" );
            FAILIF ( !ni.GetBool ( "ok", false ) || ni.Get ( "result" )->GetBool ( "installed", true ), "irc.state without the upgrade: %s", W ( ni ).c_str () );
            FAILIF ( Code ( Run ( "irc.connect" ) ) != "not_installed", "irc.connect without the upgrade not refused" );
            p->gateway.GiveHUDUpgrade ( HUDUPGRADE_IRCCLIENT );
        }
        RiJson st = Run ( "irc.state" );
        FAILIF ( !st.GetBool ( "ok", false ) || st.Get ( "result" )->GetBool ( "connected", true ) || !st.Get ( "result" )->GetBool ( "installed", false )
                 || st.Get ( "result" )->GetString ( "nick", "" ) != p->handle.c_str () || st.Get ( "result" )->GetInt ( "port", 0 ) != 6667,
                 "irc.state idle: %s", W ( st ).c_str () );
        FAILIF ( Code ( Run ( "irc.send", RiJson::Object ().Set ( "text", RiJson::Str ( "x" ) ) ) ) != "not_connected", "irc.send while offline not refused" );
        FAILIF ( Code ( Run ( "irc.send", RiJson::Object ().Set ( "text", RiJson::Str ( "" ) ) ) ) != "bad_args", "irc.send of nothing not refused" );
        FAILIF ( Code ( Run ( "irc.disconnect" ) ) != "not_connected", "irc.disconnect while offline not refused" );
        FAILIF ( Code ( Run ( "irc.connect", RiJson::Object ().Set ( "port", RiJson::Num ( 0 ) ) ) ) != "bad_args", "irc.connect port 0 not refused" );

        s_winsock = new WinsockInit ();
        s_server = new FakeServer ();
        FAILIF ( !s_server->Start (), "no free loopback port for the IRC server" );
        // nothing listens on the port above ours: the screen's Connect fails
        RiJson bad = Run ( "irc.connect", RiJson::Object ().Set ( "server", RiJson::Str ( "127.0.0.1" ) ).Set ( "port", RiJson::Num ( 46900 ) ) );
        FAILIF ( Code ( bad ) != "connect_failed", "irc.connect to a closed port: %s", W ( bad ).c_str () );

        std::thread ( &FakeServer::Serve, s_server ).detach ();
        int before = li->InScreen ();
        RiJson c = Run ( "irc.connect", RiJson::Object ().Set ( "server", RiJson::Str ( "127.0.0.1" ) ).Set ( "port", RiJson::Num ( s_server->port ) )
                                                         .Set ( "channel", RiJson::Str ( CHANNEL ) ).Set ( "nick", RiJson::Str ( NICK ) ) );
        FAILIF ( !c.GetBool ( "ok", false ) || !c.Get ( "result" )->GetBool ( "connected", false ), "irc.connect: %s", W ( c ).c_str () );
        FAILIF ( li->InScreen () != before, "the IRC panel was left open" );
        FAILIF ( Code ( Run ( "irc.connect" ) ) != "already_connected", "a second irc.connect not refused" );
        s_phase = 1; s_wait = 0;
        return 300;
    }
    case 1: {                       // welcomed, joined, names and the user's line arrive
        RiJson st = Run ( "irc.state" );
        bool ready = HasUser ( st, "riop", true ) && HasUser ( st, "rialice", false ) && HasLine ( st, "rialice", HELLO );
        if ( !ready ) { FAILIF ( ++s_wait > 40, "no names / line after 12 s: %s (server got: %s)", W ( st ).c_str (), s_server->All ().c_str () ); return 300; }
        FAILIF ( !s_server->Got ( "NICK " + std::string ( NICK ) ) || !s_server->Got ( "JOIN" ), "server got: %s", s_server->All ().c_str () );
        FAILIF ( st.Get ( "result" )->GetString ( "channel", "" ) != CHANNEL || st.Get ( "result" )->GetString ( "nick", "" ) != NICK
                 || st.Get ( "result" )->GetString ( "server", "" ) != "127.0.0.1" || !st.Get ( "result" )->GetBool ( "online", false ),
                 "irc.state connected: %s", W ( st ).c_str () );
        RiJson s = Run ( "irc.send", RiJson::Object ().Set ( "text", RiJson::Str ( REPLY ) ) );
        FAILIF ( !s.GetBool ( "ok", false ), "irc.send: %s", W ( s ).c_str () );
        s_phase = 2; s_wait = 0;
        return 300;
    }
    case 2: {                       // the server has the PRIVMSG; the chat shows our line
        std::string want = "PRIVMSG " + std::string ( CHANNEL ) + " :" + REPLY;
        RiJson st = Run ( "irc.state" );
        if ( !s_server->Got ( want ) || !HasLine ( st, NULL, REPLY ) ) {
            FAILIF ( ++s_wait > 40, "irc.send not seen (server got: %s) state %s", s_server->All ().c_str (), W ( st ).c_str () );
            return 300;
        }
        RiJson d = Run ( "irc.disconnect" );
        FAILIF ( !d.GetBool ( "ok", false ) || d.Get ( "result" )->GetBool ( "connected", true ), "irc.disconnect: %s", W ( d ).c_str () );
        s_phase = 3; s_wait = 0;
        return 300;
    }
    default: {
        if ( !s_server->finished ) { FAILIF ( ++s_wait > 40, "the server never got QUIT: %s", s_server->All ().c_str () ); return 300; }
        FAILIF ( !s_server->Got ( "QUIT" ), "no QUIT: %s", s_server->All ().c_str () );
        RiJson st = Run ( "irc.state" );
        FAILIF ( st.Get ( "result" )->GetBool ( "connected", true ) || !st.Get ( "result" )->Get ( "users" )->items.empty (), "irc.state after disconnect: %s", W ( st ).c_str () );
        RiSmokeLog ( "cmdirc: chatted on %s through the IRC screen (loopback port %d)", CHANNEL, s_server->port );
        return 0;
    }
    }
}

const RiSmokeMode kMode = { "cmdirc", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
