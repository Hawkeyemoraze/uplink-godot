// ReImagined: smoke mode "cmdplot" for the plot screen commands (cmd_plot.cpp, docs/reimagined/COMMANDS.md).
// Forces every screen open on a computer that has it, whatever the plot stage:
// - Protovision Game Server (always in the world): the WarGames screen (games list types in, plot.close goes back
//   to the menu, protovision.play opens the Nuclear War map), the map (nuclearwar.attack by index and by city,
//   missiles counted), and its close (WarGames special mission bit, the news story, disconnected).
// - a test LAN built here the way the generators build one (router, radio transmitter screen, a radio receiver on
//   151.7 Ghz with its own screen, and a Faith Progress screen like plot scene 3.2 adds to Uplink Internal Services):
//   faith (versions as the plot generator holds them, close to its next page), radio (tune, connect: the receiver's
//   screen opens and the LAN monitor is on the receiver; on a wrong frequency it ends Not Connected).
// - the voice phone of the first person in the world who answers: rings, connects, hangs up (text and status).

#include <stdio.h>
#include <string.h>
#include <string>

#include "game/game.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "world/world.h"
#include "world/player.h"
#include "world/person.h"
#include "world/vlocation.h"
#include "world/company/companyuplink.h"
#include "world/company/news.h"
#include "world/computer/computer.h"
#include "world/computer/lancomputer.h"
#include "world/computer/lanmonitor.h"
#include "world/computer/computerscreen/computerscreen.h"
#include "world/computer/computerscreen/genericscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/plotgenerator.h"
#include "world/generator/worldgenerator.h"

#include "reimagined/cmd/cmd.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/world/phonerules.h"

#include "mmgr.h"

namespace {

#define FAILIF(cond, ...) do { if ( cond ) { char b_ [900]; snprintf ( b_, sizeof ( b_ ), __VA_ARGS__ ); error = std::string ( "cmdplot: " ) + b_; return -1; } } while (0)

const char *kLanName = "RI Smoke Plot LAN";
const int   kGhz = 151, kMhz = 7;

int s_phase = 0, s_wait = 0;
int s_faith = -1, s_radio = -1, s_receiverScreen = -1, s_receiver = -1, s_faithNext = -1;
std::string s_phoneIp;

RiJson Run ( const char *name, const RiJson &args = RiJson::Object () ) { return RiCmdRun ( name, args ); }
std::string Code ( const RiJson &r ) { const RiJson *e = r.Get ( "error" ); return e ? e->GetString ( "code", "" ) : ""; }
std::string W ( const RiJson &r ) { return RiJsonWrite ( r ); }
const RiJson &Res ( const RiJson &r ) { static RiJson none = RiJson::Object (); const RiJson *x = r.Get ( "result" ); return x ? *x : none; }
bool Ok ( const RiJson &r ) { return r.GetBool ( "ok", false ); }
std::string Kind ( const RiJson &r ) { return Res ( r ).GetString ( "kind", "" ); }

double Num ( const RiJson &o, const char *k ) { const RiJson *v = o.Get ( k ); return v && v->IsNumber () ? v->number : -99.0; }
RiJson Args1 ( const char *k, const RiJson &v ) { return RiJson::Object ().Set ( k, v ); }

bool ConnectTo ( Player *p, Computer *c, std::string &why )
{
    if ( p->IsConnected () ) Run ( "connection.disconnect" );
    c->SetTraceSpeed ( -1 );
    p->GiveLink ( c->ip );
    RiJson r = Run ( "connection.connect", RiJson::Object ().Set ( "ip", RiJson::Str ( c->ip.str () ) ).Set ( "hops", RiJson::Num ( 0 ) ) );
    if ( !Ok ( r ) ) { why = W ( r ); return false; }
    return true;
}

int ScreenOfType ( Computer *c, int type )
{
    for ( int i = 0; i < c->screens.Size (); ++i ) {
        GenericScreen *g = dynamic_cast<GenericScreen *> ( c->GetComputerScreen ( i ) );
        if ( g && g->SCREEN_TYPE == type ) return i;
    }
    return -1;
}

void Show ( Computer *c, int screen ) { game->GetInterface ()->GetRemoteInterface ()->RunScreen ( screen, c ); }

// The test LAN: built once, as LanGenerator and plot scene 3.2 build theirs.
LanComputer *TestLan ()
{
    LanComputer *lan = dynamic_cast<LanComputer *> ( game->GetWorld ()->GetComputer ( kLanName ) );
    if ( lan ) return lan;
    VLocation *vl = WorldGenerator::GenerateLocation ();
    vl->SetListed ( false );
    lan = new LanComputer ();
    lan->SetTYPE ( COMPUTER_TYPE_LAN );
    lan->SetName ( kLanName );
    lan->SetCompanyName ( "Uplink" );
    lan->SetTraceSpeed ( -1 );
    lan->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT );
    lan->SetIsTargetable ( false );
    lan->SetIP ( vl->ip );
    game->GetWorld ()->CreateComputer ( lan );

