// ReImagined (phase 6, story beats in data): the Revelation plot's scenes (PlotGenerator::Run_ActXSceneY)
// read from data/plot/*.json instead of the C++ in world/generator/plotgenerator.cpp.
// See docs/reimagined/PLOTDATA.md.
//
// A scene found in data runs its "do" list through the plot interpreter (plotdata.cpp). A scene that
// is not in data (or a mod removed) runs the C++ function as before. RI_PLOT_FROM_CODE=1 forces the
// C++ for every scene; tools/ci/plot-parity.sh runs the whole plot both ways and compares the worlds.

#ifndef _included_ri_plotdata_h
#define _included_ri_plotdata_h

#include <string>

// Called at the top of PlotGenerator::Run_Scene after act/scene are stored. Returns true if the
// scene ran from data (the caller then skips its C++), false to fall back to the C++ function.
bool RiPlotRunSceneFromData ( int act, int scene );

// One line per scene run since the last reset: "plotscene[<act>.<scene>]=data" or "=code"
// (bot "plot report"). Run_Scene records "code" itself through RiPlotNoteCode.
std::string RiPlotDataReport ();
void RiPlotDataResetReport ();
void RiPlotNoteCode ( int act, int scene );

// Number of scenes defined in data (bot "plot data").
int RiPlotDataSceneCount ();

// One "<act>.<scene>" line per scene defined in data (bot "plot data"; tools/ci/plot-parity.sh checks
// that exactly these scenes report "data" when RI_PLOT_FROM_CODE is not set).
std::string RiPlotDataSceneList ();

#endif
