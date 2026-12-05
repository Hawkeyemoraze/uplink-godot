// ReImagined (C3): rules and state for Social Engineering. No engine dependencies, unit tested.
//
//   The player targets a company's staff with a composed message (email) or a call (phone),
//   built from a pretext template. Every company has a stable "profile": how helpful,
//   curious, deferential and trusting its staff are (20..80, from the company name).
//   Each pretext appeals to one trait:
//       0 IT helpdesk      helpful        3 Courier delivery    trusting
//       1 HR survey        curious        2 Executive request   deferential
//   Chance of success = 10 + trait/2 (+10 on the phone) + 5 per tool tier - 10 per point
//   of suspicion, clamped to 5..90 %. A win yields a login of the company; better tools
//   get better accounts. A failure raises the company's suspicion:
//       1  nothing   2  the company changes its passwords and warns   3+  alert: no more attempts
//   Suspicion fades by 1 point every 2 days.

#ifndef _included_serules_h
#define _included_serules_h

#include <stdio.h>

#define RI_SE_PRETEXTS      4
#define RI_SE_EMAIL         0
#define RI_SE_PHONE         1

#define RI_SE_ACTION_NONE           0
#define RI_SE_ACTION_PASSWORDCHANGE 1
#define RI_SE_ACTION_ALERT          2

#define RI_SE_LOCKOUT_AT    3

struct RiSeProfile { int trait [RI_SE_PRETEXTS]; };    // index = pretext

int  RiSeTier          ( float version );                              // 1..3
void RiSeCompanyProfile ( const char *company, RiSeProfile *out );     // stable, case-insensitive
int  RiSeChance        ( float version, int channel, int pretext, const RiSeProfile &profile, int suspicion );
int  RiSeMinSecurity   ( float version );                              // lowest account privilege number allowed: 3, 2, 1
int  RiSeActionForSuspicion ( int suspicion );                         // what happens when suspicion reaches this value
int  RiSeDay           ( int day, int month, int year );               // absolute game day number

// decayScale: the c3_suspicion_decay difficulty knob (2.0 = fades twice as fast)
int  RiSeSuspicion     ( const char *company, int today, float decayScale = 1.0f );   // after decay
int  RiSeAddSuspicion  ( const char *company, int today, float decayScale = 1.0f );   // returns the new value
void RiSeClear         ();

void RiSeSave ( FILE *f );
bool RiSeLoad ( FILE *f );
bool RiSeHasState ();

#endif
