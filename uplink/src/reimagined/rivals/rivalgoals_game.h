// ReImagined (rival goals): engine side. Design: docs/reimagined/RIVALGOALS.md
#ifndef _included_reimagined_rivalgoals_game_h
#define _included_reimagined_rivalgoals_game_h
#include <string>
#include <vector>

// One simulated day of goals for every rival. Called by RiRivalsDaily after the income model.
void RiRivalGoalsDaily ();

// The bot command "rivals ..." (smoke tests call it like the bot does).
std::string RiRivalGoalsBot ( const std::string &args );

// One row per roster rival, as "rivals list" and the command rivals.list show them. false: no game.
struct RiRivalRow
{
    std::string handle, name, status, state, goal, target;       // status: the screen's (translated) word; state: exposed|allied|hostile|watching|active
    int progress, needed, grudge, notoriety, contracts, raids;
    long long money, score;
    bool exposed, allied;
    RiRivalRow () : progress ( 0 ), needed ( 0 ), grudge ( 0 ), notoriety ( 0 ), contracts ( 0 ), raids ( 0 ), money ( 0 ), score ( 0 ), exposed ( false ), allied ( false ) {}
};
struct RiRivalSummary
{
    long long completed, abandoned, frames, scrubbed, day;
    int traces, hunts;
    RiRivalSummary () : completed ( 0 ), abandoned ( 0 ), frames ( 0 ), scrubbed ( 0 ), day ( 0 ), traces ( 0 ), hunts ( 0 ) {}
};
bool RiRivalGoalsRows ( std::vector<RiRivalRow> &rows, RiRivalSummary &sum );

// Test/smoke: the forged log of a framing trace exists / is still there.
bool RiRivalGoalsFrameLogPresent ( int trace );

// The Rivals screen's actions. Follow: a trail that is a lead or better hands over the rival's gateway (added to the
// player's links); returns its IP, or "" with the reason in why. Locate: adds the server holding a frame's forged log
// to the player's links; returns its IP, or "".
std::string RiRivalGoalsFollow ( int trace, std::string *why );
std::string RiRivalGoalsLocateFrame ( int trace, std::string *why );
// The IP of the server holding a frame's forged log, and whether it is in the player's links.
std::string RiRivalGoalsFrameServer ( int trace, bool *linked );
#endif