    MessageScreen *hello = new MessageScreen ();
    hello->SetMainTitle ( "RI Smoke" );
    hello->SetSubTitle ( "Local Area Network" );
    hello->SetTextMessage ( "Plot screen test network" );
    lan->AddComputerScreen ( hello, 0 );

    GenericScreen *radio = new GenericScreen ();
    radio->SetMainTitle ( "RI Smoke" );
    radio->SetSubTitle ( "Wireless LAN Transmitter" );
    radio->SetScreenType ( SCREEN_RADIOTRANSMITTER );
    int radioIndex = lan->AddComputerScreen ( radio );

    MessageScreen *rx = new MessageScreen ();
    rx->SetMainTitle ( "RI Smoke" );
    rx->SetSubTitle ( "Radio Receiver" );
    rx->SetTextMessage ( "Radio link established" );
    int rxIndex = lan->AddComputerScreen ( rx );

    GenericScreen *faith = new GenericScreen ();
    faith->SetScreenType ( SCREEN_FAITHSCREEN );
    faith->SetMainTitle ( lan->name );
    faith->SetSubTitle ( "Faith V Revelation" );
    faith->SetNextPage ( 0 );
    lan->AddComputerScreen ( faith );

    lan->AddLanSystem ( LANSYSTEM_ROUTER, 50, 50, 1 );
    lan->AddLanSystem ( LANSYSTEM_RADIOTRANSMITTER, 150, 50, 1, radioIndex );
    int rxSystem = lan->AddLanSystem ( LANSYSTEM_RADIORECEIVER, 250, 50, 1, rxIndex );
    lan->systems.GetData ( rxSystem )->data1 = kGhz;
    lan->systems.GetData ( rxSystem )->data2 = kMhz;
    return lan;
}

int ReceiverSystem ( LanComputer *lan )
{
    for ( int i = 0; i < lan->systems.Size (); ++i )
        if ( lan->systems.ValidIndex ( i ) && lan->systems.GetData ( i )->TYPE == LANSYSTEM_RADIORECEIVER ) return i;
    return -1;
}

// A person whose phone answers (normal status), with a phone computer that exists.
Computer *PhoneOfSomeone ()
{
    DArray<Person *> *all = game->GetWorld ()->people.ConvertToDArray ();
    Computer *found = NULL;
    for ( int i = 0; all && i < all->Size () && !found; ++i ) {
        Person *pe = all->ValidIndex ( i ) ? all->GetData ( i ) : NULL;
        if ( !pe || strcmp ( pe->name, "PLAYER" ) == 0 || pe->phonenumber.str ().empty () ) continue;
        if ( !RiPhoneOutcomeForStatus ( pe->GetStatus () ).answers ) continue;
        VLocation *vl = game->GetWorld ()->GetVLocation ( pe->phonenumber.c_str () );
        Computer *c = vl ? vl->GetComputer () : NULL;
        if ( c && c->TYPE == COMPUTER_TYPE_VOICEPHONESYSTEM && c->companyname == pe->name.str () && c->isrunning ) found = c;
    }
    delete all;
    return found;
}

bool HasNews ( const char *headline )
{
    CompanyUplink *cu = (CompanyUplink *) game->GetWorld ()->GetCompany ( "Uplink" );
    for ( int i = 0; cu && i < cu->news.Size (); ++i )
        if ( cu->news.GetData ( i ) && cu->news.GetData ( i )->headline == headline ) return true;
    return false;
}

