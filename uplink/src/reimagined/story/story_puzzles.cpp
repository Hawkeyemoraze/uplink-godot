// ReImagined (B3 + C5): the story's "puzzle" action and what a solved puzzle means to a storyline.
//
//   { "puzzle": { "id": "sinkhole_switch", "server": "{var:switch.ip}" } }
//   { "puzzle": { "id": "echoes_lastcell", "servers": [ "{var:c1.ip}", "{var:c2.ip}", "{var:c3.ip}" ] } }
//   { "puzzle": { "id": "echoes_inquiry", "server": "IBI Case Files Database",
//                 "vars": { "{mole}": "{cast:mole}", "{rival}": "{cast:rival}" } } }
//
//   { "puzzle": { "id": "echoes_ledger_maze", "server": "IBI Case Files Database", "remove": true } }
//
// Places a C5 puzzle (puzzles/c5game.h) in front of the server's file server. One server per
// node for a Coordinated Breach. "vars" fills the puzzle's text variables from the story.
// "remove" takes an unsolved puzzle away again (the mission was finished the slow way).
//
// What comes back, as story flags that conditions can test:
//   c5.solved.<id>      the puzzle was solved
//   c5.correct.<id>     forensics: the right person was named
//   c5.fallback.<id>    the player failed often enough that the storyline should offer its slower path
// and, in the storyline that placed it, the variable "c5.answer.<id>" (forensics: who was named).

#include "stdafx.h"

#include <string>
#include <vector>

#include "reimagined/cond/cond.h"
#include "reimagined/data/rijson.h"
#include "reimagined/puzzles/c5game.h"
#include "reimagined/story/actions.h"
#include "reimagined/story/story.h"
#include "reimagined/story/story_game.h"

#include "mmgr.h"

namespace {

bool PlacePuzzle ( const RiJson &a, RiActionContext &ctx )
{
    std::string id = RiActionArg ( a, "id", ctx );
    if ( id.empty () ) { printf ( "DATA : %s: action \"puzzle\" needs an \"id\"\n", ctx.source.c_str () ); return false; }

    const RiJson *vars = a.IsObject () ? a.Get ( "vars" ) : NULL;
    if ( vars && vars->IsObject () ) for ( size_t i = 0; i < vars->members.size (); ++i ) {
        const RiJson &v = vars->members [i].second;
        if ( !v.IsString () ) continue;
        std::string value = RiCondExpand ( v.string, &ctx.cond );
        if ( !value.empty () && value [0] != '{' ) RiC5SetVariable ( id.c_str (), vars->members [i].first.c_str (), value.c_str () );
    }

    if ( a.IsObject () && a.GetBool ( "remove", false ) ) {
        if ( a.Has ( "server" ) ) RiC5Unplace ( RiCondExpand ( a.GetString ( "server", "" ), &ctx.cond ).c_str (), id.c_str () );
        return true;                    // nothing to take away is fine: it was solved
    }

    bool ok = false;
    const RiJson *servers = a.IsObject () ? a.Get ( "servers" ) : NULL;
    if ( servers && servers->IsArray () ) {
        std::vector<std::string> names;
        for ( size_t i = 0; i < servers->items.size (); ++i ) if ( servers->items [i].IsString () ) names.push_back ( RiCondExpand ( servers->items [i].string, &ctx.cond ) );
        std::vector<const char *> ptrs;
        for ( size_t i = 0; i < names.size (); ++i ) ptrs.push_back ( names [i].c_str () );
        ok = !ptrs.empty () && RiC5PlaceBreach ( id.c_str (), &ptrs [0], (int) ptrs.size () );
    }
    else {
        std::string server = a.IsObject () && a.Has ( "server" ) ? RiCondExpand ( a.GetString ( "server", "" ), &ctx.cond ) : "";
        ok = !server.empty () && RiC5Place ( server.c_str (), id.c_str () ) >= 0;
    }
    if ( !ok ) { printf ( "DATA : %s: action \"puzzle\": could not place \"%s\"\n", ctx.source.c_str (), id.c_str () ); return false; }
    if ( !ctx.storyline.empty () ) RiStorySetVar ( ctx.storyline, "c5.puzzle." + id, "1" );      // so the answer finds its storyline, also after loading
    return true;
}

void OnPuzzle ( const char *puzzleid, int event, const char *answer )
{
    if ( !puzzleid ) return;
    std::string id = puzzleid;
    if ( event == RI_C5_EVENT_FALLBACK ) RiStorySetFlag ( ( "c5.fallback." + id ).c_str (), 1 );
    if ( event != RI_C5_EVENT_SOLVED ) return;
    for ( int i = 0; i < RiStoryCount (); ++i ) {
        const RiStorylineDef *def = RiStoryAt ( i );
        if ( def && !RiStoryVar ( def->id, "c5.puzzle." + id ).empty () ) RiStorySetVar ( def->id, "c5.answer." + id, answer ? answer : "" );
    }
    if ( RiC5AnswerCorrect ( puzzleid ) ) RiStorySetFlag ( ( "c5.correct." + id ).c_str (), 1 );
    RiStorySetFlag ( ( "c5.solved." + id ).c_str (), 1 );
    // The mission completes while the player is still looking at the puzzle. Twice: a beat that
    // reads the answer first (Echoes E4), then the mission that waits for that beat.
    RiStoryUpdateNow ();
    RiStoryUpdateNow ();
}

struct Install
{
    Install () { RiStorySetPuzzleHook ( PlacePuzzle ); RiC5AddListener ( OnPuzzle ); }
};
Install g_install;

} // namespace
