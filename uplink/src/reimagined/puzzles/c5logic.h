/*

  ReImagined: C5 one-off puzzle hacks, rules without any UI.

  Pure C++ (no game headers), so tests/reimagined can check every rule and
  every shipped layout standalone. The game side (screens, placement, save,
  hints) is in c5game.h; the five screens are kind_*.cpp.

  Puzzle files (JSON in data/puzzles/) hold one or more puzzles:

    { "format": 1, "puzzles": [ {
        "id": "classic_arc_maze", "kind": "fsmaze",
        "title": "...", "help": [ "...", "..." ],
        "contact": "internal@Arunmor.net",       // who sends the hint mail
        "hint": "...",                           // hint mail body (after 2 failures)
        "lockout_seconds": 20,                   // trace penalty on a failure
        "hint_after": 2, "fallback_after": 3,
        "layout": { ... kind specific, see below ... }
    } ] }

  Kinds (see docs/reimagined/PUZZLES.md for the layout fields):

    fsmaze       RiC5Maze       directory tree with tokens, links, decoys, move budget
    memdump      RiC5Dump       hex dump; follow a pointer chain to the real key
    breach       RiC5Breach     2..4 nodes armed separately, fired inside a window
    switchboard  RiC5Switch     patch panel graph; route trunks, keep emergency lines
    forensics    RiC5Forensics  order log lines across time zones, tag the forgery

  Every kind can write and read its progress as a short string, so a long
  puzzle survives disconnects, and has a solver used by the tests, the smoke
  test and layout validation.

  */

#ifndef _included_reimagined_c5logic_h
#define _included_reimagined_c5logic_h

#include <map>
#include <set>
#include <string>
#include <vector>

#include "reimagined/security/puzzlelogic.h"        // RiRng, RiLightsOut

class RiJson;

#define RI_C5_MAX_ID    64


// ---- Definitions -----------------------------------------------------------------

struct RiC5PuzzleDef
{
    std::string id;
    std::string kind;                   // fsmaze memdump breach switchboard forensics
    std::string title;
    std::vector<std::string> help;
    std::string contact;                // hint mail sender ("" = "internal@Uplink.net")
    std::string hint;
    int lockoutseconds;
    int hintafter;                      // failures before the hint mail
    int fallbackafter;                  // failures before the fallback is offered
    std::string fallback;               // "story" (the story offers another path), "bruteforce"
                                        // (a slow forced unlock under trace), or "none"
    bool copygoal;                      // fsmaze: taking the goal copies it to the gateway
    std::string source;                 // file it came from (warnings)
    const RiJson *layout;               // owned by the def store

    RiC5PuzzleDef () : lockoutseconds ( 20 ), hintafter ( 2 ), fallbackafter ( 3 ), fallback ( "story" ),
                       copygoal ( true ), layout ( NULL ) {}
};

void                 RiC5DefsClear ();
// Adds (or replaces, by id) the puzzles of one parsed file. Problems go to warnings.
void                 RiC5DefsApplyFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings );
int                  RiC5DefCount ();
const RiC5PuzzleDef *RiC5DefAt ( int index );
const RiC5PuzzleDef *RiC5DefFind ( const char *id );

// Checks that a definition's layout builds and is solvable (tests, load-time warnings).
bool RiC5ValidateDef ( const RiC5PuzzleDef &def, unsigned int seed, std::string &error );

// Stable hash for seeds (FNV-1a).
unsigned int RiC5Hash ( const char *text, unsigned int salt );


// ---- Progress strings ------------------------------------------------------------
// "key=value;key=value". Values may not contain ';' or '='.

typedef std::map<std::string, std::string> RiC5Kv;
std::string RiC5KvWrite ( const RiC5Kv &kv );
RiC5Kv      RiC5KvRead  ( const std::string &text );
// Story variables ("{mole}" -> "J. Smith") applied by every Load/Build until reset
// to NULL. They replace "variants" picks of the same name. Not thread safe.
void RiC5SetLoadVariables ( const RiC5Kv *vars );