int Smoke_Stage ( int, std::string &, std::string &error )
{
    Player *p = RiCmdInSession () ? game->GetWorld ()->GetPlayer () : NULL;
    FAILIF ( !p, "no agent" );
    PlotGenerator &plot = game->GetWorld ()->plotgenerator;
    std::string why;

    switch ( s_phase ) {
    case 0: {                                                   // Protovision's WarGames screen
        if ( p->IsConnected () ) Run ( "connection.disconnect" );
        FAILIF ( Code ( Run ( "plot.view" ) ) != "not_connected", "plot.view while idle: %s", W ( Run ( "plot.view" ) ).c_str () );
        Computer *pv = game->GetWorld ()->GetComputer ( "Protovision Game Server" );
        FAILIF ( !pv, "no Protovision Game Server" );
        FAILIF ( !ConnectTo ( p, pv, why ), "connect to Protovision: %s", why.c_str () );
        FAILIF ( Code ( Run ( "plot.view" ) ) != "wrong_screen", "plot.view on the login screen not refused" );
        int wg = ScreenOfType ( pv, SCREEN_PROTOVISION );
        FAILIF ( wg < 0 || ScreenOfType ( pv, SCREEN_NUCLEARWAR ) < 0, "Protovision has no WarGames / Nuclear War screen" );
        Show ( pv, wg );
        RiJson v = Run ( "plot.view" );
        FAILIF ( !Ok ( v ) || Kind ( v ) != "protovision", "plot.view on WarGames: %s", W ( v ).c_str () );
        FAILIF ( Code ( Run ( "radio.tune", Args1 ( "step", RiJson::Str ( "up" ) ) ) ) != "wrong_screen", "radio.tune on WarGames not refused" );
        FAILIF ( Code ( Run ( "nuclearwar.attack", Args1 ( "index", RiJson::Num ( 0 ) ) ) ) != "wrong_screen", "nuclearwar.attack on WarGames not refused" );
        s_phase = 1;
        return 7000;                                            // the games list types in over 5 s, then the war line
    }
    case 1: {
        Computer *pv = game->GetWorld ()->GetComputer ( "Protovision Game Server" );
        RiJson v = Run ( "plot.view" );
        const RiJson *games = Res ( v ).Get ( "games" );
        FAILIF ( !games || games->items.size () < 10 || games->items [0].string != "Falken's maze", "the games list: %s", W ( v ).c_str () );
        FAILIF ( !Res ( v ).GetBool ( "war_ready", false ) || Res ( v ).GetString ( "war", "" ) != "Global Thermonuclear War", "the war line: %s", W ( v ).c_str () );
        // Close goes to the screen's next page (the menu)
        GenericScreen *g = dynamic_cast<GenericScreen *> ( pv->GetComputerScreen ( ScreenOfType ( pv, SCREEN_PROTOVISION ) ) );
        RiJson c = Run ( "plot.close" );
        FAILIF ( !Ok ( c ) || Res ( c ).GetInt ( "screen", -1 ) != g->nextpage, "plot.close on WarGames: %s", W ( c ).c_str () );
        FAILIF ( Code ( Run ( "plot.view" ) ) != "wrong_screen", "plot.view on the menu not refused" );
        Show ( pv, ScreenOfType ( pv, SCREEN_PROTOVISION ) );
        RiJson play = Run ( "protovision.play" );
        FAILIF ( !Ok ( play ) || Kind ( play ) != "nuclearwar", "protovision.play: %s", W ( play ).c_str () );
        const RiJson *sites = Res ( play ).Get ( "sites" );
        FAILIF ( !sites || sites->items.size () < 2, "the map has no cities: %s", W ( play ).c_str () );
        FAILIF ( Res ( play ).GetInt ( "nukes", -1 ) != 0, "missiles before any attack" );
        FAILIF ( Code ( Run ( "nuclearwar.attack" ) ) != "bad_args", "attack without a site not refused" );
        FAILIF ( Code ( Run ( "nuclearwar.attack", Args1 ( "index", RiJson::Num ( 100000 ) ) ) ) != "no_site", "a bad site not refused" );
        RiJson a = Run ( "nuclearwar.attack", Args1 ( "index", RiJson::Num ( 0 ) ) );
        FAILIF ( !Ok ( a ) || Res ( a ).GetInt ( "nukes", 0 ) != 1 || Res ( a ).GetString ( "attacked", "" ) != sites->items [0].GetString ( "city", "?" ), "attack 0: %s", W ( a ).c_str () );
        std::string city = sites->items [1].GetString ( "city", "" );
        RiJson b = Run ( "nuclearwar.attack", Args1 ( "city", RiJson::Str ( city ) ) );
        FAILIF ( !Ok ( b ) || Res ( b ).GetInt ( "nukes", 0 ) != 2 || Res ( b ).GetInt ( "index", -1 ) != 1, "attack %s: %s", city.c_str (), W ( b ).c_str () );
        FAILIF ( plot.PlayerCompletedSpecialMission ( SPECIALMISSION_WARGAMES ), "WarGames already completed in a new world" );
        RiJson cl = Run ( "plot.close" );
        FAILIF ( !Ok ( cl ) || Res ( cl ).GetBool ( "connected", true ) || p->IsConnected (), "plot.close on the map: %s", W ( cl ).c_str () );
        FAILIF ( !plot.PlayerCompletedSpecialMission ( SPECIALMISSION_WARGAMES ), "closing the map did not complete WarGames" );
        FAILIF ( !HasNews ( "Government run Nuclear Defense system compromised" ), "no news story for WarGames" );
        RiSmokeLog ( "cmdplot: Protovision: games list, close, play, attacked %s and %s, close completed WarGames", sites->items [0].GetString ( "city", "" ).c_str (), city.c_str () );
        s_phase = 2;
        return 500;
    }
    case 2: {                                                   // the test LAN: Faith Progress, then the radio
        LanComputer *lan = TestLan ();
        s_faith = ScreenOfType ( lan, SCREEN_FAITHSCREEN );
        s_radio = ScreenOfType ( lan, SCREEN_RADIOTRANSMITTER );
        s_receiver = ReceiverSystem ( lan );
        FAILIF ( s_faith < 0 || s_radio < 0 || s_receiver < 0, "test LAN incomplete" );
        s_receiverScreen = lan->systems.GetData ( s_receiver )->screenIndex;
        s_faithNext = ( (GenericScreen *) lan->GetComputerScreen ( s_faith ) )->nextpage;
        FAILIF ( !ConnectTo ( p, lan, why ), "connect to the test LAN: %s", why.c_str () );
        Show ( lan, s_faith );
        RiJson f = Run ( "plot.view" );
        FAILIF ( !Ok ( f ) || Kind ( f ) != "faith", "plot.view on Faith: %s", W ( f ).c_str () );
        FAILIF ( Num ( Res ( f ), "faith_version" ) != (double) plot.GetVersion_Faith () ||
                 Num ( Res ( f ), "revelation_version" ) != (double) plot.GetVersion_Revelation (), "versions: %s", W ( f ).c_str () );
        FAILIF ( Res ( f ).GetString ( "faith", "" ).find ( "Version" ) == std::string::npos, "the faith line: %s", W ( f ).c_str () );
        FAILIF ( Code ( Run ( "protovision.play" ) ) != "wrong_screen", "protovision.play on Faith not refused" );
        RiJson c = Run ( "plot.close" );
        FAILIF ( !Ok ( c ) || Res ( c ).GetInt ( "screen", -1 ) != s_faithNext, "plot.close on Faith: %s", W ( c ).c_str () );
        // the radio transmitter
        Show ( lan, s_radio );
        RiJson r = Run ( "plot.view" );
        FAILIF ( !Ok ( r ) || Kind ( r ) != "radiotransmitter" || Res ( r ).GetBool ( "connecting", true ), "plot.view on the radio: %s", W ( r ).c_str () );
        FAILIF ( Code ( Run ( "plot.close" ) ) != "wrong_screen", "plot.close on the radio not refused" );
        FAILIF ( Code ( Run ( "radio.tune" ) ) != "bad_args", "radio.tune without a target not refused" );
        FAILIF ( Code ( Run ( "radio.tune", Args1 ( "step", RiJson::Str ( "sideways" ) ) ) ) != "bad_args", "a bad step not refused" );
        FAILIF ( Code ( Run ( "radio.tune", RiJson::Object ().Set ( "ghz", RiJson::Num ( 500 ) ).Set ( "mhz", RiJson::Num ( 0 ) ) ) ) != "out_of_range", "500 Ghz not refused" );
        int g0 = Res ( r ).GetInt ( "ghz", 0 ), m0 = Res ( r ).GetInt ( "mhz", 0 );
        RiJson up = Run ( "radio.tune", Args1 ( "step", RiJson::Str ( g0 >= RADIOTRANSMITTER_MAXRANGE ? "down" : "up" ) ) );
        FAILIF ( !Ok ( up ) || ( Res ( up ).GetInt ( "ghz", 0 ) * 10 + Res ( up ).GetInt ( "mhz", 0 ) ) == g0 * 10 + m0, "one step did not move: %s", W ( up ).c_str () );
        RiJson t = Run ( "radio.tune", RiJson::Object ().Set ( "ghz", RiJson::Num ( kGhz ) ).Set ( "mhz", RiJson::Num ( kMhz ) ) );
        FAILIF ( !Ok ( t ) || Res ( t ).GetInt ( "ghz", 0 ) != kGhz || Res ( t ).GetInt ( "mhz", 0 ) != kMhz || Res ( t ).GetString ( "frequency", "" ) != "151.7 Ghz", "tune to 151.7: %s", W ( t ).c_str () );
        RiJson cn = Run ( "radio.connect" );
        FAILIF ( !Ok ( cn ) || !Res ( cn ).GetBool ( "connecting", false ), "radio.connect: %s", W ( cn ).c_str () );
        FAILIF ( Code ( Run ( "radio.connect" ) ) != "busy", "a second connect while connecting not refused" );
        s_phase = 3; s_wait = 0;
        return 1000;
    }
    case 3: {                                                   // the receiver's screen opens
        LanComputer *lan = TestLan ();
        RemoteInterface *ri = game->GetInterface ()->GetRemoteInterface ();
        if ( ri->currentscreenindex != s_receiverScreen ) { FAILIF ( ++s_wait > 20, "the receiver screen did not open: screen %d, %s", ri->currentscreenindex, W ( Run ( "plot.view" ) ).c_str () ); return 500; }
        FAILIF ( LanMonitor::currentSystem != s_receiver, "the LAN monitor is on system %d, not the receiver %d", LanMonitor::currentSystem, s_receiver );
        // a frequency with no receiver: the sequence ends Not Connected on the transmitter
        Show ( lan, s_radio );
        RiJson t = Run ( "radio.tune", RiJson::Object ().Set ( "ghz", RiJson::Num ( kGhz + 1 ) ).Set ( "mhz", RiJson::Num ( 0 ) ) );
        FAILIF ( !Ok ( t ), "retune: %s", W ( t ).c_str () );
        FAILIF ( !Ok ( Run ( "radio.connect" ) ), "second radio.connect refused" );
        s_phase = 4; s_wait = 0;
        return 1000;
    }
    case 4: {
        RiJson v = Run ( "plot.view" );
        FAILIF ( Kind ( v ) != "radiotransmitter", "left the transmitter on a wrong frequency: %s", W ( v ).c_str () );
        if ( Res ( v ).GetBool ( "connecting", true ) ) { FAILIF ( ++s_wait > 20, "the uplink attempt did not end: %s", W ( v ).c_str () ); return 500; }
        FAILIF ( Res ( v ).GetString ( "status", "" ) != "Not Connected", "status: %s", W ( v ).c_str () );
        RiSmokeLog ( "cmdplot: test LAN: faith versions and close, radio tuned to 151.7 reached the receiver, 152.0 ended Not Connected" );
        Run ( "connection.disconnect" );
        Computer *phone = PhoneOfSomeone ();
        FAILIF ( !phone, "nobody in the world has a phone that answers" );
        s_phoneIp = phone->ip.str ();
        FAILIF ( !ConnectTo ( p, phone, why ), "call %s: %s", phone->companyname.c_str (), why.c_str () );
        RiJson ph = Run ( "plot.view" );
        FAILIF ( !Ok ( ph ) || Kind ( ph ) != "voicephone" || Res ( ph ).GetString ( "status", "" ) != "ringing" || Res ( ph ).GetString ( "person", "" ) != phone->companyname.str (),
                 "plot.view on the phone: %s", W ( ph ).c_str () );
        FAILIF ( Code ( Run ( "plot.close" ) ) != "wrong_screen", "plot.close on the phone not refused" );
        s_phase = 5; s_wait = 0;
        return 1000;
    }
    case 5: {                                                   // rings, picks up, talks, hangs up (real time)
        RiJson v = Run ( "plot.view" );
        FAILIF ( Kind ( v ) != "voicephone", "the phone screen went away: %s", W ( v ).c_str () );
        if ( !Res ( v ).GetBool ( "ended", false ) ) { FAILIF ( ++s_wait > 120, "the call did not end in 60 s: %s", W ( v ).c_str () ); return 500; }
        std::string text = Res ( v ).GetString ( "text", "" );
        FAILIF ( Res ( v ).GetString ( "status", "" ) != "hungup" || text.find ( "Ringing..." ) == std::string::npos ||
                 text.find ( "Connected" ) == std::string::npos || text.find ( "Receiver hung up" ) == std::string::npos, "the call: %s", W ( v ).c_str () );
        RiSmokeLog ( "cmdplot: phone %s (%s): rang, answered, hung up", Res ( v ).GetString ( "person", "" ).c_str (), s_phoneIp.c_str () );
        Run ( "connection.disconnect" );
        return 0;
    }
    }
    return 0;
}

const RiSmokeMode kMode = { "cmdplot", Smoke_Stage, NULL, NULL, 0, NULL };
RI_REGISTER_SMOKE_MODE ( kMode );

}   // namespace
