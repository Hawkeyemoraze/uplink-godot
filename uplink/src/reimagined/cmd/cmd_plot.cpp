// ReImagined: the Revelation / Faith plot and special computer screens as commands (docs/reimagined/COMMANDS.md).
//   plot.view           the plot screen shown (faith, protovision, nuclearwar, radiotransmitter, voicephone):
//                       what it shows, read from the screen's own buttons, plus the state behind it
//   plot.close          the screen's own close button (Faith Progress, Protovision WarGames, the Nuclear War map;
//                       the last one is what completes the WarGames special mission and disconnects)
//   protovision.play    the "Global Thermonuclear War" line of the Protovision games list
//   nuclearwar.attack   a city of the Nuclear War map ("Simulate attack on this site")
//   radio.tune          the radio transmitter's << < > >> buttons, to a frequency or by one step
//   radio.connect       the radio transmitter's Establish uplink (the screen's script 85 runs over time)
// The voice phone screen has no buttons (hanging up is connection.disconnect). Smoke mode "cmdplot".
//
// Every action presses the classic screen's own Eclipse button, so a command and a click do the same thing.

#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "eclipse.h"

#include "app/opengl_interface.h"
#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "interface/remoteinterface/remoteinterfacescreen.h"
#include "interface/remoteinterface/faithscreen_interface.h"
#include "interface/remoteinterface/protovisionscreen_interface.h"
#include "interface/remoteinterface/nuclearwarscreen_interface.h"
#include "interface/remoteinterface/radiotransmitterscreen_interface.h"
#include "interface/remoteinterface/voicephonescreen_interface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/computer/computer.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/generator/plotgenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/localization/localization.h"

#include "mmgr.h"

