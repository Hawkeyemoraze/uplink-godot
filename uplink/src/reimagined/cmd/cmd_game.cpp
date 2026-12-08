// ReImagined: the game side of the sim/UI command layer (docs/reimagined/COMMANDS.md).
//   - installs the "is an agent logged in" check and the event date stamp
//   - the session watcher: diffs a few facts every frame (and before every event read)
//     and emits typed events for what changed
//   - commands game.state and events.since
//   - text bot commands "cmd", "cmds" and "events", so the bot drives the same layer
//   - smoke mode "commands"

#include <stdio.h>
#include <stdlib.h>
#include <string>
#include <vector>
#include <algorithm>

#include "app/app.h"
#include "app/globals.h"
#include "app/globals_defines.h"
#include "mainmenu/mainmenu.h"
#include "game/game.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/connection.h"
#include "world/vlocation.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/company/mission.h"
#include "world/computer/gateway.h"
#include "world/generator/plotgenerator.h"
#include "game/gameobituary.h"

#include "reimagined/bot/bot.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/events.h"
#include "reimagined/cheats/cheats.h"
#include "reimagined/core/hooks.h"
#include "reimagined/core/saveext.h"
#include "reimagined/localization/localization.h"
#include "reimagined/saveslots/profile.h"
#include "reimagined/smoketest/smoketest.h"

#include "mmgr.h"

// Game::GetWorld asserts while there is no world (at the login menu before the first game).
struct GameWorldPeek : Game
{
    static World *Of ( Game *g ) { return g ? g->*( &GameWorldPeek::world ) : NULL; }
    static GameObituary *Obituary ( Game *g ) { return g ? g->*( &GameWorldPeek::gob ) : NULL; }
};

bool RiCmdInSession ()
{
    if ( !game || !GameWorldPeek::Of ( game ) ) return false;
    if ( game->IsRunning () ) return true;
    // paused: in the game (HUD pause) or logged out (the game pauses and shows the menu)
    return game->GameSpeed () == GAMESPEED_PAUSED && app && app->GetMainMenu () && !app->GetMainMenu ()->IsVisible ();
}