std::string RiC5JoinInts ( const std::vector<int> &v );          // "1,2,3"
std::vector<int> RiC5SplitInts ( const std::string &text );


// ---- Filesystem Maze ---------------------------------------------------------------

struct RiC5MazeNode
{
    std::string path;           // "/var/log"
    std::string kind;           // dir file link token goal
    std::string needs;          // dir: token id that unlocks it
    std::string target;         // link: path it leads to
    std::string grants;         // token: token id it gives when read
    std::string text;           // file/token/goal: what read shows
    bool        decoy;          // dir: entering it logs you (trace penalty)
    RiC5MazeNode () : decoy ( false ) {}
};

class RiC5Maze
{
public:
    enum Result { OK, LOCKED, DECOY, LINKED, NOTFOUND, BUDGET, NOTADIR };

    RiC5Maze () : budget ( 30 ), moves ( 0 ), solved ( false ) {}

    bool Load ( const RiJson &layout, RiRng &seeded, std::string &error );

    // Navigation
    const std::string &Cwd () const { return cwd; }
    std::vector<int> Children ( const std::string &dir ) const;     // node indices, sorted by path
    const RiC5MazeNode *Node ( int index ) const;
    int  Find ( const std::string &path ) const;                     // -1 if none
    int  NodeCount () const { return (int) nodes.size (); }

    // Player actions. Moves cost one of the budget; running out returns BUDGET
    // (the caller applies the lockout and calls ResetAfterLockout).
    Result Open ( const std::string &path );        // child dir or link
    Result Back ();
    Result Read ( const std::string &path, std::string &text );     // tokens are taken when read
    Result Take ( const std::string &path );        // the goal file: solves
    void   ResetAfterLockout ();                     // back to root, budget refilled, tokens kept

    bool HasToken ( const std::string &token ) const { return tokens.count ( token ) > 0; }
    const std::set<std::string> &Tokens () const { return tokens; }
    int  Moves () const { return moves; }
    int  Budget () const { return budget; }
    void SetBudget ( int b ) { if ( b > 0 ) budget = b; }
    bool Solved () const { return solved; }
    const std::string &GoalPath () const { return goal; }

    std::string SaveProgress () const;
    void        LoadProgress ( const std::string &text );

    // Shortest list of actions from the current state to the goal, ignoring the
    // budget: "open:/a", "read:/a/b", "back", "take:/x". Empty if unsolvable.
    std::vector<std::string> Solve () const;
    // Applies one action from Solve() (for the test solver).
    Result Apply ( const std::string &action );

    static std::string Parent ( const std::string &path );
    static std::string Leaf ( const std::string &path );

private:
    bool Spend ();
    std::vector<RiC5MazeNode> nodes;
    std::string cwd, goal;
    std::set<std::string> tokens;
    int budget, moves;
    bool solved;
};


// ---- Memory Dump Search -------------------------------------------------------------

class RiC5Dump
{
public:
    RiC5Dump () {}

    // Builds the dump: seeded noise, the story plants and the pointer chain.
    bool Build ( const RiJson &layout, RiRng &seeded, std::string &error );

    const std::vector<unsigned char> &Bytes () const { return bytes; }
    int  Size () const { return (int) bytes.size (); }
    const std::string &Key () const { return key; }
    int  ChainStart () const { return chain.empty () ? 0 : chain[0]; }
    const std::vector<int> &Chain () const { return chain; }      // offsets of each chain step
    const std::vector<int> &DecoyOffsets () const { return decoys; }

    // Search forward from 'from' (wrapping): plain text, or hex bytes ("4b 45 59",
    // "4B4559"), or "0x..." / "$..." is treated as hex bytes too. -1 if not found.
    int Search ( const std::string &query, int from ) const;
    static bool ParseOffset ( const std::string &text, int &offset );       // "0x1f40", "1f40h", "8000"

    bool CheckKey ( const std::string &guess ) const;        // case-insensitive, trims spaces

