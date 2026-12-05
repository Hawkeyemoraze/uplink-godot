// ReImagined (F-COND): tests for the condition language.

#include <stdio.h>
#include <string.h>

#include <map>
#include <string>

#include "reimagined/cond/cond.h"

static int failures = 0;
#define CHECK(cond) do { if ( !(cond) ) { printf ( "FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond ); ++failures; } } while (0)

struct FakeWorld : RiCondWorld
{
    std::map<std::string, int> flags;
    std::map<std::string, long long> stats;
    std::string target, bounce;
    long long money, now;
    int uplink, neuro, loyalty, difficulty, missionState;

    FakeWorld () : money ( 3000 ), now ( 1000 ), uplink ( 2 ), neuro ( 5 ), loyalty ( 0 ), difficulty ( 1 ), missionState ( 0 ) {}

    int       Flag ( const std::string &n )                          { return flags [n]; }
    long long Stat ( const std::string &k )                          { return stats [k]; }
    long long AgentStat ( const std::string &k )                     { return stats ["agent:" + k]; }
    bool      ConnectedTo ( const std::string &s )                   { return s == target; }
    bool      RouteThrough ( const std::string &s )                  { return s == bounce; }
    int       AccountLevel ( const std::string &s )                  { return s == "Bank" ? 2 : -1; }
    bool      FileOn ( const std::string &s, const std::string &t, bool prefix ) { return s == "Server" && ( prefix ? t == "Rev" : t == "Revelation" ); }
    bool      FileOnGateway ( const std::string &t, bool )           { return t == "notes"; }
    bool      LogOn ( const std::string &s, const std::string &from, const std::string &c ) { return s == "Server" && from == "player" && c == "Accessed"; }
    bool      RecordField ( const std::string &s, const std::string &n, const std::string &f, std::string &out )
    { if ( s != "DNS" || n != "host.example" || f != "Address" ) return false; out = "1.2.3.4"; return true; }
    int       PersonStatus ( const std::string &n )                  { return n == "Bob" ? 1 : n == "Eve" ? 2 : n == "Al" ? 0 : -1; }
    long long Money ()                                               { return money; }
    int       UplinkRating ()                                        { return uplink; }
    int       UplinkRatingByName ( const std::string &n )            { return n == "Experienced" ? 5 : n == "Novice" ? 2 : -1; }
    int       NeuromancerRating ()                                   { return neuro; }
    double    SoftwareVersion ( const std::string &n )               { return n == "Log_Deleter" ? 3.0 : -1.0; }
    bool      HardwareInstalled ( const std::string &n )             { return n == "Gateway Firewall"; }
    int       HardwareValue ( const std::string &t )                 { return t == "cpu" ? 120 : 0; }
    bool      Running ( const std::string &n )                       { return n == "Trace_Tracker"; }
    bool      ScreenOpen ( const std::string &n )                    { return n == "map"; }
    bool      RemoteScreen ( const std::string &t, const std::string &s, int i ) { return t == "menu" || ( s == "Server" && i == 3 ); }
    bool      MailReceived ( const std::string &f, const std::string &s ) { return f == "wren@lattice.net" && s == "Dial" ; }
    int       MissionState ( const std::string &l, const std::string &id ) { return l == "sink" && id == "s1" ? missionState : 0; }
    long long NowMinutes ()                                          { return now; }
    int       Loyalty ()                                             { return loyalty; }
    int       Heat ( const std::string &f )                          { return f == "feds" ? 40 : 0; }
    int       DifficultyLevel ()                                     { return difficulty; }
};

static std::string Expand ( const std::string &text, void * )
{
    if ( text == "{cast:mole}" ) return "Bob";
    if ( text == "{var:server}" ) return "Server";
    return text;
}

static bool Eval ( const char *json, const RiCondContext *ctx = 0 )
{
    RiJson j; std::string e;
    bool ok = RiJsonParse ( json, j, e );
    if ( !ok ) { printf ( "bad test json: %s (%s)\n", json, e.c_str () ); ++failures; return false; }
    RiCond *c = RiCondParse ( j, "test" );
    CHECK ( c != 0 );
    bool r = RiCondEval ( c, ctx );
    RiCondFree ( c );
    return r;
}

static bool MyPred ( const RiJson &args, const RiCondContext * ) { return args.IsNumber () && args.number == 7; }
RI_REGISTER_COND ( "test_seven", MyPred );

