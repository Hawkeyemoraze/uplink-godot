// ReImagined (phase 6): plot ops used by act 4 (data/plot/act4.json). Each one mirrors the C++ it
// replaces in world/generator/plotgenerator.cpp, call for call. See plotops.h and
// docs/reimagined/PLOTDATA.md.

#include "stdafx.h"

#include "world/generator/plotgenerator.h"

#include "reimagined/plot/plotops.h"
#include "reimagined/plot/plotaccess.h"

#include "mmgr.h"

namespace {

// { "remove_special_mission": { "id": SPECIALMISSION_*, "then": [...], "else": [...] } }
// PlotGenerator::RemoveSpecialMission (takes the mission off the public BBS board), then runs
// "then" if it was there and removed, "else" if not (Run_Act4Scene13 to 15).
void OpRemoveSpecialMission ( const RiJson &a, RiPlotCtx &ctx )
{
    int id = RiPlotConst ( a.Get ( "id" ), -1, ctx );
    bool removed = RiPlotAccess::RemoveSpecialMission ( *ctx.plot, id );
    const RiJson *branch = a.Get ( removed ? "then" : "else" );
    if ( branch ) RiPlotRunOps ( *branch, ctx );
}

}   // namespace

RI_PLOT_OP ( "remove_special_mission", OpRemoveSpecialMission );