    // Pointer-like spots (for the Dump_Analyser V2 idea): offsets of "0x" + 4 hex digits.
    std::vector<int> PointerSpots () const;
    bool IsPrintable ( int offset ) const;

private:
    bool Place ( int offset, const std::string &text, std::vector<bool> &used, std::string &error );
    int  FreeSpot ( int length, std::vector<bool> &used, RiRng &rng ) const;
    std::vector<unsigned char> bytes;
    std::vector<int> chain, decoys;
    std::string key;
};


// ---- Coordinated Breach ----------------------------------------------------------------

struct RiC5BreachNode
{
    std::string name;           // shown in the sequencer ("Backbone node 2")
    std::string arm;            // "lightsout" or "code"
    std::string code;           // arm=code: the code
    std::string notes;          // text shown on that node (clues, timing constraints)
    int         size;           // arm=lightsout: grid size
    RiC5BreachNode () : size ( 4 ) {}
};

struct RiC5BreachRule           // fire(b) - fire(a) must be in [min, max] seconds
{
    int a, b, min, max;
};

class RiC5Breach
{
public:
    enum Fire { FIRE_OK, FIRE_NOTARMED, FIRE_DONE, FIRE_COMPLETE, FIRE_FAILED };

    RiC5Breach () : window ( 90 ), windowstart ( -1 ), solved ( false ) {}

    bool Load ( const RiJson &layout, unsigned int seed, std::string &error );
    void SetWindow ( int seconds ) { if ( seconds > 0 ) window = seconds; }

    int  NodeCount () const { return (int) nodes.size (); }
    const RiC5BreachNode &NodeAt ( int i ) const { return nodes[i]; }
    const std::vector<RiC5BreachRule> &Rules () const { return rules; }
    int  Window () const { return window; }

    // State
    bool Armed ( int i ) const       { return i >= 0 && i < (int) armed.size () && armed[i]; }
    bool AllArmed () const;
    int  Offset ( int i ) const      { return i >= 0 && i < (int) offsets.size () ? offsets[i] : 0; }
    void SetOffset ( int i, int seconds );          // clamped to 0..window
    int  FiredAt ( int i ) const     { return i >= 0 && i < (int) fired.size () ? fired[i] : -1; }   // seconds, -1 = not fired
    int  WindowStart () const        { return windowstart; }       // absolute seconds, -1 = not running
    bool Solved () const             { return solved; }

    void Arm ( int i );
    bool CheckCode ( int i, const std::string &code ) const;

    // Manual firing at absolute time 'now' (seconds). The first fire opens the window.
    Fire FireNode ( int i, int now );
    // Runs the stored schedule from 'now' (every node armed). Returns FIRE_COMPLETE or FIRE_FAILED.
    Fire RunSchedule ( int now );
    // Window over without every node fired? Returns true once (then the caller fails it).
    bool Expired ( int now ) const;
    // Failure: disarms everything and closes the window.
    void Reset ();

    // Do the rules hold for these fire times (relative seconds, all < window)?
    bool RulesHold ( const std::vector<int> &times, int *brokenrule = NULL ) const;
    // A schedule that satisfies every rule inside the window (search), or empty.
    std::vector<int> FindSchedule () const;
    // Fired spread under half the window (stat "breach_perfect").
    bool Perfect () const;

    std::string SaveProgress () const;
    void        LoadProgress ( const std::string &text );

private:
    std::vector<RiC5BreachNode> nodes;
    std::vector<RiC5BreachRule> rules;
    std::vector<int> armed, offsets, fired;
    int window, windowstart;
    bool solved;
};


// ---- Switchboard ---------------------------------------------------------------------

struct RiC5SwitchNode
{
    std::string id;             // "T1", "J3", "P2"
    std::string label;          // trunk: what it carries; port: region name
    char        type;           // 'T' trunk, 'J' junction, 'P' port
    double      row, col;       // optional board position ("row": 0..rows-1, "col": 0..1 across the middle); row < 0 = automatic
    RiC5SwitchNode () : type ( 'J' ), row ( -1.0 ), col ( 0.5 ) {}
};

class RiC5Switch
{
public:
    enum Toggle { TOGGLED, EMERGENCY, NOSUCHPATCH };

