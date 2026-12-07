// ReImagined (command layer step 3, docs/reimagined/COMMANDS.md): helpers for bot text commands that are
// formatters over the shared game commands, so the bot text, the Godot apps and the command API share one
// implementation. Ask runs a command; Refused turns a failed reply into the bot's error line.
#ifndef _included_reimagined_botcmd_h
#define _included_reimagined_botcmd_h

#include <string>
#include <vector>

#include "reimagined/cmd/cmd.h"

namespace RiBotCmd {

inline RiJson Ask ( const char *name, const RiJson &args = RiJson::Object () )
{
    return RiCmdRun ( name, args );
}

// false when the command succeeded; otherwise 'text' is the bot's error line ("no_game" keeps the old wording)
inline bool Refused ( const RiJson &reply, std::string &text )
{
    if ( reply.GetBool ( "ok", false ) ) return false;
    const RiJson *e = reply.Get ( "error" );
    std::string code = e ? e->GetString ( "code", "" ) : "";
    text = code == "no_game" ? std::string ( "error: no game running\n" ) : "error: " + ( e ? e->GetString ( "message", "" ) : code ) + "\n";
    return true;
}

inline const RiJson &Result ( const RiJson &reply )
{
    static const RiJson none = RiJson::Object ();
    const RiJson *r = reply.Get ( "result" );
    return r ? *r : none;
}

inline double Number ( const RiJson &j, const char *key )
{
    const RiJson *v = j.Get ( key );
    return v && v->type == RiJson::NUMBER ? v->number : 0;
}

inline const std::vector<RiJson> &Items ( const RiJson &j, const char *key )
{
    static const std::vector<RiJson> none;
    const RiJson *v = j.Get ( key );
    return v && v->type == RiJson::ARRAY ? v->items : none;
}

}   // namespace RiBotCmd

#endif