namespace {

RemoteInterface *Remote ()
{
    return game && game->GetInterface () ? game->GetInterface ()->GetRemoteInterface () : NULL;
}

struct ScreenPeek : RemoteInterface
{
    static RemoteInterfaceScreen *Of ( RemoteInterface *ri ) { return ri ? ri->*( &ScreenPeek::screen ) : NULL; }
};

// What the screens keep protected; read, never written.
struct NukePeek : NuclearWarScreenInterface
{
    static LList<NuclearWar_Nuke *> *Of ( NuclearWarScreenInterface *s ) { return &( s->*( &NukePeek::nukes ) ); }
};
struct RadioPeek : RadioTransmitterScreenInterface
{
    static int Ghz () { return frequencyGhz; }
    static int Mhz () { return frequencyMhz; }
};
struct PhonePeek : VoicePhoneScreenInterface
{
    static int  Rings  ( VoicePhoneScreenInterface *s ) { return s->*( &PhonePeek::numrings ); }
    static int  Words  ( VoicePhoneScreenInterface *s ) { return s->*( &PhonePeek::numwords ); }
    static bool Answer ( VoicePhoneScreenInterface *s ) { return s->*( &PhonePeek::answer ); }
    static int  Sync   ( VoicePhoneScreenInterface *s ) { return s->*( &PhonePeek::timesync ); }
};

bool IsPlotScreen ( int type )
{
    return type == SCREEN_FAITHSCREEN || type == SCREEN_PROTOVISION || type == SCREEN_NUCLEARWAR ||
           type == SCREEN_RADIOTRANSMITTER || type == SCREEN_VOICEPHONE;
}

const char *KindName ( int type )
{
    switch ( type ) {
        case SCREEN_FAITHSCREEN:      return "faith";
        case SCREEN_PROTOVISION:      return "protovision";
        case SCREEN_NUCLEARWAR:       return "nuclearwar";
        case SCREEN_RADIOTRANSMITTER: return "radiotransmitter";
        case SCREEN_VOICEPHONE:       return "voicephone";
    }
    return "";
}

// The plot screen shown: its type, the interface, the computer screen and computer.
struct Shown
{
    int type;
    RemoteInterfaceScreen *ui;
    ComputerScreen *cs;
    Computer *comp;
};

// want = a SCREEN_* id the command needs, or -1 for any plot screen.
bool Locate ( Shown &s, RiCmdReply &reply, int want )
{
    s.type = -1; s.ui = NULL; s.cs = NULL; s.comp = NULL;
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    if ( !p || !p->IsConnected () ) return reply.Fail ( "not_connected", "not connected to a computer" );
    s.ui = ScreenPeek::Of ( Remote () );
    if ( !s.ui || !s.ui->IsVisible () ) return reply.Fail ( "not_ready", "no remote screen is shown" );
    s.type = s.ui->ScreenID ();
    if ( want >= 0 ? s.type != want : !IsPlotScreen ( s.type ) ) {
        std::string need = want >= 0 ? std::string ( "the " ) + KindName ( want ) + " screen" : "a plot screen (faith, protovision, nuclearwar, radiotransmitter, voicephone)";
        return reply.Fail ( "wrong_screen", "open " + need + " first" );
    }
    s.cs = s.ui->GetComputerScreen ();
    s.comp = s.cs ? s.cs->GetComputer () : NULL;
    if ( !s.comp ) return reply.Fail ( "not_ready", "the screen has no computer" );
    return true;
}

std::string Caption ( const std::string &name )
{
    Button *b = EclGetButton ( (char *) name.c_str () );
    return b && b->caption ? b->caption : "";
}

bool Click ( const std::string &name )
{
    Button *b = EclGetButton ( (char *) name.c_str () );
    if ( !b ) return false;
    b->MouseUp ();
    return true;
}

std::string ProtovisionButton ( Computer *comp, const char *what )
{
    return std::string ( "protovisionscreen_" ) + what + " " + comp->ip.str ();
}

std::string ProtovisionClose ( Computer *comp, ComputerScreen *cs )
{
    char b [160];
    GenericScreen *g = dynamic_cast<GenericScreen *> ( cs );
    snprintf ( b, sizeof ( b ), "protovisionscreen_close %d %s", g ? g->nextpage : -1, comp->ip.c_str () );
    return b;
}

// The radio frequency as the screen draws it (FrequencyDraw).
std::string Frequency ()
{
    char f [64];
    UtFormat ( f, sizeof ( f ), UT ( "remote.radiotransmitterscreen.ghz", "{1}.{2} Ghz" ), UtArg ( RadioPeek::Ghz () ), UtArg ( RadioPeek::Mhz () ) );
    return f;
}

// Script 85 starts from the "Not Connected" caption only; anything else is its sequence running.
bool RadioIdle ()
{
    std::string st = Caption ( "radioscreen_statustext" );
    return st == "Not Connected" || st == UT ( "remote.radiotransmitterscreen.not_connected", "Not Connected" );
}

const char *PhoneStatus ( int status )
{
    switch ( status ) {
        case VOICESTATUS_RINGING:   return "ringing";
        case VOICESTATUS_CONNECTED: return "connected";
        case VOICESTATUS_TALKING:   return "talking";
        case VOICESTATUS_HUNGUP:    return "hungup";
    }
    return "none";
}

// Fills out with the plot screen as it is shown.
void View ( const Shown &s, RiJson &out )
{
    out.Set ( "kind", RiJson::Str ( KindName ( s.type ) ) ).Set ( "computer", RiJson::Str ( s.comp->name.str () ) )
       .Set ( "ip", RiJson::Str ( s.comp->ip.str () ) )
       .Set ( "title", RiJson::Str ( s.cs->maintitle.str () ) ).Set ( "subtitle", RiJson::Str ( s.cs->subtitle.str () ) );
    RiJson acts = RiJson::Array ();
    PlotGenerator &plot = game->GetWorld ()->plotgenerator;

    if ( s.type == SCREEN_FAITHSCREEN ) {
        out.Set ( "faith", RiJson::Str ( Caption ( "faithscreen_faith" ) ) )
           .Set ( "revelation", RiJson::Str ( Caption ( "faithscreen_revelation" ) ) )
           .Set ( "faith_version", RiJson::Num ( plot.GetVersion_Faith () ) )
           .Set ( "revelation_version", RiJson::Num ( plot.GetVersion_Revelation () ) )
           .Set ( "text", RiJson::Str ( Caption ( "faithscreen_text" ) ) );
        if ( EclGetButton ( (char *) "faithscreen_close" ) ) acts.Push ( RiJson::Str ( "close" ) );
    }
    else if ( s.type == SCREEN_PROTOVISION ) {
        std::string msg = Caption ( "protovisionscreen_message" );
        RiJson games = RiJson::Array ();
        size_t at = 0;
        while ( at < msg.size () ) {
            size_t nl = msg.find ( '\n', at );
            std::string line = msg.substr ( at, nl == std::string::npos ? std::string::npos : nl - at );
            if ( !line.empty () ) games.Push ( RiJson::Str ( line ) );
            if ( nl == std::string::npos ) break;
            at = nl + 1;
        }
        std::string war = Caption ( ProtovisionButton ( s.comp, "nuclearwar" ) );
        out.Set ( "message", RiJson::Str ( msg ) ).Set ( "games", games )
           .Set ( "war", RiJson::Str ( war ) )      // types itself in after the list; ready once it reads in full
           .Set ( "war_ready", RiJson::Bool ( war == UT ( "remote.protovisionscreen.global_thermonuclear_war", "Global Thermonuclear War" ) ) );
        if ( EclGetButton ( (char *) ProtovisionButton ( s.comp, "nuclearwar" ).c_str () ) ) acts.Push ( RiJson::Str ( "play" ) );
        if ( EclGetButton ( (char *) ProtovisionClose ( s.comp, s.cs ).c_str () ) ) acts.Push ( RiJson::Str ( "close" ) );
    }
    else if ( s.type == SCREEN_NUCLEARWAR ) {
        Button *map = EclGetButton ( (char *) "nuclearwar_largemap" );
        RiJson sites = RiJson::Array ();
        for ( int i = 0; ; ++i ) {
            char bn [64];
            snprintf ( bn, sizeof ( bn ), "nuclearwar_location %d", i );
            Button *b = EclGetButton ( bn );
            if ( !b ) break;
            RiJson site = RiJson::Object ().Set ( "index", RiJson::Num ( i ) ).Set ( "city", RiJson::Str ( b->caption ? b->caption : "" ) );
            if ( map && map->width > 0 && map->height > 0 )      // where the screen puts it, as a fraction of the map
                site.Set ( "x", RiJson::Num ( (double) ( b->x - map->x ) / map->width ) ).Set ( "y", RiJson::Num ( (double) ( b->y - map->y ) / map->height ) );
            sites.Push ( site );
        }
        // the missiles the screen is drawing: flying for 3 s, then the blast until 10 s
        int flying = 0, blasts = 0;
        LList<NuclearWar_Nuke *> *nukes = NukePeek::Of ( (NuclearWarScreenInterface *) s.ui );
        int now = (int) EclGetAccurateTime ();
        for ( int i = 0; i < nukes->Size (); ++i ) {
            NuclearWar_Nuke *n = nukes->GetData ( i );
            if ( !n ) continue;
            int dt = now - n->time;
            if ( dt <= 3000 ) ++flying;
            else if ( dt <= 10000 ) ++blasts;
        }
        out.Set ( "sites", sites ).Set ( "nukes", RiJson::Num ( flying + blasts ) ).Set ( "flying", RiJson::Num ( flying ) )
           .Set ( "blasts", RiJson::Num ( blasts ) ).Set ( "text", RiJson::Str ( Caption ( "nuclearwar_helptext" ) ) )
           .Set ( "wargames_completed", RiJson::Bool ( plot.PlayerCompletedSpecialMission ( SPECIALMISSION_WARGAMES ) ) );
        acts.Push ( RiJson::Str ( "attack" ) );
        if ( EclGetButton ( (char *) "nuclearwar_close" ) ) acts.Push ( RiJson::Str ( "close" ) );
    }
    else if ( s.type == SCREEN_RADIOTRANSMITTER ) {
        bool idle = RadioIdle ();
        out.Set ( "frequency", RiJson::Str ( Frequency () ) ).Set ( "ghz", RiJson::Num ( RadioPeek::Ghz () ) )
           .Set ( "mhz", RiJson::Num ( RadioPeek::Mhz () ) ).Set ( "min_ghz", RiJson::Num ( RADIOTRANSMITTER_MINRANGE ) )
           .Set ( "max_ghz", RiJson::Num ( RADIOTRANSMITTER_MAXRANGE ) ).Set ( "status", RiJson::Str ( Caption ( "radioscreen_statustext" ) ) )
           .Set ( "connecting", RiJson::Bool ( !idle ) ).Set ( "text", RiJson::Str ( Caption ( "radioscreen_text" ) ) )
           .Set ( "lan", RiJson::Bool ( s.comp->TYPE == COMPUTER_TYPE_LAN ) );
        acts.Push ( RiJson::Str ( "tune" ) );
        if ( idle ) acts.Push ( RiJson::Str ( "connect" ) );
    }
    else if ( s.type == SCREEN_VOICEPHONE ) {
        VoicePhoneScreenInterface *v = (VoicePhoneScreenInterface *) s.ui;
        Person *person = game->GetWorld ()->GetPerson ( s.comp->companyname.c_str () );
        std::string text = Caption ( "voicescreen_text" );
        while ( !text.empty () && ( text [0] == ' ' || text [0] == '\n' ) ) text.erase ( 0, 1 );
        out.Set ( "person", RiJson::Str ( s.comp->companyname.str () ) )
           .Set ( "number", RiJson::Str ( person ? person->phonenumber.str () : s.comp->ip.str () ) )
           .Set ( "status", RiJson::Str ( PhoneStatus ( v->STATUS ) ) )
           .Set ( "rings_left", RiJson::Num ( PhonePeek::Rings ( v ) ) ).Set ( "words_left", RiJson::Num ( PhonePeek::Words ( v ) ) )
           .Set ( "answers", RiJson::Bool ( PhonePeek::Answer ( v ) ) )
           .Set ( "ended", RiJson::Bool ( v->STATUS == VOICESTATUS_HUNGUP && PhonePeek::Sync ( v ) == -1 ) )
           .Set ( "text", RiJson::Str ( text ) );
        acts.Push ( RiJson::Str ( "hangup" ) );     // connection.disconnect
    }
    out.Set ( "actions", acts );
}

// The screen after an action: the plot screen when one is still shown, else where the connection is.
void After ( RiCmdReply &reply )
{
    Shown s;
    RiCmdReply probe;
    Player *p = game->GetWorld ()->GetPlayer ();
    RemoteInterfaceScreen *ui = ScreenPeek::Of ( Remote () );
    reply.result.Set ( "connected", RiJson::Bool ( p->IsConnected () ) )
                .Set ( "screen", RiJson::Num ( Remote () ? Remote ()->currentscreenindex : -1 ) )
                .Set ( "type", RiJson::Num ( ui ? ui->ScreenID () : -1 ) );
    if ( Locate ( s, probe, -1 ) ) View ( s, reply.result );
}

// ---- plot.view ----

bool Cmd_View ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, -1 ) ) return false;
    View ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "plot.view", Cmd_View, "", RI_CMD_NEEDS_GAME,
                      "The plot screen shown (faith, protovision, nuclearwar, radiotransmitter, voicephone): what it shows and allows" );