namespace {

// NULL unless an agent is logged in. Never asserts: the command layer is asked at any time,
// also halfway through a load, when the world exists but has no player yet.
Player *ThePlayer ()
{
    if ( !RiCmdInSession () ) return NULL;
    BTree <Person *> *node = game->GetWorld ()->people.LookupTree ( "PLAYER" );
    return node && node->data ? (Player *) node->data : NULL;
}

bool GameRunning () { return ThePlayer () != NULL; }

std::string Str ( const char *s ) { return s ? s : ""; }

void Stamp ( RiJson &event )
{
    if ( GameRunning () ) event.Set ( "date", RiJson::Str ( Str ( game->GetWorld ()->date.GetLongString () ) ) );
}

// ---- facts shared by game.state and the watcher ----

struct Facts
{
    bool running;
    std::string handle, ip, computer, company, screenTitle, screenSubtitle;
    int balance, rating, messages, missions, screen, traceProgress, traceSize, day;
    std::vector<std::string> missionKeys;   // one per mission: a story mission can replace another in one tick
    bool connected, tracing, atGateway;     // atGateway: the remote host is the agent's own gateway
    Facts () : running ( false ), balance ( 0 ), rating ( 0 ), messages ( 0 ), missions ( 0 ), screen ( -1 ),
               traceProgress ( 0 ), traceSize ( 0 ), day ( -1 ), connected ( false ), tracing ( false ), atGateway ( false ) {}
};

Facts Read ()
{
    Facts f;
    Player *p = ThePlayer ();
    if ( !p ) return f;
    f.running = true;
    f.handle = Str ( p->handle );
    f.balance = p->GetBalance ();
    f.rating = p->rating.uplinkrating;
    f.messages = p->messages.Size ();
    f.missions = p->missions.Size ();
    for ( int i = 0; i < f.missions; ++i ) {
        Mission *m = p->missions.ValidIndex ( i ) ? p->missions.GetData ( i ) : NULL;
        char pay [32];
        snprintf ( pay, sizeof ( pay ), "|%d|", m ? m->payment : 0 );
        f.missionKeys.push_back ( m ? m->employer.str () + pay + m->description.str () : std::string () );
    }
    f.day = game->GetWorld ()->date.GetDay () + 31 * ( game->GetWorld ()->date.GetMonth () + 12 * game->GetWorld ()->date.GetYear () );
    f.ip = Str ( p->remotehost );
    f.atGateway = f.ip == Str ( p->localhost );
    Connection *c = p->GetConnection ();
    if ( c ) {
        f.connected = c->Connected ();
        f.tracing = c->TraceInProgress ();
        f.traceProgress = c->traceprogress;
        f.traceSize = c->GetSize ();
    }
    VLocation *loc = p->GetRemoteHost ();
    Computer *comp = loc ? loc->GetComputer () : NULL;
    if ( comp ) { f.computer = Str ( comp->name ); f.company = Str ( comp->companyname ); }
    if ( game->GetInterface () ) {
        RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
        if ( ri ) {
            f.screen = ri->currentscreenindex;
            ComputerScreen *cs = comp ? comp->GetComputerScreen ( f.screen ) : NULL;
            if ( cs ) { f.screenTitle = Str ( cs->maintitle ); f.screenSubtitle = Str ( cs->subtitle ); }
        }
    }
    return f;
}

RiJson MessageJson ( Player *p, int i )
{
    RiJson j = RiJson::Object ();
    Message *m = p->messages.ValidIndex ( i ) ? p->messages.GetData ( i ) : NULL;
    j.Set ( "index", RiJson::Num ( i ) );
    if ( m ) j.Set ( "from", RiJson::Str ( Str ( m->from ) ) ).Set ( "subject", RiJson::Str ( Str ( m->GetSubject () ) ) );
    return j;
}

RiJson MissionJson ( Player *p, int i )
{
    RiJson j = RiJson::Object ();
    Mission *m = p->missions.ValidIndex ( i ) ? p->missions.GetData ( i ) : NULL;
    j.Set ( "index", RiJson::Num ( i ) );
    if ( m ) j.Set ( "employer", RiJson::Str ( Str ( m->employer ) ) ).Set ( "pay", RiJson::Num ( m->payment ) )
              .Set ( "description", RiJson::Str ( Str ( m->description ) ) );
    return j;
}

// ---- game over ----

// When the session that just ended was lost (disavowed, arrested, gateway seized or destroyed, a
// story ending), the game.over event for it: reason, title, text (the obituary line), message
// (what the classic end screen says) and soft (normal mode: the last save is still on file).
// False for a log out, a new game or a load. Called by the watcher at the moment the session ends:
// either in the frame Game::GameOver ran (speed GAMEOVER) or after App::Update has paused the game
// and put the end screen up (gateway nuked).
bool GameOverEvent ( RiJson &ev )
{
    if ( !game || !GameWorldPeek::Of ( game ) ) return false;
    World *w = GameWorldPeek::Of ( game );
    BTree <Person *> *node = w->people.LookupTree ( "PLAYER" );
    Player *pl = node && node->data ? (Player *) node->data : NULL;
    int scr = app && app->GetMainMenu () ? app->GetMainMenu ()->InScreen () : MAINMENU_UNKNOWN;
    bool nuked = pl && pl->gateway.nuked;
    bool over = game->GameSpeed () == GAMESPEED_GAMEOVER || nuked
             || scr == MAINMENU_DISAVOWED || scr == MAINMENU_CONNECTIONLOST || scr == MAINMENU_DEMOGAMEOVER
             || scr == MAINMENU_REVELATIONWON || scr == MAINMENU_REVELATIONLOST || scr == MAINMENU_WAREZGAMEOVER;
    if ( !over ) return false;
    GameObituary *gob = GameWorldPeek::Obituary ( game );
    std::string text = gob && !nuked ? Str ( gob->GameOverReason () ) : "";
    std::string reason, title, message;
    bool soft = false;
    if ( nuked ) {
        reason = "gateway_lost";
        title = UT ( "reimagined.cmd.gameover.gateway_lost_title", "Connection to Gateway lost" );
        message = UT ( "reimagined.cmd.gameover.gateway_lost", "Your gateway has been destroyed. Without it there is no way back into the Uplink network: this agent is gone." );
    }
    else if ( gob && gob->demogameover ) {
        reason = "demo";
        title = UT ( "reimagined.cmd.gameover.demo_title", "Demo over" );
    }
    else if ( gob && gob->warezgameover ) {
        reason = "warez";
        title = UT ( "reimagined.cmd.gameover.warez_title", "Game over" );
    }
    else if ( w->plotgenerator.revelation_releaseuncontrolled ) {
        reason = "revelation_released";
        title = UT ( "reimagined.cmd.gameover.revelation_released_title", "Revelation is loose" );
        message = UT ( "reimagined.cmd.gameover.revelation_released", "The Revelation virus spread out of control and took the Internet down with it." );
    }
    else if ( w->plotgenerator.revelation_releasefailed ) {
        reason = "revelation_failed";
        title = UT ( "reimagined.cmd.gameover.revelation_failed_title", "Revelation failed" );
        message = UT ( "reimagined.cmd.gameover.revelation_failed", "Revelation did not reach critical mass in time. Andromeda's plan has failed." );
    }
    else {
        reason = "disavowed";
        title = UT ( "reimagined.cmd.gameover.disavowed_title", "Disavowed by Uplink" );
        message = UT ( "reimagined.cmd.gameover.disavowed", "Uplink Corporation has been told that you were caught hacking. They have disavowed all knowledge "
                                                         "of your actions and struck you off the active agents list. Your gateway and accounts have been seized." );
        soft = RiDeathIsSoft ();
        if ( soft ) message += UT ( "reimagined.cmd.gameover.disavowed_soft", "\n\nYour last saved game is still on record: Continue resumes from it." );
    }
    ev = RiJson::Object ().Set ( "reason", RiJson::Str ( reason ) ).Set ( "title", RiJson::Str ( title ) ).Set ( "text", RiJson::Str ( text ) )
                          .Set ( "message", RiJson::Str ( message ) ).Set ( "soft", RiJson::Bool ( soft ) )
                          .Set ( "handle", RiJson::Str ( pl ? Str ( pl->handle ) : std::string () ) );
    return true;
}

// ---- the watcher ----

Facts s_last;
bool s_haveLast = false;

void Watch ()
{
    Facts now = Read ();
    if ( !s_haveLast ) { s_last = Facts (); s_haveLast = true; }
    Facts &was = s_last;

    if ( now.running != was.running || ( now.running && now.handle != was.handle ) ) {
        RiJson over;
        if ( was.running && !now.running && GameOverEvent ( over ) ) RiEventEmit ( "game.over", over );   // before session.ended
        if ( was.running ) RiEventEmit ( "session.ended", RiJson::Object ().Set ( "handle", RiJson::Str ( was.handle ) ) );
        if ( now.running ) RiEventEmit ( "session.started", RiJson::Object ().Set ( "handle", RiJson::Str ( now.handle ) ) );
        if ( !now.running ) { s_last = now; return; }
        // A new session: what it already holds (saved mail, missions) is state, not news. Its
        // balance is reported once; screen and connection are reported as changes below.
        was = Facts ();
        was.running = true; was.handle = now.handle;
        was.balance = now.balance; was.rating = now.rating; was.messages = now.messages; was.missions = now.missions; was.missionKeys = now.missionKeys; was.day = now.day;
        RiEventEmit ( "agent.balance", RiJson::Object ().Set ( "balance", RiJson::Num ( now.balance ) ).Set ( "change", RiJson::Num ( 0 ) ) );
    }
    if ( !now.running ) { s_last = now; return; }

    Player *p = ThePlayer ();
    if ( now.balance != was.balance )
        RiEventEmit ( "agent.balance", RiJson::Object ().Set ( "balance", RiJson::Num ( now.balance ) ).Set ( "change", RiJson::Num ( now.balance - was.balance ) ) );
    if ( now.rating != was.rating )
        RiEventEmit ( "agent.rating", RiJson::Object ().Set ( "rating", RiJson::Num ( now.rating ) ).Set ( "change", RiJson::Num ( now.rating - was.rating ) ) );
    if ( now.messages > was.messages )
        for ( int i = was.messages; i < now.messages; ++i ) RiEventEmit ( "message.received", MessageJson ( p, i ) );
    else if ( now.messages < was.messages )
        RiEventEmit ( "message.removed", RiJson::Object ().Set ( "count", RiJson::Num ( now.messages ) ) );
    // By content, not count: the story removes a finished contract and gives the next one in the
    // same tick, which leaves the count unchanged.
    // Two contracts can look the same, so count copies: the last n copies of a key are new.
    bool removed = false;
    for ( size_t i = 0; i < was.missionKeys.size (); ++i )
        if ( std::count ( now.missionKeys.begin (), now.missionKeys.end (), was.missionKeys [i] ) <
             std::count ( was.missionKeys.begin (), was.missionKeys.end (), was.missionKeys [i] ) ) removed = true;
    if ( removed )
        RiEventEmit ( "mission.removed", RiJson::Object ().Set ( "count", RiJson::Num ( now.missions ) ) );
    for ( int i = 0; i < now.missions; ++i ) {
        const std::string &k = now.missionKeys [i];
        long before = (long) std::count ( was.missionKeys.begin (), was.missionKeys.end (), k );
        long upto = (long) std::count ( now.missionKeys.begin (), now.missionKeys.begin () + i + 1, k );
        if ( upto > before ) RiEventEmit ( "mission.added", MissionJson ( p, i ) );
    }
    if ( now.ip != was.ip || now.connected != was.connected )
        RiEventEmit ( "connection.changed", RiJson::Object ().Set ( "ip", RiJson::Str ( now.ip ) ).Set ( "computer", RiJson::Str ( now.computer ) )
                                                 .Set ( "connected", RiJson::Bool ( now.connected ) ).Set ( "hops", RiJson::Num ( now.traceSize ) ) );
    // The remote end cut the link: the gateway shows "Connection terminated by remote host" (its
    // screen 2). A trace that was running when it happened caught the agent.
    bool cut = was.connected && !now.connected && now.atGateway && now.screen == 2;
    if ( cut )
        RiEventEmit ( "connection.lost", RiJson::Object ().Set ( "ip", RiJson::Str ( was.ip ) ).Set ( "computer", RiJson::Str ( was.computer ) )
                                              .Set ( "reason", RiJson::Str ( was.tracing ? "traced" : "remote" ) ) );
    if ( now.screen != was.screen || now.ip != was.ip )
        RiEventEmit ( "screen.changed", RiJson::Object ().Set ( "screen", RiJson::Num ( now.screen ) ).Set ( "title", RiJson::Str ( now.screenTitle ) )
                                             .Set ( "subtitle", RiJson::Str ( now.screenSubtitle ) ).Set ( "computer", RiJson::Str ( now.computer ) ) );
    if ( now.tracing && !was.tracing )
        RiEventEmit ( "trace.started", RiJson::Object ().Set ( "hops", RiJson::Num ( now.traceSize ) ) );
    if ( now.tracing && now.traceProgress != was.traceProgress )
        RiEventEmit ( "trace.progress", RiJson::Object ().Set ( "progress", RiJson::Num ( now.traceProgress ) ).Set ( "hops", RiJson::Num ( now.traceSize ) ) );
    if ( !now.tracing && was.tracing )
        RiEventEmit ( "trace.ended", RiJson::Object ().Set ( "progress", RiJson::Num ( now.traceProgress ) ).Set ( "traced", RiJson::Bool ( cut ) ) );
    if ( now.day != was.day )
        RiEventEmit ( "world.day", RiJson::Object () );
    s_last = now;
}

void Watch_Tick () { Watch (); }
RI_REGISTER_TICK ( Watch_Tick );

// A new game or a load is starting: the session the watcher knew is over, even when the next
// one has the same handle (log out, then load the same agent).
void Watch_GameReset ()
{
    if ( s_haveLast && s_last.running ) RiEventEmit ( "session.ended", RiJson::Object ().Set ( "handle", RiJson::Str ( s_last.handle ) ) );
    s_last = Facts ();
    s_last.running = false;
    s_haveLast = true;
}

struct Install
{
    Install ()
    {
        RiCmdSetGameCheck ( GameRunning );
        RiEventSetStamp ( Stamp );
        RiEventSetPollHook ( Watch );
        RiAddGameResetListener ( Watch_GameReset );
    }
} s_install;

// ---- commands ----

bool Cmd_GameState ( const RiJson &, RiCmdReply &reply )
{
    Facts f = Read ();
    RiJson &r = reply.result;
    r.Set ( "running", RiJson::Bool ( f.running ) );
    if ( !f.running ) return true;
    RiJson trace = RiJson::Object ();
    trace.Set ( "active", RiJson::Bool ( f.tracing ) ).Set ( "progress", RiJson::Num ( f.traceProgress ) ).Set ( "hops", RiJson::Num ( f.traceSize ) );
    RiJson remote = RiJson::Object ();
    remote.Set ( "ip", RiJson::Str ( f.ip ) ).Set ( "computer", RiJson::Str ( f.computer ) ).Set ( "company", RiJson::Str ( f.company ) ).Set ( "connected", RiJson::Bool ( f.connected ) )
          .Set ( "screen", RiJson::Num ( f.screen ) ).Set ( "title", RiJson::Str ( f.screenTitle ) ).Set ( "subtitle", RiJson::Str ( f.screenSubtitle ) );
    r.Set ( "handle", RiJson::Str ( f.handle ) )
     .Set ( "date", RiJson::Str ( Str ( game->GetWorld ()->date.GetLongString () ) ) )
     .Set ( "balance", RiJson::Num ( f.balance ) )
     .Set ( "rating", RiJson::Num ( f.rating ) )
     .Set ( "missions", RiJson::Num ( f.missions ) )
     .Set ( "messages", RiJson::Num ( f.messages ) )
     .Set ( "remote", remote )
     .Set ( "trace", trace );
    return true;
}
RI_REGISTER_COMMAND ( "game.state", Cmd_GameState, "", 0, "Whether an agent is logged in; handle, date, balance, rating, counts, remote host, trace" );

bool Cmd_EventsSince ( const RiJson &args, RiCmdReply &reply )
{
    int since = args.GetInt ( "since", 0 );
    int max = args.GetInt ( "max", 256 );
    if ( since < 0 ) return reply.Fail ( "bad_args", "since must be >= 0" );
    reply.result = RiEventsSince ( since, max );
    return true;
}
RI_REGISTER_COMMAND ( "events.since", Cmd_EventsSince, "since:int?,max:int?", 0, "Events after cursor 'since' (0 = all kept); pass back 'next'" );

// ---- text bot bridge: the bot drives the same layer ----

// cmd <name> [json args]     ->  the reply envelope as one JSON line
std::string Bot_Cmd ( const std::string &line )
{
    size_t space = line.find ( ' ' );
    std::string name = line.substr ( 0, space );
    std::string args = space == std::string::npos ? "" : line.substr ( space + 1 );
    if ( name.empty () ) return "error: usage cmd <name> [json args] (see cmds)\n";
    size_t first = args.find_first_not_of ( " \t" );
    std::string request = "{\"cmd\":" + RiJsonWrite ( RiJson::Str ( name ) ) + ",\"args\":" + ( first == std::string::npos ? std::string ( "{}" ) : args ) + "}";
    return RiCmdRunText ( request ) + "\n";
}

// cmds [prefix]  ->  name|args|action|summary per line
std::string Bot_Cmds ( const std::string &prefix )
{
    std::string out;
    for ( int i = 0; i < RiCommandCount (); ++i ) {
        const RiCmdSpec *s = RiGetCommand ( i );
        if ( !prefix.empty () && std::string ( s->name ).compare ( 0, prefix.size (), prefix ) != 0 ) continue;
        out += std::string ( s->name ) + "|" + s->args + "|" + ( ( s->flags & RI_CMD_ACTION ) ? "action" : "query" ) + "|" + s->summary + "\n";
    }
    return out;
}

// events [since]  ->  next=<n> dropped=<n>, then one JSON event per line
std::string Bot_Events ( const std::string &args )
{
    long long since = atoll ( args.c_str () );
    RiJson r = RiEventsSince ( since < 0 ? 0 : since, 512 );
    char head [96];
    snprintf ( head, sizeof ( head ), "next=%lld dropped=%lld\n", (long long) r.Get ( "next" )->number, (long long) r.Get ( "dropped" )->number );
    std::string out = head;
    const RiJson *events = r.Get ( "events" );
    for ( size_t i = 0; events && i < events->items.size (); ++i ) out += RiJsonWrite ( events->items [i] ) + "\n";
    return out;
}

// gameover [why]  ->  ends the game as Uplink disavowing the agent does (SeizeGatewayEvent), so a test
// reaches the end screens and the game.over event without three traces. Cheats only (RI_CHEATS=1).
std::string Bot_GameOver ( const std::string &args )
{
    if ( !RiCheatsEnabled () ) return "error: cheats are off (Options toggle or RI_CHEATS=1)\n";
    if ( !ThePlayer () ) return "error: no game running\n";
    std::string why = args.empty () ? std::string ( "hacking into a computer system (bot gameover)" ) : args;
    std::string msg = std::string ( UT ( "world.events.disavowed_by_uplink_corporation_at", "Disavowed by Uplink Corporation at " ) )
                    + Str ( game->GetWorld ()->date.GetLongString () ) + UT ( "world.events.for_2", "\nFor " ) + why + "\n";
    std::vector<char> text ( msg.begin (), msg.end () );
    text.push_back ( '\0' );
    game->GameOver ( &text [0] );
    return "ok\n";
}

struct BotReg
{
    BotReg () { RiBotRegisterCommand ( "cmd", Bot_Cmd ); RiBotRegisterCommand ( "cmds", Bot_Cmds ); RiBotRegisterCommand ( "events", Bot_Events );
                RiBotRegisterCommand ( "gameover", Bot_GameOver ); }
} s_botReg;

// ---- smoke mode "commands" ----

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = b_; return -1; } } while (0)

