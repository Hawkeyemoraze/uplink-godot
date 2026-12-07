// ReImagined (B3): conditions on the vanilla plot, registered with F-COND.
//
//   { "vanilla_act": { "act": 6, "scene": 3 } }              the plot's last scene is exactly this
//   { "vanilla_act": { "at_least": [ 1, 8 ] } }              the plot has reached Act 1 Scene 8 (or any later act)
//   { "plot": "arc_busted" }                                 also "release_failed", "release_uncontrolled"
//   { "infected_count": { "min": 3 } }                       systems that still carry Revelation

#include "stdafx.h"

#include <string>

#include "app/globals.h"
#include "game/game.h"
#include "world/world.h"
#include "world/generator/plotgenerator.h"

#include "world/computer/computer.h"

#include "reimagined/c3/taprules.h"
#include "reimagined/cond/cond.h"
#include "reimagined/cond/cond_game.h"

#include "mmgr.h"

static PlotGenerator *Plot ()
{
    return game && game->GetWorld () ? &game->GetWorld ()->plotgenerator : NULL;
}

static bool C_VanillaAct ( const RiJson &a, const RiCondContext * )
{
    PlotGenerator *p = Plot ();
    if ( !p || !a.IsObject () ) return false;
    int act = p->RiGetAct (), scene = p->RiGetScene ();
    const RiJson *least = a.Get ( "at_least" );
    if ( least && least->IsArray () && least->items.size () == 2 ) {
        int wantAct = (int) least->items [0].number, wantScene = (int) least->items [1].number;
        return act > wantAct || ( act == wantAct && scene >= wantScene );
    }
    if ( a.Has ( "act" ) && act != a.GetInt ( "act", 0 ) ) return false;
    if ( a.Has ( "scene" ) && scene != a.GetInt ( "scene", 0 ) ) return false;
    return a.Has ( "act" ) || a.Has ( "scene" );
}

static bool C_Plot ( const RiJson &a, const RiCondContext * )
{
    PlotGenerator *p = Plot ();
    if ( !p || !a.IsString () ) return false;
    if ( a.string == "arc_busted" )           return p->revelation_arcbusted;
    if ( a.string == "release_failed" )       return p->revelation_releasefailed;
    if ( a.string == "release_uncontrolled" ) return p->revelation_releaseuncontrolled;
    return false;
}

static bool C_InfectedCount ( const RiJson &a, const RiCondContext * )
{
    PlotGenerator *p = Plot ();
    if ( !p ) return false;
    int n = p->infected.Size ();
    if ( n < RiCondNum ( a, "min", 1 ) ) return false;
    return !a.IsObject () || !a.Has ( "max" ) || n <= RiCondNum ( a, "max", 0 );
}

// { "tap_on": "Night Owl Exchange" }: a C3 Route Tap of the player's is installed on that server.
static bool C_TapOn ( const RiJson &a, const RiCondContext *ctx )
{
    Computer *comp = RiCondFindComputer ( RiCondArg ( a, "server", ctx ) );
    if ( !comp ) return false;
    for ( int i = 0; i < RiTapCount (); ++i )
        if ( RiTapAt ( i ) && RiTapAt ( i )->ip == comp->ip.str () ) return true;
    return false;
}

RI_REGISTER_COND ( "vanilla_act", C_VanillaAct );
RI_REGISTER_COND ( "tap_on", C_TapOn );
RI_REGISTER_COND ( "plot", C_Plot );
RI_REGISTER_COND ( "infected_count", C_InfectedCount );
