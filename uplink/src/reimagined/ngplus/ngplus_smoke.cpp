// ReImagined (B3): smoke mode "ngplus".
//
//   uplink --smoketest=ngplus
//
// Writes a profile with two endings on record, picks New Game+ level 1 and two perks on the
// real login screen, makes the new agent and checks what it starts with; then an ending is
// reached (play-on mail, profile updated) and everything must survive the real save / load.

#include <string.h>

#include <string>

#include "eclipse.h"

#include "app/app.h"
#include "game/game.h"
#include "world/world.h"
#include "world/player.h"
#include "world/message.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"

#include "reimagined/cond/cond.h"
#include "reimagined/cond/cond_game.h"
#include "reimagined/data/rijson.h"
#include "reimagined/ngplus/ngplus.h"
#include "reimagined/smoketest/smoketest.h"
#include "reimagined/story/story.h"
#include "reimagined/story/story_game.h"

namespace {

bool Fail ( std::string &error, const char *what ) { error = what; return false; }
#define NEED(cond, what)  do { if ( !(cond) ) return Fail ( error, what ); } while ( 0 )

bool Click ( const char *name )
{
    Button *b = EclGetButton ( (char *) name );
    if ( !b || !b->HasMouseUpFunction () ) return false;
    b->MouseUp ();
    return true;
}

bool Cond ( const char *json )
{
    RiJson j; std::string e;
    return RiJsonParse ( json, j, e ) && RiCondCheck ( j, 0, "ngplus smoke" );
}

std::string ProfilePath () { return std::string ( app->userpath ) + "ngplus.txt"; }

bool AtMenu ( std::string &error )
{
    NEED ( !EclGetButton ( (char *) "ri_b3_ng" ), "New Game+ is offered to a profile without an ending" );

    RiNgProfile p;
    RiNgProfileRecord ( p, "arunmor", 0, "OldAgent", "12:00.00, 1 June 2010" );
    RiNgProfileRecord ( p, "echoes", 0, "OldAgent", "09:30.00, 14 July 2010" );
    NEED ( RiNgProfileWrite ( ProfilePath (), p ), "could not write ngplus.txt" );
    RiNgPanelRefresh ();

    NEED ( EclGetButton ( (char *) "ri_b3_ng" ), "no New Game+ button although endings are on record" );
    NEED ( !EclGetButton ( (char *) "ri_b3_ngperk 0" ), "perks are shown while New Game+ is off" );
    NEED ( Click ( "ri_b3_ng" ) && RiNgPendingChoice ().level == 1, "the toggle did not select level 1" );
    NEED ( Click ( "ri_b3_ng" ) && RiNgPendingChoice ().level == 0, "level 2 is offered before level 1 was finished" );
    NEED ( Click ( "ri_b3_ng" ) && RiNgPendingChoice ().level == 1, "the toggle did not come back to level 1" );
    NEED ( RiNgPerkCount () == 5 && EclGetButton ( (char *) "ri_b3_ngperk 4" ), "the five perks are not listed" );

    NEED ( Click ( "ri_b3_ngperk 0" ) && Click ( "ri_b3_ngperk 3" ) && Click ( "ri_b3_ngperk 4" ), "perk buttons do not click" );
    RiNgChoice &c = RiNgPendingChoice ();
    NEED ( c.perks.size () == 2 && c.perks [0] == "seed_money" && c.perks [1] == "contacts", "two endings must allow exactly two perks" );
    return true;
}

bool State ( std::string &error )
{
    NEED ( RiNgLevel () == 1, "the agent is not at New Game+ level 1" );
    NEED ( RiNgHasPerk ( "seed_money" ) && RiNgHasPerk ( "contacts" ) && !RiNgHasPerk ( "reputation" ), "the perks were not latched" );
    NEED ( RiNgInheritedEnding ( "arunmor" ) && RiNgInheritedEnding ( "echoes" ) && !RiNgInheritedEnding ( "sinkhole" ), "inherited endings are wrong" );
    NEED ( Cond ( "{ \"ngplus_level\": { \"min\": 1, \"max\": 1 } }" ) && Cond ( "{ \"ngplus_ending\": \"echoes\" }" ) && !Cond ( "{ \"ngplus_ending\": \"sinkhole\" }" )
        && Cond ( "{ \"ngplus_perk\": \"contacts\" }" ), "the New Game+ conditions are wrong" );
    NEED ( RiStoryFlag ( "b3.ngplus.contacts" ), "the contacts perk did not set its flag" );
    NEED ( RiNgScalePayment ( 10000 ) == 11000, "level 1 does not pay 10% more" );
    return true;
}

int g_balanceAtStart = 0;

int Stage ( int, std::string &shot, std::string &error )
{
    Player *player = game->GetWorld ()->GetPlayer ();
    if ( !State ( error ) ) return -1;

    if ( RiNgPendingChoice ().level != 0 ) { error = "the login screen choice was not used up by the new game"; return -1; }
    if ( player->GetBalance () != 3000 + 8000 ) { error = "seed money is missing"; return -1; }
    Computer *owl = RiCondFindComputer ( "Night Owl Exchange" ), *dns = RiCondFindComputer ( "DNS Root Server B" );
    if ( !owl || !dns || !player->HasLink ( owl->ip ) || !player->HasLink ( dns->ip ) ) { error = "the contacts perk gave no links"; return -1; }
    if ( RiNgComputersAdjusted () < 10 ) { error = "the level overlay changed almost no systems"; return -1; }

    Computer *halcyon = RiCondFindComputer ( "HALCYON-7 Simulation Cluster" );
    bool runlog = false;
    for ( int i = 0; halcyon && i < halcyon->databank.GetDataSize (); ++i )
        if ( halcyon->databank.GetDataFile ( i ) && strcmp ( halcyon->databank.GetDataFile ( i )->title, "RUN OldAgent / echoes" ) == 0 ) runlog = true;
    if ( !runlog ) { error = "no run log about the previous agent on HALCYON-7"; return -1; }

    // An ending at level 1: recorded in the profile (level 2 unlocked), play-on mail, game continues.
    RiStoryEndingReached ( "sinkhole" );
    RiNgProfile p;
    if ( !RiNgProfileRead ( ProfilePath (), p ) || !p.endings.count ( "sinkhole" ) || p.endings.size () != 3 || p.maxLevel != 1 || p.lastHandle != player->handle.str () ) { error = "the ending was not written to ngplus.txt"; return -1; }
    RiNgLevels levels;
    if ( RiNgHighestLevel ( p, levels ) != 2 || RiNgPerkSlots ( p ) != 3 ) { error = "the next agent is not offered level 2 and three perks"; return -1; }
    bool mail = false;
    for ( int i = 0; i < player->messages.Size (); ++i )
        if ( player->messages.ValidIndex ( i ) && player->messages.GetData ( i )->GetSubject () && strstr ( player->messages.GetData ( i )->GetSubject (), "new one" ) ) mail = true;
    if ( !mail || !RiStoryFlag ( "b3.postgame" ) ) { error = "no play-on mail after a continuing ending"; return -1; }
    if ( game->GameSpeed () == GAMESPEED_GAMEOVER ) { error = "the ending ended the game"; return -1; }
    (void) shot;
    return 0;
}

const RiSmokeMode kMode = { "ngplus", Stage, State, AtMenu };
RI_REGISTER_SMOKE_MODE ( kMode );

} // namespace
