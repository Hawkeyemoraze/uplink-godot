// ReImagined (command layer): see session_ops.h.
#include "stdafx.h"
#include <string.h>
#ifndef _WIN32
#include <strings.h>  // lint-ok: guarded by _WIN32
#endif
#include <stdlib.h>
#include <algorithm>
#include <string>
#include <vector>
#include "eclipse.h"
#include "app/app.h"
#include "app/globals.h"
#include "game/game.h"
#include "game/scriptlibrary.h"
#include "game/data/data.h"
#include "interface/interface.h"
#include "interface/localinterface/hud_interface.h"
#include "interface/remoteinterface/remoteinterface.h"
#include "mainmenu/mainmenu.h"
#include "options/options.h"
#include "world/agent.h"
#include "world/connection.h"
#include "world/world.h"
#include "world/player.h"
#include "world/vlocation.h"
#include "world/computer/recordbank.h"
#include "reimagined/cmd/cmd.h"
#include "reimagined/cmd/session_ops.h"
#include "reimagined/difficulty/difficulty_game.h"
#include "reimagined/opening/opening.h"
#include "reimagined/story/story.h"

#include "mmgr.h"

#ifdef _WIN32
#define RI_STRICMP _stricmp
#else
#define RI_STRICMP strcasecmp
#endif

namespace {

void SetCaption ( const char *name, const char *text )
{
    Button *b = EclGetButton ( (char *) name );
    if ( b ) b->SetCaption ( (char *) text );
}

// The registration page's own rules (ScriptLibrary::Script33), checked first so a refusal is a code, not a message box.
bool HandleOk ( const std::string &h, std::string &why )
{
    if ( h.empty () || h == "Fill this in" ) { why = "enter a handle"; return false; }
    if ( h.size () >= SIZE_AGENT_HANDLE ) { why = "the handle is too long"; return false; }
    if ( h.find_first_of ( ":/\\?.,\"<>|* " ) != std::string::npos ) { why = "handles cannot contain : / \\ ? . , \" < > | * or spaces"; return false; }
    if ( h == RECORDBANK_ADMIN || h == RECORDBANK_READWRITE || h == RECORDBANK_READONLY || h == "NEWAGENT" ) { why = "that handle is reserved"; return false; }
    return true;
}

}   // namespace

bool RiSessionRunning ()
{
    // RiCmdInSession reads the world without Game::GetWorld, which asserts before the first new game
    if ( !RiCmdInSession () ) return false;
    Player *p = game->GetWorld ()->GetPlayer ();
    return p && strcmp ( p->handle.c_str (), "NEWAGENT" ) != 0;
}

void RiSessionAgents ( std::vector<std::string> &out )
{
    out.clear ();
    DArray<char *> *existing = App::ListExistingGames ();
    for ( int i = 0; existing && i < existing->Size (); ++i )
        if ( existing->ValidIndex ( i ) && existing->GetData ( i ) ) {
            out.push_back ( existing->GetData ( i ) );
            delete [] existing->GetData ( i );
        }
    delete existing;
    std::sort ( out.begin (), out.end () );
}

void RiSessionCities ( std::vector<std::string> &out )
{
    out.clear ();
    bool def = game && game->GetWorldMapType () == Game::defconworldmap;
    int n = def ? NUM_PHYSICALGATEWAYLOCATIONS_DEFCON : NUM_PHYSICALGATEWAYLOCATIONS;
    for ( int k = 0; k < n; ++k ) out.push_back ( def ? PHYSICALGATEWAYLOCATIONS_DEFCON [k].city : PHYSICALGATEWAYLOCATIONS [k].city );
}