    RiC5Switch () : solved ( false ) {}

    bool Load ( const RiJson &layout, std::string &error );

    int NodeCount () const { return (int) nodes.size (); }
    const RiC5SwitchNode &NodeAt ( int i ) const { return nodes[i]; }
    int NodeIndex ( const std::string &id ) const;
    int PatchCount () const { return (int) patches.size (); }
    int PatchA ( int p ) const { return patches[p].first; }
    int PatchB ( int p ) const { return patches[p].second; }
    bool Active ( int p ) const { return p >= 0 && p < (int) active.size () && active[p]; }

    const std::vector<int> &GoalTrunks () const { return goaltrunks; }
    int SinkPort () const { return sinkport; }
    bool IsEmergencyTrunk ( int node ) const;
    int  EmergencyPort ( int trunk ) const;         // -1 if not an emergency trunk

    // Touching a patch with an end on a live emergency route is refused (EMERGENCY).
    Toggle TogglePatch ( int p );
    bool   PatchOnEmergency ( int p ) const;

    // Ports a trunk currently reaches.
    std::set<int> Reach ( int trunk ) const;
    // Every rule holds: goal trunks reach the sink and only the sink, no other trunk
    // reaches the sink, every emergency trunk reaches its port.
    bool GoalMet () const;
    bool EmergencyIntact () const;
    bool Solved () const { return solved; }
    bool Commit ();                    // solved = GoalMet (); returns it

    std::string SaveProgress () const;
    void        LoadProgress ( const std::string &text );

    // Patches to toggle (in order) to reach the goal, never touching an emergency
    // route. Empty if the goal is already met or impossible (check GoalMet()).
    std::vector<int> Solve () const;

private:
    bool MetWith ( const std::vector<int> &state ) const;
    std::set<int> ReachWith ( int trunk, const std::vector<int> &state ) const;
    std::vector<RiC5SwitchNode> nodes;
    std::vector< std::pair<int,int> > patches;
    std::vector<int> active, initial;
    std::vector<int> goaltrunks;
    std::map<int,int> emergency;       // trunk -> port
    int sinkport;
    bool solved;
};


// ---- Log Forensics ---------------------------------------------------------------------

struct RiC5LogEvent
{
    std::string time;           // "14:05" local
    int         zone;           // hours from UTC
    std::string system;
    std::string text;
    bool        forged;
    int         utc;            // minutes from midnight UTC (may be negative or > 1440)
};

class RiC5Forensics
{
public:
    enum Verdict { CORRECT, WRONGORDER, WRONGFORGED, NOSUSPECT };

    RiC5Forensics () : tagged ( -1 ), solved ( false ) {}

    bool Load ( const RiJson &layout, RiRng &seeded, std::string &error );

    int  EventCount () const { return (int) events.size (); }
    const RiC5LogEvent &EventAt ( int i ) const { return events[i]; }
    const std::vector<int> &Order () const { return order; }       // display order (event indices)
    void MoveUp ( int position );
    void MoveDown ( int position );
    void Tag ( int event );                          // the line that cannot be true (toggle)
    int  Tagged () const { return tagged; }
    const std::vector<std::string> &Suspects () const { return suspects; }
    const std::string &Answer () const { return answer; }

    // Checks the timeline (non-forged lines in UTC order) and the tagged line.
    Verdict Check () const;
    // Submits a suspect: on CORRECT the puzzle is solved with that name.
    Verdict Submit ( const std::string &suspect );
    bool Solved () const { return solved; }
    const std::string &Named () const { return named; }
    bool NamedCorrectly () const { return solved && named == answer; }

    std::string SaveProgress () const;
    void        LoadProgress ( const std::string &text );

    // Sorts the timeline and tags the forgery (test solver).
    void SolveTimeline ();
    static bool ParseClock ( const std::string &hhmm, int &minutes );

private:
    std::vector<RiC5LogEvent> events;
    std::vector<int> order;
    std::vector<std::string> suspects;
    std::string answer, named;
    int tagged;
    bool solved;
};

#endif