// ---- plot.close ----

bool Cmd_Close ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, -1 ) ) return false;
    std::string button;
    if ( s.type == SCREEN_FAITHSCREEN )       button = "faithscreen_close";
    else if ( s.type == SCREEN_PROTOVISION )  button = ProtovisionClose ( s.comp, s.cs );
    else if ( s.type == SCREEN_NUCLEARWAR )   button = "nuclearwar_close";
    else return reply.Fail ( "wrong_screen", "this screen has no close button (a call ends with connection.disconnect)" );
    std::string kind = KindName ( s.type );
    if ( !Click ( button ) ) return reply.Fail ( "not_ready", "the close button is not on screen" );
    reply.result.Set ( "closed", RiJson::Str ( kind ) );
    After ( reply );
    return true;
}
RI_REGISTER_COMMAND ( "plot.close", Cmd_Close, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "The plot screen's own close button (faith, protovision; on nuclearwar it ends the game and disconnects)" );

// ---- protovision.play ----

bool Cmd_Play ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_PROTOVISION ) ) return false;
    if ( !Click ( ProtovisionButton ( s.comp, "nuclearwar" ) ) ) return reply.Fail ( "not_ready", "the games list is not on screen" );
    After ( reply );
    return true;
}
RI_REGISTER_COMMAND ( "protovision.play", Cmd_Play, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Click Global Thermonuclear War on the Protovision games list -> the screen it opens" );

// ---- nuclearwar.attack ----

bool Cmd_Attack ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_NUCLEARWAR ) ) return false;
    bool hasIndex = args.Has ( "index" ), hasCity = args.Has ( "city" );
    if ( hasIndex == hasCity ) return reply.Fail ( "bad_args", "give index or city" );
    int index = args.GetInt ( "index", -1 );
    std::string city = args.GetString ( "city", "" );
    std::string button;
    for ( int i = 0; ; ++i ) {
        char bn [64];
        snprintf ( bn, sizeof ( bn ), "nuclearwar_location %d", i );
        Button *b = EclGetButton ( bn );
        if ( !b ) break;
        if ( hasIndex ? i == index : ( b->caption && city == b->caption ) ) { button = bn; index = i; break; }
    }
    if ( button.empty () ) return reply.Fail ( "no_site", "no such city on the map (see plot.view sites)" );
    std::string name = Caption ( button );
    Click ( button );
    reply.result.Set ( "attacked", RiJson::Str ( name ) ).Set ( "index", RiJson::Num ( index ) );
    After ( reply );
    return true;
}
RI_REGISTER_COMMAND ( "nuclearwar.attack", Cmd_Attack, "index:int?,city:string?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Click a city on the Nuclear War map (simulate an attack on it) -> attacked, as plot.view" );

