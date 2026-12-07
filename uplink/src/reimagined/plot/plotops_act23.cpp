// ReImagined (phase 6): plot ops for Acts 2 and 3 of the Revelation plot (data/plot/act2.json,
// act3.json). Each mirrors the C++ it replaces in world/generator/plotgenerator.cpp call for call.
// See plotops.h and docs/reimagined/PLOTDATA.md.

#include "stdafx.h"

#include <string.h>

#include <string>

#include "app/globals.h"
#include "app/serialise.h"
#include "game/game.h"
#include "game/data/data.h"
#include "world/world.h"
#include "world/player.h"
#include "world/company/mission.h"
#include "world/computer/computer.h"
#include "world/computer/databank.h"
#include "world/computer/computerscreen/menuscreen.h"
#include "world/computer/computerscreen/messagescreen.h"
#include "world/generator/plotgenerator.h"

#include "reimagined/story/story_game.h"
#include "reimagined/plot/plotops.h"

#include "mmgr.h"

namespace {

void RunBranch ( const RiJson &a, bool yes, RiPlotCtx &ctx )
{
    const RiJson *branch = a.Get ( yes ? "then" : "else" );
    if ( branch ) RiPlotRunOps ( *branch, ctx );
}

// { "when_story_blocks_vanilla_offers": { "then": [...], "else": [...] } }
// The B3 gate RiStoryBlocksVanillaOffers () (the player joined the Sinkhole branch) as in
// Run_Act2Scene1 and Run_Act2Scene3.
void OpWhenStoryBlocksVanillaOffers ( const RiJson &a, RiPlotCtx &ctx )
{
    RunBranch ( a, RiStoryBlocksVanillaOffers (), ctx );
}

// { "when_player_has_file": { "title": text, "then": [...], "else": [...] } }
// player->gateway.databank.GetData ( title ) != NULL, as in Run_Act2Scene1.
void OpWhenPlayerHasFile ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string title = RiPlotText ( a.Get ( "title" ), ctx );
    if ( ctx.abort ) return;
    bool has = game->GetWorld ()->GetPlayer ()->gateway.databank.GetData ( (char *) title.c_str () ) != NULL;
    RunBranch ( a, has, ctx );
}

// { "replace_pc_with_message_screen": { "computer": c, "company": text, "main_title": text,
//                                       "sub_title": text, "text": text } }
// Run_Act2Scene1: takes the computer out of the world and puts a new, untargetable personal
// computer with the same name and IP in its place (trace speed 0, disconnect), showing one
// message screen. The old computer is left as the C++ leaves it (removed from the tree only).
void OpReplacePcWithMessageScreen ( const RiJson &a, RiPlotCtx &ctx )
{
    std::string name = RiPlotComputerName ( a.Get ( "computer" ), ctx );
    Computer *old = name.empty () ? NULL : game->GetWorld ()->GetComputer ( (char *) name.c_str () );
    if ( !old ) { std::string m = "no computer \"" + name + "\""; RiPlotFail ( ctx, m.c_str () ); return; }
    std::string ip = old->ip.str ();
    game->GetWorld ()->computers.RemoveData ( (char *) name.c_str () );

    std::string company = RiPlotText ( a.Get ( "company" ), ctx );
    Computer *comp = new Computer ();
    comp->SetTYPE ( COMPUTER_TYPE_PERSONALCOMPUTER );
    comp->SetName ( (char *) name.c_str () );
    comp->SetCompanyName ( (char *) company.c_str () );
    comp->SetTraceSpeed ( 0 );
    comp->SetTraceAction ( COMPUTER_TRACEACTION_DISCONNECT );
    comp->SetIsTargetable ( false );
    comp->SetIP ( (char *) ip.c_str () );

    std::string main = RiPlotText ( a.Get ( "main_title" ), ctx );
    std::string sub = RiPlotText ( a.Get ( "sub_title" ), ctx );
    std::string text = RiPlotText ( a.Get ( "text" ), ctx );
    MessageScreen *ms0 = new MessageScreen ();
    ms0->SetMainTitle ( (char *) main.c_str () );
    ms0->SetSubTitle ( (char *) sub.c_str () );
    ms0->SetTextMessage ( (char *) text.c_str () );
    comp->AddComputerScreen ( ms0 );

    game->GetWorld ()->CreateComputer ( comp );
}

// { "remove_player_special_mission": { "id": SPECIALMISSION_* } }
// PlotGenerator::PlayerFailsSpecialMission (protected there): removes the first of the player's
// missions whose description is the special mission's description.
void OpRemovePlayerSpecialMission ( const RiJson &a, RiPlotCtx &ctx )
{
    int id = RiPlotConst ( a.Get ( "id" ), -1, ctx );
    const char *title = PlotGenerator::SpecialMissionDescription ( id );
    Player *player = game->GetWorld ()->GetPlayer ();
    for ( int i = 0; i < player->missions.Size (); ++i ) {
        Mission *mis = player->missions.GetData ( i );
        UplinkAssert ( mis );
        if ( strcmp ( mis->description, title ) == 0 ) {
            player->missions.RemoveData ( i );
            delete mis;
            break;
        }
    }
}

// { "add_menu_option": { "computer": c, "screen": n, "caption": text, "tooltip": text, "next": n,
//                        "security": n (default 10), "index": n (default -1) } }
// MenuScreen::AddOption on a menu screen the computer already has (Run_Act3Scene2).
void OpAddMenuOption ( const RiJson &a, RiPlotCtx &ctx )
{
    Computer *comp = RiPlotComputer ( a.Get ( "computer" ), ctx );
    if ( !comp ) return;
    int index = a.GetInt ( "screen", 0 );
    ComputerScreen *cs = comp->screens.ValidIndex ( index ) ? comp->screens.GetData ( index ) : NULL;
    if ( !cs || cs->GetOBJECTID () != OID_MENUSCREEN ) { RiPlotFail ( ctx, "add_menu_option: that screen is not a menu" ); return; }
    std::string cap = RiPlotText ( a.Get ( "caption" ), ctx ), tip = RiPlotText ( a.Get ( "tooltip" ), ctx );
    ( (MenuScreen *) cs )->AddOption ( (char *) cap.c_str (), (char *) tip.c_str (), a.GetInt ( "next", -1 ),
                                       a.GetInt ( "security", 10 ), a.GetInt ( "index", -1 ) );
}

}   // namespace

RI_PLOT_OP ( "when_story_blocks_vanilla_offers", OpWhenStoryBlocksVanillaOffers );
RI_PLOT_OP ( "when_player_has_file", OpWhenPlayerHasFile );
RI_PLOT_OP ( "replace_pc_with_message_screen", OpReplacePcWithMessageScreen );
RI_PLOT_OP ( "remove_player_special_mission", OpRemovePlayerSpecialMission );
RI_PLOT_OP ( "add_menu_option", OpAddMenuOption );
