// ReImagined (command layer): starting, loading and ending an agent session, shared by the session.* commands
// (cmd_session.cpp), the bot "newagent" word and any front end. Each does what the login screen and the
// registration page do, through their own scripts (docs/reimagined/COMMANDS.md).
#ifndef _included_reimagined_session_ops_h
#define _included_reimagined_session_ops_h

#include <string>
#include <vector>

struct RiNewAgent
{
    std::string handle;
    std::string password;
    std::string background;     // C6 starting background id ("" = none)
    std::string city;           // gateway city ("" = default)
    std::string difficulty;     // difficulty preset id ("" = the pending one)
    bool        opening;        // opt in to the C6 opening day (as answering Yes to the tutorial question)
    RiNewAgent () : opening ( false ) {}
};

enum RiSessionResult {
    RI_SESSION_OK, RI_SESSION_RUNNING, RI_SESSION_BAD_HANDLE, RI_SESSION_BAD_PASSWORD, RI_SESSION_EXISTS,
    RI_SESSION_UNKNOWN_BACKGROUND, RI_SESSION_UNKNOWN_CITY, RI_SESSION_UNKNOWN_DIFFICULTY, RI_SESSION_NO_AGENT, RI_SESSION_FAILED
};

// true while an agent other than the intro's NEWAGENT is playing
bool RiSessionRunning ();
// Saved agents (the login screen's list), sorted.
void RiSessionAgents ( std::vector<std::string> &out );
// New world + registration (login New Game, registration Done). 'why' explains a failure.
// RI_SESSION_UNKNOWN_CITY leaves the agent created at the default city.
RiSessionResult RiSessionNew ( const RiNewAgent &agent, std::string &why );
// Loads a saved agent as the login screen's Proceed does.
RiSessionResult RiSessionLoad ( const std::string &handle, std::string &why );
// Saves and logs out to the login screen, as the HUD's main-menu button does.
RiSessionResult RiSessionEnd ( std::string &why );
// Gateway cities for 'city'.
void RiSessionCities ( std::vector<std::string> &out );

#endif
