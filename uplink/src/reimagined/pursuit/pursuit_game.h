// ReImagined: real-time trace pursuit, the part that touches the game. See docs/reimagined/PURSUIT.md.
// All state is per live connection and not saved: a loaded game starts a fresh pursuit.

#ifndef _included_reimagined_pursuit_game_h
#define _included_reimagined_pursuit_game_h

#include <string>
#include <vector>

class Connection;

// Multiplier on TimeToTrace for the hop routerIP (tracerIP = the target doing the tracing).
float RiPursuitHopFactor ( const char *tracerIP, const char *routerIP );
// The trace just advanced onto 'hopIp': maybe compromise it, maybe the target responds.
void  RiPursuitOnHop ( Connection *connection, const char *hopIp );
void  RiPursuitOnConnect ();
void  RiPursuitUpdate ();                       // every Player::Update: runs the lockout countdown

bool  RiPursuitPenaltyPending ();               // a loaded save was over halfway through a trace
std::string RiPursuitSavedInfo ();
void  RiPursuitExpireLockout ();                // smoke tests: run the countdown out
bool  RiPursuitIsCompromised ( const char *ip );
void  RiPursuitCompromise ( const char *ip );
int   RiPursuitLastResponse ();                 // RI_PURSUIT_RESP_*
bool  RiPursuitForceResponse ( int response, std::string &err );
void  RiPursuit_RegisterBot ();                 // called from RiBot_Start
std::string RiPursuitReport ();                 // text used by the bot "trace" command

// What RiPursuitReport and the command trace.state show. false: no agent (info keeps the saved fields).
struct RiPursuitHop { std::string ip; bool compromised, traced; RiPursuitHop () : compromised ( false ), traced ( false ) {} };
struct RiPursuitInfo
{
    bool connected, trace, penaltyPending;
    int hops, progress, fedsTier, cpu, remainingSeconds;       // remainingSeconds -1: no countdown
    double factor;
    std::string response;
    long long lockoutIn;
    int savedProgress, savedHops;
    std::vector<RiPursuitHop> route;                            // gateway first, target last
    RiPursuitInfo () : connected ( false ), trace ( false ), penaltyPending ( false ), hops ( 0 ), progress ( 0 ), fedsTier ( 0 ), cpu ( 0 ),
                       remainingSeconds ( -1 ), factor ( 1.0 ), lockoutIn ( 0 ), savedProgress ( 0 ), savedHops ( 0 ) {}
};
bool RiPursuitGetInfo ( RiPursuitInfo &info );

#endif
