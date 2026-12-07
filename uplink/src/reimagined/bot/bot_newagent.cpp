// ReImagined: bot command "newagent [handle] [background=<id>] [city=<name>]" (docs/reimagined/BOT.md).
// Does what the login screen's New Game plus the registration page do, so a scripted run needs no saved agent:
// new world, register the agent, optional starting background (C6) and gateway city (list: "newagent cities").
#include "stdafx.h"
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#endif
#include <stdlib.h>
#include <string>
#include <vector>
#include "eclipse.h"
#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "game/scriptlibrary.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "mainmenu/mainmenu.h"
#include "options/options.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "reimagined/bot/bot.h"
#include "reimagined/opening/opening.h"
#include "reimagined/cmd/session_ops.h"

#ifdef _WIN32
#define RI_STRICMP _stricmp
#else
#define RI_STRICMP strcasecmp
#endif

namespace {

static std::string BotNewAgent ( const std::string &args )
{
    // tokens: first bare word = handle; background=<id>; city=<name with underscores for spaces>
    std::string handle = "BotAgent", background, city;
    size_t i = 0;
    while ( i < args.size () ) {
        size_t j = args.find ( ' ', i ); if ( j == std::string::npos ) j = args.size ();
        std::string t = args.substr ( i, j - i ); i = j + 1;
        if ( t.empty () ) continue;
        if ( t == "cities" ) {
            std::string out;
            bool def = game && game->GetWorldMapType () == Game::defconworldmap;
            int n = def ? NUM_PHYSICALGATEWAYLOCATIONS_DEFCON : NUM_PHYSICALGATEWAYLOCATIONS;
            for ( int k = 0; k < n; ++k ) { out += def ? PHYSICALGATEWAYLOCATIONS_DEFCON [k].city : PHYSICALGATEWAYLOCATIONS [k].city; out += "\n"; }
            return out;
        }
        if ( t.compare ( 0, 11, "background=" ) == 0 ) background = t.substr ( 11 );
        else if ( t.compare ( 0, 5, "city=" ) == 0 ) { city = t.substr ( 5 ); for ( size_t k = 0; k < city.size (); ++k ) if ( city [k] == '_' ) city [k] = ' '; }
        else handle = t.substr ( 0, 20 );
    }
    // ReImagined (command layer): the same path as the session.new command (cmd/session_ops.h)
    RiNewAgent a;
    a.handle = handle; a.password = "bot"; a.background = background; a.city = city;
    std::string why;
    RiSessionResult r = RiSessionNew ( a, why );
    if ( r == RI_SESSION_UNKNOWN_CITY ) return "error: " + why + "; see newagent cities";
    if ( r != RI_SESSION_OK ) return "error: " + why;
    return "ok handle=" + handle + " background=" + ( background.empty () ? "none" : background ) + " city=" + ( city.empty () ? "default" : city );
}

// "option <name>": the value of one game option (read only), e.g. game_firsttime after newagent.
static std::string BotOption ( const std::string &args )
{
    if ( !app || !app->GetOptions () ) return "error: no options";
    if ( args.empty () ) return "error: usage option <name>";
    Option *o = app->GetOptions ()->GetOption ( (char *) args.c_str () );
    if ( !o ) return "error: unknown option " + args;
    return args + "=" + std::to_string ( o->value );
}

struct NewAgentRegistrar { NewAgentRegistrar () { RiBotRegisterCommand ( "newagent", BotNewAgent ); RiBotRegisterCommand ( "option", BotOption ); } };
static NewAgentRegistrar g_newAgent;

} // namespace
