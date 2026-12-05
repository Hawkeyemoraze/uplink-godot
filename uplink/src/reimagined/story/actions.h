// ReImagined (F-BEATS): actions. One list format shared by story beats, mission
// results, mail replies and phone-call choices:
//
//     "do": [ { "set_flag": "b3.lattice.joined" },
//             { "mail": { "from": "lattice.wren", "subject": "...", "body": "..." } },
//             { "if": { "flag": "b3.echoes.sold" }, "then": [ ... ], "else": [ ... ] } ]
//
// Each entry is an object with one action key. A feature adds an action with
// RI_REGISTER_ACTION in its own file. This file has no engine dependencies.

#ifndef _included_reimagined_story_actions_h
#define _included_reimagined_story_actions_h

#include <string>

#include "reimagined/core/registrar.h"
#include "reimagined/cond/cond.h"
#include "reimagined/data/rijson.h"

struct RiActionContext
{
    std::string   storyline;        // "" outside a storyline
    std::string   beat;             // beat, mission or dialogue id, for messages
    std::string   source;           // data file, for warnings
    RiCondContext cond;             // token expansion and beat time for conditions and text
};

typedef void (*RiActionFn) ( const RiJson &args, RiActionContext &ctx );

bool RiActionRegister  ( const char *key, RiActionFn fn );
bool RiActionKnown     ( const char *key );

// Runs a list (or a single action object). Unknown actions are skipped with a DATA warning.
// Returns the number of actions run.
int  RiActionsRun      ( const RiJson &list, RiActionContext &ctx );

// Checks a list without running it: every key must be registered. Returns the number of problems.
int  RiActionsValidate ( const RiJson &list, const char *where );

// Expanded string argument: a bare string is the first field asked for.
std::string RiActionArg ( const RiJson &args, const char *field, RiActionContext &ctx, const char *def = "" );

struct RiActionRegistrar { RiActionRegistrar ( const char *key, RiActionFn fn ) { RiActionRegister ( key, fn ); } };
#define RI_REGISTER_ACTION(key, fn)  static RiActionRegistrar RI_UNIQUE_NAME(ri_action_) ( key, fn )

#endif