RiSessionResult RiSessionNew ( const RiNewAgent &a, std::string &why )
{
    if ( !game ) { why = "no game object"; return RI_SESSION_FAILED; }
    if ( RiSessionRunning () ) { why = "an agent is logged in (session.end first)"; return RI_SESSION_RUNNING; }
    if ( !HandleOk ( a.handle, why ) ) return RI_SESSION_BAD_HANDLE;
    if ( a.password.empty () || a.password.size () > 32 ) { why = "the password must be 1 to 32 characters"; return RI_SESSION_BAD_PASSWORD; }
    std::vector<std::string> agents;
    RiSessionAgents ( agents );
    if ( std::find ( agents.begin (), agents.end (), a.handle ) != agents.end () ) { why = "an agent called " + a.handle + " already exists"; return RI_SESSION_EXISTS; }
    if ( !a.difficulty.empty () ) {
        int n = RiDiffChoiceCount (), k = 0;
        while ( k < n && RiDiffChoiceId ( k ) != a.difficulty ) ++k;
        if ( k == n ) { why = "unknown difficulty " + a.difficulty; return RI_SESSION_UNKNOWN_DIFFICULTY; }
        RiDiffSetPendingIndex ( k );                  // what the difficulty panel on the login screen does
    }

    {   // UPLINK_SEED=<n> fixes the random world, as in the smoke tests (the game seeds from the clock otherwise)
        const char *seedEnv = getenv ( "UPLINK_SEED" );
        if ( seedEnv && *seedEnv ) srand ( (unsigned) strtoul ( seedEnv, NULL, 10 ) );
    }
    ScriptLibrary::RunScript ( 90 );                  // new game, as the login screen does it
    if ( !game->IsRunning () ) { why = "the new game did not start"; return RI_SESSION_FAILED; }
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 3 );   // "Create your agent profile"
    if ( !EclGetButton ( (char *) "nametext 0 0" ) ) { why = "the registration screen did not appear"; return RI_SESSION_FAILED; }

    if ( !a.background.empty () ) {
        int n = RiOpeningChoiceCount (), k = 0;
        while ( k++ < n && RiOpeningChoiceId ( RiOpeningPendingIndex () ) != a.background ) RiOpeningCyclePending ();
        if ( RiOpeningChoiceId ( RiOpeningPendingIndex () ) != a.background ) { why = "unknown background " + a.background; return RI_SESSION_UNKNOWN_BACKGROUND; }
    }
    SetCaption ( "nametext 0 0", a.handle.c_str () );
    SetCaption ( "passwordtext 0 0", a.password.c_str () );
    SetCaption ( "passwordtext2 0 0", a.password.c_str () );
    ScriptLibrary::RunScript ( 33 );                  // the registration Done button
    Player *pl = game->GetWorld ()->GetPlayer ();
    if ( strcmp ( pl->handle.c_str (), a.handle.c_str () ) != 0 ) { why = "registration did not complete"; return RI_SESSION_FAILED; }
    app->GetOptions ()->SetOptionValue ( "game_firsttime", 0 );   // the first game happened (Script42 does this in the intro)
    if ( a.opening ) RiStorySetFlag ( "c6.opening_opted_in", 1 );  // as answering Yes to the tutorial question

    RiSessionResult result = RI_SESSION_OK;
    if ( !a.city.empty () ) {
        bool def = game->GetWorldMapType () == Game::defconworldmap;
        int n = def ? NUM_PHYSICALGATEWAYLOCATIONS_DEFCON : NUM_PHYSICALGATEWAYLOCATIONS, k = 0;
        for ( ; k < n; ++k ) {
            const PhysicalGatewayLocation &p = def ? PHYSICALGATEWAYLOCATIONS_DEFCON [k] : PHYSICALGATEWAYLOCATIONS [k];
            if ( RI_STRICMP ( p.city, a.city.c_str () ) == 0 ) { pl->GetLocalHost ()->SetPLocation ( p.x, p.y ); break; }
        }
        if ( k == n ) { why = "unknown city " + a.city + " (agent created at the default city)"; result = RI_SESSION_UNKNOWN_CITY; }
    }

    // The rest of registration, as the game's short path does it (Script36 then Script42, without the
    // start-up animation): leave the Uplink registration server for the agent's own gateway, then the
    // HUD. The gateway location was set above, as clicking a city on the gateway screen does.
    pl->GetConnection ()->Disconnect ();
    pl->GetConnection ()->Reset ();
    game->GetInterface ()->GetRemoteInterface ()->RunNewLocation ();
    game->GetInterface ()->GetRemoteInterface ()->RunScreen ( 5 );
    ScriptLibrary::RunScript ( 42 );
    return result;
}

RiSessionResult RiSessionLoad ( const std::string &handle, std::string &why )
{
    if ( !game || !app || !app->GetMainMenu () ) { why = "no game object"; return RI_SESSION_FAILED; }
    if ( RiSessionRunning () ) { why = "an agent is logged in (session.end first)"; return RI_SESSION_RUNNING; }
    std::vector<std::string> agents;
    RiSessionAgents ( agents );
    if ( std::find ( agents.begin (), agents.end (), handle ) == agents.end () ) { why = "no saved agent called " + handle + " (see session.list)"; return RI_SESSION_NO_AGENT; }
    // the login screen's Proceed (LoginInterface::ProceedClick), without its one-frame timer
    app->GetMainMenu ()->RunScreen ( MAINMENU_LOADING );
    app->SetNextLoadGame ( handle.c_str () );
    ScriptLibrary::RunScript ( 91 );
    if ( !game->IsRunning () || !game->GetWorld () || strcmp ( game->GetWorld ()->GetPlayer ()->handle.c_str (), handle.c_str () ) != 0 ) {
        why = "the save of " + handle + " did not load";
        return RI_SESSION_FAILED;
    }
    return RI_SESSION_OK;
}

RiSessionResult RiSessionEnd ( std::string &why )
{
    if ( !RiSessionRunning () ) { why = "no agent is logged in"; return RI_SESSION_NO_AGENT; }
    HUDInterface::CloseGame ();                       // disconnect, save, pause, back to the login screen
    return RI_SESSION_OK;
}