int main ()
{
    FakeWorld w;
    RiCondSetWorld ( &w );
    RiCondContext ctx;
    ctx.expand = Expand;
    ctx.beatMinutes = 900;
    ctx.storyline = "sink";

    // constants and combinators
    CHECK ( Eval ( "true" ) && !Eval ( "false" ) && Eval ( "{}" ) );
    CHECK ( Eval ( "{ \"all\": [] }" ) && !Eval ( "{ \"any\": [] }" ) );
    CHECK ( Eval ( "{ \"not\": false }" ) && !Eval ( "{ \"not\": { \"not\": false } }" ) );
    CHECK ( Eval ( "{ \"all\": [ true, { \"any\": [ false, true ] } ] }" ) );
    CHECK ( !Eval ( "{ \"all\": [ true, false ] }" ) );

    // flag
    CHECK ( !Eval ( "{ \"flag\": \"a.b\" }" ) );
    w.flags ["a.b"] = 1;
    CHECK ( Eval ( "{ \"flag\": \"a.b\" }" ) && Eval ( "{ \"flag\": { \"name\": \"a.b\", \"value\": true } }" ) );
    CHECK ( !Eval ( "{ \"flag\": { \"name\": \"a.b\", \"value\": false } }" ) && Eval ( "{ \"flag\": { \"name\": \"zz\", \"value\": false } }" ) );
    w.flags ["n"] = 3;
    CHECK ( Eval ( "{ \"flag\": { \"name\": \"n\", \"value\": 3 } }" ) && !Eval ( "{ \"flag\": { \"name\": \"n\", \"value\": 2 } }" ) );

    // stat / agent_stat
    w.stats ["c3.se_wins"] = 3; w.stats ["agent:b.banks"] = 5;
    CHECK ( Eval ( "{ \"stat\": { \"key\": \"c3.se_wins\", \"min\": 3 } }" ) && !Eval ( "{ \"stat\": { \"key\": \"c3.se_wins\", \"min\": 4 } }" ) );
    CHECK ( !Eval ( "{ \"stat\": { \"key\": \"c3.se_wins\", \"min\": 1, \"max\": 2 } }" ) && Eval ( "{ \"stat\": \"c3.se_wins\" }" ) );
    CHECK ( Eval ( "{ \"agent_stat\": { \"key\": \"b.banks\", \"min\": 5 } }" ) && !Eval ( "{ \"agent_stat\": { \"key\": \"b.banks\", \"min\": 6 } }" ) );

    // connection
    w.target = "Meridian"; w.bounce = "1.1.1.1";
    CHECK ( Eval ( "{ \"connected_to\": \"Meridian\" }" ) && !Eval ( "{ \"connected_to\": \"Other\" }" ) );
    CHECK ( Eval ( "{ \"connected_to\": { \"server\": \"Meridian\" } }" ) && !Eval ( "{ \"connected_to\": { \"ip\": \"9.9.9.9\" } }" ) );
    CHECK ( Eval ( "{ \"route_through\": \"1.1.1.1\" }" ) && !Eval ( "{ \"route_through\": \"2.2.2.2\" }" ) );
    CHECK ( Eval ( "{ \"logged_in\": \"Bank\" }" ) && !Eval ( "{ \"logged_in\": \"Nope\" }" ) );
    CHECK ( Eval ( "{ \"logged_in\": { \"server\": \"Bank\", \"security_max\": 2 } }" ) && !Eval ( "{ \"logged_in\": { \"server\": \"Bank\", \"security_max\": 1 } }" ) );

    // files, logs, records
    CHECK ( Eval ( "{ \"file_on\": { \"server\": \"Server\", \"title\": \"Revelation\" } }" ) && !Eval ( "{ \"file_on\": { \"server\": \"Server\", \"title\": \"Faith\" } }" ) );
    CHECK ( Eval ( "{ \"file_on\": { \"server\": \"{var:server}\", \"prefix\": \"Rev\" } }", &ctx ) );
    CHECK ( Eval ( "{ \"file_on_gateway\": \"notes\" }" ) && !Eval ( "{ \"file_on_gateway\": { \"title\": \"x\" } }" ) );
    CHECK ( Eval ( "{ \"log_on\": { \"server\": \"Server\", \"from_ip\": \"player\", \"contains\": \"Accessed\" } }" ) );
    CHECK ( !Eval ( "{ \"log_on\": { \"server\": \"Server\", \"from_ip\": \"player\", \"contains\": \"Deleted\" } }" ) );
    CHECK ( Eval ( "{ \"record\": { \"server\": \"DNS\", \"name\": \"host.example\", \"field\": \"Address\", \"equals\": \"1.2.3.4\" } }" ) );
    CHECK ( !Eval ( "{ \"record\": { \"server\": \"DNS\", \"name\": \"host.example\", \"field\": \"Address\", \"equals\": \"5.6.7.8\" } }" ) );
    CHECK ( Eval ( "{ \"record\": { \"server\": \"DNS\", \"name\": \"host.example\", \"field\": \"Address\", \"contains\": \"2.3\" } }" ) );
    CHECK ( !Eval ( "{ \"record\": { \"server\": \"DNS\", \"name\": \"nohost\", \"field\": \"Address\" } }" ) );

    // people
    CHECK ( Eval ( "{ \"person\": { \"name\": \"Bob\", \"status\": \"jailed\" } }" ) && Eval ( "{ \"person\": { \"name\": \"Eve\", \"status\": \"dead\" } }" ) );
    CHECK ( Eval ( "{ \"person\": \"Al\" }" ) && !Eval ( "{ \"person\": { \"name\": \"Nobody\", \"status\": \"alive\" } }" ) );
    CHECK ( Eval ( "{ \"person\": { \"role\": \"mole\", \"status\": \"jailed\" } }", &ctx ) );

    // money, rating
    CHECK ( Eval ( "{ \"money\": { \"min\": 3000 } }" ) && !Eval ( "{ \"money\": { \"min\": 3001 } }" ) && !Eval ( "{ \"money\": { \"max\": 100 } }" ) );
    CHECK ( Eval ( "{ \"rating\": { \"uplink_min\": 2 } }" ) && !Eval ( "{ \"rating\": { \"uplink_min\": \"Experienced\" } }" ) );
    w.uplink = 6;
    CHECK ( Eval ( "{ \"rating\": { \"uplink_min\": \"Experienced\", \"neuromancer_min\": 5, \"neuromancer_max\": 5 } }" ) );
    CHECK ( !Eval ( "{ \"rating\": { \"neuromancer_max\": 4 } }" ) && !Eval ( "{ \"rating\": { \"uplink_min\": \"Bogus\" } }" ) );

    // gateway
    CHECK ( Eval ( "{ \"software\": \"Log_Deleter\" }" ) && Eval ( "{ \"software\": { \"name\": \"Log_Deleter\", \"version_min\": 3 } }" ) );
    CHECK ( !Eval ( "{ \"software\": { \"name\": \"Log_Deleter\", \"version_min\": 4 } }" ) && !Eval ( "{ \"software\": \"Nope\" }" ) );
    CHECK ( Eval ( "{ \"hardware\": \"Gateway Firewall\" }" ) && Eval ( "{ \"hardware\": { \"type\": \"cpu\", \"value_min\": 100 } }" ) );
    CHECK ( !Eval ( "{ \"hardware\": { \"type\": \"cpu\", \"value_min\": 200 } }" ) );
    CHECK ( Eval ( "{ \"running\": \"Trace_Tracker\" }" ) && !Eval ( "{ \"running\": \"Other\" }" ) );
    CHECK ( Eval ( "{ \"screen_open\": \"map\" }" ) && !Eval ( "{ \"screen_open\": \"email\" }" ) );
    CHECK ( Eval ( "{ \"remote_screen\": \"menu\" }" ) && Eval ( "{ \"remote_screen\": { \"server\": \"Server\", \"index\": 3 } }" ) );
    CHECK ( !Eval ( "{ \"remote_screen\": { \"server\": \"Server\", \"index\": 4 } }" ) );
    CHECK ( Eval ( "{ \"mail_received\": { \"from\": \"wren@lattice.net\", \"subject_contains\": \"Dial\" } }" ) );

    // missions
    CHECK ( !Eval ( "{ \"mission\": \"s1\" }", &ctx ) );
    w.missionState = RI_COND_MISSION_DONE;
    CHECK ( Eval ( "{ \"mission\": \"s1\" }", &ctx ) && Eval ( "{ \"mission\": { \"id\": \"sink.s1\", \"state\": \"done\" } }" ) );
    w.missionState = RI_COND_MISSION_ACCEPTED;
    CHECK ( Eval ( "{ \"mission\": { \"id\": \"s1\", \"state\": \"accepted\" } }", &ctx ) && !Eval ( "{ \"mission\": { \"id\": \"s1\", \"state\": \"failed\" } }", &ctx ) );

    // dates
    CHECK ( RiCondDurationMinutes ( "+3d" ) == 3 * 24 * 60 && RiCondDurationMinutes ( "+12h" ) == 720 && RiCondDurationMinutes ( "90m" ) == 90 );
    CHECK ( RiCondDurationMinutes ( "45" ) == 45 && RiCondDurationMinutes ( "soon" ) == -1 && RiCondDurationMinutes ( "+3w" ) == -1 );
    CHECK ( !Eval ( "{ \"date_after\": \"+2h\" }", &ctx ) );            // 900 + 120 > 1000
    w.now = 1021;
    CHECK ( Eval ( "{ \"date_after\": \"+2h\" }", &ctx ) && !Eval ( "{ \"date_after\": \"+2h\" }" ) );   // no beat: false
    w.now = RiCondMinutes ( 2010, 3, 25, 0, 1 );
    CHECK ( Eval ( "{ \"date_after\": \"2010-3-25\" }" ) && !Eval ( "{ \"date_after\": \"2010-3-26\" }" ) );
    CHECK ( Eval ( "{ \"date_after\": { \"year\": 2010, \"month\": 3, \"day\": 24 } }" ) );
    CHECK ( RiCondMinutes ( 2010, 2, 1, 0, 0 ) - RiCondMinutes ( 2010, 1, 30, 0, 0 ) == 24 * 60 );   // 30-day months

    // loyalty, heat, difficulty
    CHECK ( Eval ( "{ \"loyalty\": \"none\" }" ) && !Eval ( "{ \"loyalty\": \"arc\" }" ) );
    w.loyalty = RI_COND_LOYALTY_LATTICE;
    CHECK ( Eval ( "{ \"loyalty\": \"lattice\" }" ) && !Eval ( "{ \"loyalty\": \"none\" }" ) );
    CHECK ( Eval ( "{ \"heat\": { \"faction\": \"feds\", \"min\": 40 } }" ) && !Eval ( "{ \"heat\": { \"faction\": \"feds\", \"min\": 41 } }" ) );
    CHECK ( Eval ( "{ \"difficulty\": { \"min\": \"story\", \"max\": \"agent\" } }" ) && !Eval ( "{ \"difficulty\": { \"min\": \"veteran\" } }" ) );

    // several keys in one object mean all
    CHECK ( Eval ( "{ \"flag\": \"a.b\", \"loyalty\": \"lattice\" }" ) && !Eval ( "{ \"flag\": \"a.b\", \"loyalty\": \"arc\" }" ) );

    // registered predicate
    CHECK ( Eval ( "{ \"test_seven\": 7 }" ) && !Eval ( "{ \"test_seven\": 8 }" ) );

    // unknown keys: the whole condition is false, one warning per file and message
    int before = RiCondWarningCount ();
    CHECK ( !Eval ( "{ \"any\": [ true, { \"no_such_key\": 1 } ] }" ) );
    CHECK ( !Eval ( "{ \"not\": { \"no_such_key\": 1 } }" ) );
    CHECK ( RiCondWarningCount () == before + 1 );
    CHECK ( !Eval ( "[ 1, 2 ]" ) && !Eval ( "{ \"all\": true }" ) && !Eval ( "\"text\"" ) );
    CHECK ( RiCondWarningCount () > before + 1 );
    {
        RiJson j; std::string e;
        RiJsonParse ( "{ \"no_such_key\": 1 }", j, e );
        RiCond *c = RiCondParse ( j, "other file" );
        CHECK ( RiCondIsConstFalse ( c ) );
        RiCondFree ( c );
        CHECK ( !RiCondCheck ( j ) );
    }
    CHECK ( !RiCondRegister ( "flag", MyPred ) && !RiCondRegister ( "all", MyPred ) );      // duplicate, reserved

    // neutral world: nothing is true, nothing crashes
    RiCondSetWorld ( 0 );
    CHECK ( !Eval ( "{ \"connected_to\": \"Meridian\" }" ) && !Eval ( "{ \"flag\": \"a.b\" }" ) && Eval ( "{ \"loyalty\": \"none\" }" ) );

    if ( failures == 0 ) printf ( "ri_cond_tests: all passed\n" );
    return failures == 0 ? 0 : 1;
}
