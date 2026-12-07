// ReImagined (phase 6): the plot interpreter's operations. Each op is a C++ function registered by
// name; a scene's "do" list in data/plot/*.json is a list of { "<op>": <args> } objects run in
// order. Ops mirror the C++ they replace one for one (same calls, same random numbers in the same
// order), so tools/ci/plot-parity.sh can compare the two. See docs/reimagined/PLOTDATA.md.
//
// A new op is one line in its own file:  RI_PLOT_OP ( "my_op", MyOpFn );

#ifndef _included_ri_plotops_h
#define _included_ri_plotops_h

#include <string>

#include "reimagined/data/rijson.h"

class PlotGenerator;
class Person;
class Agent;
class Computer;

struct RiPlotCtx
{
    PlotGenerator *plot;
    std::string    where;      // "data/plot/act1.json scene 1.2" for messages
    bool           abort;      // set by an op to stop the scene (like the C++ "return")
};

typedef void (*RiPlotOpFn) ( const RiJson &args, RiPlotCtx &ctx );

bool RiPlotRegisterOp ( const char *name, RiPlotOpFn fn );
#define RI_PLOT_OP_CAT2(a, b) a##b
#define RI_PLOT_OP_CAT(a, b) RI_PLOT_OP_CAT2(a, b)
#define RI_PLOT_OP(name, fn) static bool RI_PLOT_OP_CAT(ri_plot_op_, __LINE__) = RiPlotRegisterOp ( name, fn )

// Runs a list of ops (an array, or a single op object). Stops when ctx.abort is set.
void RiPlotRunOps ( const RiJson &list, RiPlotCtx &ctx );

// Prints a "DATA :" warning naming the scene.
void RiPlotWarn ( RiPlotCtx &ctx, const char *fmt, ... );

// Stops the scene the way the C++ does when a save is missing something: shows the
// incompatible-save message (PlotGenerator::UplinkIncompatibleSaveGameAssert) and aborts.
void RiPlotFail ( RiPlotCtx &ctx, const char *what );

// --- values ----------------------------------------------------------------

// Text: "literal" | { "ut": key, "en": english } (through UT) | { "handle": person } |
// { "name": person } | { "var": plot variable } | { "ip": computer } | [ part, part, ... ] (joined).
// Data text is UTF-8 and comes back as the game's 8-bit text.
std::string RiPlotText ( const RiJson *v, RiPlotCtx &ctx );

// A person name: a plot variable ("act1scene4agent", ...) gives its value, anything else is the name itself.
std::string RiPlotPersonName ( const std::string &ref, RiPlotCtx &ctx );
// A person: "act1scene4agent" style variable or { "name": "literal" }. Fails the scene if missing.
Person *RiPlotPerson ( const RiJson *v, RiPlotCtx &ctx );
// A computer: { "central_mainframe": company } | { "internal_services": company } |
// { "file_server": company } | { "public_access": company } | { "lan": company } |
// { "personal_pc": person } | { "name": literal } | "literal name". Fails the scene if missing.
Computer *RiPlotComputer ( const RiJson *v, RiPlotCtx &ctx );
std::string RiPlotComputerName ( const RiJson *v, RiPlotCtx &ctx );

// Plot variables by name (the PlotGenerator members, same names). Unknown names warn.
bool RiPlotGetVar ( const std::string &name, RiPlotCtx &ctx, double *number, std::string *text );
bool RiPlotSetVar ( const std::string &name, const RiJson &value, RiPlotCtx &ctx );

// Conditions for "if": { "var": name, "equals": v } | { "var": name, "not": v } |
// { "all": [...] } | { "any": [...] } | { "not": cond } | true | false.
bool RiPlotCond ( const RiJson &c, RiPlotCtx &ctx );

// Named constants (DATATYPE_DATA, WIDGET_TEXTBOX, PERSON_STATUS_DEAD, SCREEN_FILESERVERSCREEN,
// ...): a number is itself, a string is looked up in the table. Unknown names warn and give def.
int RiPlotConst ( const RiJson *v, int def, RiPlotCtx &ctx );

#endif
