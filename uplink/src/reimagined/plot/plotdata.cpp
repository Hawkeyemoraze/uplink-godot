// ReImagined (phase 6): Revelation plot scenes from data. See plotdata.h.

#include "stdafx.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>
#include <vector>

#include "game/game.h"
#include "world/world.h"
#include "world/generator/plotgenerator.h"

#include "reimagined/plot/plotdata.h"
#include "reimagined/plot/plotaccess.h"

namespace {

std::vector<std::string> g_report;

void Note ( int act, int scene, const char *how )
{
    char line [64];
    snprintf ( line, sizeof ( line ), "plotscene[%d.%d]=%s", act, scene, how );
    g_report.push_back ( line );
}

}   // namespace

Mission *RiPlotAccess::GenerateMission ( PlotGenerator &p, int id )
{
    switch ( id ) {
        case SPECIALMISSION_TRACER:             return p.GenerateMission_Tracer ();
        case SPECIALMISSION_TAKEMETOYOURLEADER: return p.GenerateMission_TakeMeToYourLeader ();
        case SPECIALMISSION_ARCINFILTRATION:    return p.GenerateMission_ARCInfiltration ();
        case SPECIALMISSION_COUNTERATTACK:      return p.GenerateMission_CounterAttack ();
        case SPECIALMISSION_MAIDENFLIGHT:       return p.GenerateMission_MaidenFlight ();
        case SPECIALMISSION_DARWIN:             return p.GenerateMission_Darwin ();
        case SPECIALMISSION_SAVEITFORTHEJURY:   return p.GenerateMission_SaveItForTheJury ();
        case SPECIALMISSION_SHINYHAMMER:        return p.GenerateMission_ShinyHammer ();
        case SPECIALMISSION_GRANDTOUR:          return p.GenerateMission_GrandTour ();
        default:                                return NULL;
    }
}

bool RiPlotAccess::IncompatibleSaveGameAssert ( bool condition, const char *file, int line )
{
    return game->GetWorld ()->plotgenerator.UplinkIncompatibleSaveGameAssert ( condition, file, line );
}

bool RiPlotRunSceneFromData ( int act, int scene )
{
    (void) act; (void) scene;
    return false;   // filled in by the interpreter
}

std::string RiPlotDataReport ()
{
    std::string out;
    for ( size_t i = 0; i < g_report.size (); ++i ) { out += g_report [i]; out += "\n"; }
    return out;
}

void RiPlotDataResetReport () { g_report.clear (); }

void RiPlotNoteCode ( int act, int scene ) { Note ( act, scene, "code" ); }

int RiPlotDataSceneCount () { return 0; }

std::string RiPlotDataSceneList () { return ""; }   // filled in by the interpreter
