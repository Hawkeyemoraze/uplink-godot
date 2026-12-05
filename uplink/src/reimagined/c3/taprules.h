// ReImagined (C3): rules and state for the Route Tap (MITM interception).
// No engine dependencies, unit tested.
//
//   A Route Tap is installed on a bounce server in the player's current route. Every
//   day each tap may capture traffic passing through, delivered as an email:
//     V1  intercepted emails
//     V2  + login credentials of other systems
//     V3  + file transfers and rival agent traffic
//   Installing leaves a suspicious log on the tapped server. Every day a tap may be
//   discovered and removed; if the install log is still there the owner traces it to you
//   and fines you. Better versions install more taps and are harder to find.

#ifndef _included_taprules_h
#define _included_taprules_h

#include <stdio.h>
#include <string>
#include <vector>

#define RI_TAP_INSTALL_TEXT "Packet mirror enabled"      // text of the log the install leaves (matched, not translated)

#define RI_TAPKIND_EMAIL    0
#define RI_TAPKIND_LOGIN    1
#define RI_TAPKIND_FILE     2       // file transfer
#define RI_TAPKIND_RIVAL    3       // rival agent traffic

#define RI_TAPINSTALL_OK        0
#define RI_TAPINSTALL_NOTROUTE  1   // not a bounce server of the current route
#define RI_TAPINSTALL_LIMIT     2   // too many taps for this version
#define RI_TAPINSTALL_EXISTS    3   // already tapped

int  RiTapTier             ( float version );                         // 1..3
int  RiTapMaxTaps          ( float version );                         // = tier
int  RiTapCaptureChance    ( float version );                         // % per day: 40, 50, 60
int  RiTapDiscoveryChance  ( float version, int ageindays );          // % per day, 3..12, grows slowly with age
int  RiTapPickKind         ( float version, int roll );               // roll = any non-negative number
int  RiTapRouteCheck       ( int index, int routesize );              // RI_TAPINSTALL_OK or _NOTROUTE (bounce nodes only: 1..size-2)
int  RiTapFine             ( float version );                         // credits if traced: tier * 1000

struct RiTap
{
    std::string ip;
    int         version;        // tier of the tool that installed it (1..3)
    int         age;            // days since install
};

int  RiTapCount   ();
const RiTap *RiTapAt ( int index );
int  RiTapInstall ( const char *ip, float version, int routeindex, int routesize );   // RI_TAPINSTALL_*
void RiTapRemove  ( int index );
void RiTapAgeAll  ();                                                // +1 day for every tap
void RiTapClear   ();

// Scripted captures (B3): the next capture on this tap carries this mail instead of a random
// one. Several can wait on the same tap; they are used in the order added.
bool RiTapAddCapture  ( const char *ip, const char *subject, const char *body );   // false: refused (empty or too long, queue full)
bool RiTapTakeScripted ( const char *ip, std::string *subject, std::string *body );  // pops the oldest for ip
int  RiTapScriptedCount ();

bool RiTapSweepScheduled ();
void RiTapSetSweepScheduled ( bool scheduled );

// save extension payload
void RiTapSave ( FILE *f );
bool RiTapLoad ( FILE *f, int version = 2 );    // chunk version 1 has no scripted captures

#endif
