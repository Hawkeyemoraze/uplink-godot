// ReImagined (F-COND): one condition language for story beats, tutorial steps,
// puzzle placement, achievements and events. See docs/reimagined/CONDITIONS.md.
//
// A condition is a JSON value:
//
//     { "all": [ { "connected_to": "Meridian Telecom Call Records" },
//                { "not": { "file_on": { "server": "ARC Central Mainframe", "title": "Revelation" } } },
//                { "any": [ { "flag": "b3.lattice.met" }, { "stat": "c3.se_wins", "min": 3 } ] } ] }
//
// true / false are constants; an object with several keys means "all of them".
// An unknown key makes the whole condition false (with one DATA warning).
//
// This file has no engine dependencies: world state is read through RiCondWorld,
// which cond_game.cpp implements for the real game and tests replace with a fake.
// Evaluation never changes anything. Poll at most every 2 real seconds, never per frame.

#ifndef _included_reimagined_cond_h
#define _included_reimagined_cond_h

#include <string>

#include "reimagined/core/registrar.h"
#include "reimagined/data/rijson.h"

struct RiCond;

struct RiCondContext
{
    RiCondContext () : beatMinutes ( -1 ), expand ( 0 ), user ( 0 ), storyline ( "" ) {}

    long long   beatMinutes;                                            // game minutes of the "current beat" for date_after "+3d"; -1: none
    std::string (*expand) ( const std::string &text, void *user );      // {cast:role}, {var:name} ... in string arguments; may be NULL
    void       *user;
    std::string storyline;                                              // owner storyline id, for "mission" ids without a prefix
};

// World access. Every method has a neutral default so a fake overrides only what it needs.
// Server arguments are a computer name or an IP address.
struct RiCondWorld
{
    virtual ~RiCondWorld () {}

    virtual int       Flag            ( const std::string & )                                 { return 0; }
    virtual long long Stat            ( const std::string & )                                 { return 0; }
    virtual long long AgentStat       ( const std::string & )                                 { return 0; }
    virtual bool      ConnectedTo     ( const std::string & /*server*/ )                      { return false; }
    virtual bool      RouteThrough    ( const std::string & /*server*/ )                      { return false; }
    virtual int       AccountLevel    ( const std::string & /*server*/ )                      { return -1; }      // -1: no code; 1 is admin
    virtual bool      FileOn          ( const std::string & /*server*/, const std::string & /*title*/, bool /*prefix*/ ) { return false; }
    virtual bool      FileOnGateway   ( const std::string & /*title*/, bool /*prefix*/ )      { return false; }
    virtual bool      LogOn           ( const std::string & /*server*/, const std::string & /*fromip*/, const std::string & /*contains*/ ) { return false; }
    virtual bool      RecordField     ( const std::string & /*server*/, const std::string & /*name*/, const std::string & /*field*/, std::string & /*out*/ ) { return false; }
    virtual int       PersonStatus    ( const std::string & /*name*/ )                        { return -1; }      // -1 unknown, 0 alive, 1 jailed, 2 dead
    virtual long long Money           ()                                                      { return 0; }
    virtual int       UplinkRating    ()                                                      { return 0; }       // index into the rating table
    virtual int       UplinkRatingByName ( const std::string & )                              { return -1; }
    virtual int       NeuromancerRating ()                                                    { return 0; }
    virtual double    SoftwareVersion ( const std::string & /*name*/ )                        { return -1.0; }    // < 0: not on the gateway
    virtual bool      HardwareInstalled ( const std::string & /*name*/ )                      { return false; }
    virtual int       HardwareValue   ( const std::string & /*type*/ )                        { return 0; }       // "cpu", "modem", "memory", "bandwidth"
    virtual bool      Running         ( const std::string & /*software*/ )                    { return false; }
    virtual bool      ScreenOpen      ( const std::string & /*name*/ )                        { return false; }
    virtual bool      RemoteScreen    ( const std::string & /*type*/, const std::string & /*server*/, int /*index*/ ) { return false; }
    virtual bool      MailReceived    ( const std::string & /*from*/, const std::string & /*subjectcontains*/ ) { return false; }
    virtual int       MissionState    ( const std::string & /*storyline*/, const std::string & /*id*/ ) { return 0; }   // RI_COND_MISSION_*
    virtual long long NowMinutes      ()                                                      { return 0; }
    virtual int       Loyalty         ()                                                      { return 0; }       // RI_COND_LOYALTY_*
    virtual int       Heat            ( const std::string & /*faction*/ )                     { return 0; }
    virtual int       DifficultyLevel ()                                                      { return 1; }       // 0 story, 1 agent, 2 veteran, 3 elite
};

#define RI_COND_MISSION_NONE        0
#define RI_COND_MISSION_OFFERED     1
#define RI_COND_MISSION_ACCEPTED    2
#define RI_COND_MISSION_DONE        3
#define RI_COND_MISSION_FAILED      4

#define RI_COND_LOYALTY_ARC        -1
#define RI_COND_LOYALTY_NONE        0
#define RI_COND_LOYALTY_ARUNMOR     1
#define RI_COND_LOYALTY_LATTICE     2

void         RiCondSetWorld ( RiCondWorld *world );     // not owned; NULL restores the built-in neutral world
RiCondWorld *RiCondGetWorld ();

// Never NULL: bad input parses to a condition that is always false. 'where' names
// the data file (and entry) for the warning.
RiCond *RiCondParse ( const RiJson &v, const char *where );
bool    RiCondEval  ( const RiCond *c, const RiCondContext *ctx = 0 );
void    RiCondFree  ( RiCond *c );
bool    RiCondIsConstFalse ( const RiCond *c );         // parse failed, or the data said false

// Convenience for one-off checks: parse, evaluate, free.
bool    RiCondCheck ( const RiJson &v, const RiCondContext *ctx = 0, const char *where = "" );

// Number of DATA warnings printed since start-up (tests).
int     RiCondWarningCount ();

// Extension point: a feature adds its own predicate without touching cond.cpp.
// 'args' is the value after the key (a string, number or object).
typedef bool (*RiCondFn) ( const RiJson &args, const RiCondContext *ctx );
bool RiCondRegister ( const char *key, RiCondFn fn );

struct RiCondRegistrar { RiCondRegistrar ( const char *key, RiCondFn fn ) { RiCondRegister ( key, fn ); } };
#define RI_REGISTER_COND(key, fn)  static RiCondRegistrar RI_UNIQUE_NAME(ri_cond_) ( key, fn )

// Helpers for predicate writers.
std::string RiCondArg     ( const RiJson &args, const char *field, const RiCondContext *ctx, const char *def = "" );   // expanded string; a bare string is the first field asked for
bool        RiCondHasArg  ( const RiJson &args, const char *field );
long long   RiCondNum     ( const RiJson &args, const char *field, long long def );
std::string RiCondExpand  ( const std::string &text, const RiCondContext *ctx );
// "+3d", "+12h", "+90m" (or a plain number of minutes) to minutes; -1 if not a duration.
long long   RiCondDurationMinutes ( const std::string &text );
// Game date to minutes (30-day months, as world/date.cpp counts).
long long   RiCondMinutes ( int year, int month, int day, int hour, int minute );

#endif