void GiveSmokeMission ( Player *p, const char *description )
{
    Mission *m = new Mission ();
    m->SetEmployer ( "Uplink" );
    m->SetDescription ( description );
    m->SetPayment ( 1 );
    p->missions.PutData ( m );
}

bool TakeSmokeMission ( Player *p, const char *description )
{
    for ( int i = 0; i < p->missions.Size (); ++i ) {
        Mission *m = p->missions.ValidIndex ( i ) ? p->missions.GetData ( i ) : NULL;
        if ( m && m->description == description ) { p->missions.RemoveData ( i ); delete m; return true; }
    }
    return false;
}

bool HasEvent ( const RiJson &r, const char *type )
{
    const RiJson *events = r.Get ( "events" );
    for ( size_t i = 0; events && i < events->items.size (); ++i )
        if ( events->items [i].GetString ( "type", "" ) == type ) return true;
    return false;
}

long long s_cursor = 0;
int s_balanceBefore = 0;

int Smoke_Stage ( int stage, std::string &, std::string &error )
{
    Player *p = ThePlayer ();
    FAILIF ( !p, "no agent" );
    if ( stage == 0 ) {
        RiJson st = RiCmdRun ( "game.state", RiJson::Object () );
        FAILIF ( !st.GetBool ( "ok", false ), "game.state: %s", RiJsonWrite ( st ).c_str () );
        const RiJson *res = st.Get ( "result" );
        FAILIF ( res->GetString ( "handle", "" ) != p->handle, "game.state handle: %s", RiJsonWrite ( st ).c_str () );
        FAILIF ( res->GetInt ( "balance", -1 ) != p->GetBalance (), "game.state balance: %s", RiJsonWrite ( st ).c_str () );

        // the text bot reaches the same layer
        std::string viaBot = RiBotExecute ( "cmd game.state" );
        FAILIF ( viaBot.find ( "\"ok\":true" ) == std::string::npos || viaBot.find ( p->handle ) == std::string::npos, "bot cmd: %s", viaBot.c_str () );
        std::string list = RiBotExecute ( "cmds" );
        FAILIF ( list.find ( "game.state|" ) == std::string::npos || list.find ( "events.since|" ) == std::string::npos, "cmds: %s", list.c_str () );

        // the layer refuses bad requests with codes, not crashes
        FAILIF ( RiBotExecute ( "cmd no.such" ).find ( "unknown_command" ) == std::string::npos, "unknown command not reported" );
        FAILIF ( RiBotExecute ( "cmd events.since {\"since\":\"x\"}" ).find ( "bad_args" ) == std::string::npos, "bad arg type not reported" );
        FAILIF ( RiBotExecute ( "cmd events.since {\"sinse\":1}" ).find ( "bad_args" ) == std::string::npos, "unknown arg not reported" );
        FAILIF ( RiCmdRunText ( "not json" ).find ( "bad_request" ) == std::string::npos, "bad JSON not reported" );

        RiJson all = RiEventsSince ( 0 );
        FAILIF ( !HasEvent ( all, "session.started" ), "no session.started event: %s", RiJsonWrite ( all ).c_str () );
        s_cursor = (long long) all.Get ( "next" )->number;
        s_balanceBefore = p->GetBalance ();
        char why [] = "Smoke test: command layer";
        p->ChangeBalance ( 123, why );
        return 300;
    }
    if ( stage == 1 ) {
        RiJson r = RiEventsSince ( s_cursor );
        const RiJson *events = r.Get ( "events" );
        bool found = false;
        for ( size_t i = 0; events && i < events->items.size (); ++i ) {
            const RiJson &e = events->items [i];
            if ( e.GetString ( "type", "" ) != "agent.balance" ) continue;
            const RiJson *d = e.Get ( "data" );
            found = d && d->GetInt ( "change", 0 ) == 123 && d->GetInt ( "balance", 0 ) == s_balanceBefore + 123 && !e.GetString ( "date", "" ).empty ();
        }
        FAILIF ( !found, "no agent.balance +123 event: %s", RiJsonWrite ( r ).c_str () );
        long long next = (long long) r.Get ( "next" )->number;
        FAILIF ( next <= s_cursor, "cursor did not move (%lld -> %lld)", s_cursor, next );
        RiJson again = RiEventsSince ( next );
        FAILIF ( HasEvent ( again, "agent.balance" ), "event delivered twice: %s", RiJsonWrite ( again ).c_str () );
        std::string viaBot = RiBotExecute ( "events 0" );
        FAILIF ( viaBot.find ( "\"type\":\"agent.balance\"" ) == std::string::npos, "bot events: %s", viaBot.c_str () );
        s_cursor = next;
        GiveSmokeMission ( p, "Smoke contract A" );
        return 300;
    }
    if ( stage == 2 ) {
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;     // A's mission.added is read
        // one contract replaces another in one tick (as the story does): the count stays the same
        FAILIF ( !TakeSmokeMission ( p, "Smoke contract A" ), "smoke contract A was not given" );
        GiveSmokeMission ( p, "Smoke contract B" );
        return 300;
    }
    if ( stage == 3 ) {
        RiJson r = RiEventsSince ( s_cursor );
        const RiJson *events = r.Get ( "events" );
        bool addedB = false;
        for ( size_t i = 0; events && i < events->items.size (); ++i ) {
            const RiJson &e = events->items [i];
            const RiJson *d = e.Get ( "data" );
            if ( e.GetString ( "type", "" ) == "mission.added" && d && d->GetString ( "description", "" ) == "Smoke contract B" ) addedB = true;
        }
        FAILIF ( !HasEvent ( r, "mission.removed" ) || !addedB, "a swapped contract gave no mission.removed + mission.added: %s", RiJsonWrite ( r ).c_str () );
        TakeSmokeMission ( p, "Smoke contract B" );
        s_cursor = (long long) RiEventsSince ( 0 ).Get ( "next" )->number;
        RiSmokeLog ( "commands: %d commands, events up to %lld", RiCommandCount (), s_cursor );
        return 0;
    }
    return 0;
}

bool Smoke_AfterLoad ( std::string &error )
{
    RiJson r = RiEventsSince ( s_cursor );
    if ( !HasEvent ( r, "session.started" ) ) { error = "no session.started after load: " + RiJsonWrite ( r ); return false; }
    RiJson st = RiCmdRun ( "game.state", RiJson::Object () );
    if ( !st.GetBool ( "ok", false ) || !st.Get ( "result" )->GetBool ( "running", false ) ) { error = "game.state after load: " + RiJsonWrite ( st ); return false; }
    return true;
}

const RiSmokeMode kMode = { "commands", Smoke_Stage, Smoke_AfterLoad, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