// ---- radio.tune ----

bool Cmd_Tune ( const RiJson &args, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_RADIOTRANSMITTER ) ) return false;
    std::string step = args.GetString ( "step", "" );
    bool target = args.Has ( "ghz" ) || args.Has ( "mhz" );
    if ( step.empty () == !target ) return reply.Fail ( "bad_args", "give step (down, bigdown, up, bigup) or ghz and mhz" );
    int presses = 0;
    if ( !step.empty () ) {
        if ( step != "down" && step != "bigdown" && step != "up" && step != "bigup" ) return reply.Fail ( "bad_args", "step is down, bigdown, up or bigup" );
        if ( !Click ( "radioscreen_" + step ) ) return reply.Fail ( "not_ready", "the tuning buttons are not on screen" );
        presses = 1;
    }
    else {
        int ghz = args.GetInt ( "ghz", RadioPeek::Ghz () ), mhz = args.GetInt ( "mhz", 0 );
        if ( ghz < RADIOTRANSMITTER_MINRANGE || ghz > RADIOTRANSMITTER_MAXRANGE || mhz < 0 || mhz > 9 ) {
            char b [128];
            snprintf ( b, sizeof ( b ), "the transmitter tunes %d.0 to %d.9 Ghz (mhz 0-9)", RADIOTRANSMITTER_MINRANGE, RADIOTRANSMITTER_MAXRANGE );
            return reply.Fail ( "out_of_range", b );
        }
        // the screen's own buttons, as a player clicks them: >> / << to the Ghz, then > / < to the tenth
        for ( int guard = 0; guard < 200 && RadioPeek::Ghz () != ghz; ++guard, ++presses )
            if ( !Click ( RadioPeek::Ghz () < ghz ? "radioscreen_bigup" : "radioscreen_bigdown" ) ) return reply.Fail ( "not_ready", "the tuning buttons are not on screen" );
        for ( int guard = 0; guard < 200 && ( RadioPeek::Ghz () != ghz || RadioPeek::Mhz () != mhz ); ++guard, ++presses ) {
            bool up = RadioPeek::Ghz () < ghz || ( RadioPeek::Ghz () == ghz && RadioPeek::Mhz () < mhz );
            if ( !Click ( up ? "radioscreen_up" : "radioscreen_down" ) ) return reply.Fail ( "not_ready", "the tuning buttons are not on screen" );
        }
        if ( RadioPeek::Ghz () != ghz || RadioPeek::Mhz () != mhz ) return reply.Fail ( "refused", "the transmitter did not reach that frequency" );
    }
    reply.result.Set ( "presses", RiJson::Num ( presses ) );
    View ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "radio.tune", Cmd_Tune, "step:string?,ghz:int?,mhz:int?", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Tune the radio transmitter with its << < > >> buttons: one step, or to ghz.mhz -> presses, as plot.view" );

// ---- radio.connect ----

bool Cmd_RadioConnect ( const RiJson &, RiCmdReply &reply )
{
    Shown s;
    if ( !Locate ( s, reply, SCREEN_RADIOTRANSMITTER ) ) return false;
    if ( !RadioIdle () ) return reply.Fail ( "busy", "the transmitter is already establishing the uplink" );
    if ( !Click ( "radioscreen_connect" ) ) return reply.Fail ( "not_ready", "Establish uplink is not on screen" );
    View ( s, reply.result );
    return true;
}
RI_REGISTER_COMMAND ( "radio.connect", Cmd_RadioConnect, "", RI_CMD_NEEDS_GAME | RI_CMD_ACTION,
                      "Press Establish uplink: the transmitter steps through its status over a few seconds, then opens the receiver on that frequency or shows Not Connected" );

}   // namespace
