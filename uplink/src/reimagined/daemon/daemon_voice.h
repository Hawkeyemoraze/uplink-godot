/*

  ReImagined: Script Daemon voice (C3-AI). The HOLMES-flavoured half: pools of
  remarks per event, picked round-robin by the core so it does not repeat itself.
  Pure data, no game dependencies. {1} is the event's argument (server name,
  headline, ...), {0} is never used.

  */

#ifndef _included_reimagined_daemon_voice_h
#define _included_reimagined_daemon_voice_h

enum DaemonVoiceEvent
{
    DVE_FIRST_RUN = 0,      // first time the daemon is ever seen by this agent
    DVE_BOOT,               // game loaded with the daemon installed
    DVE_UPGRADE,            // a higher tier was installed
    DVE_CONNECT,            // {1} server name
    DVE_CONNECT_BANK,
    DVE_CONNECT_GOV,
    DVE_CONNECT_UPLINK,
    DVE_CONNECT_LAN,
    DVE_TRACE_UNWATCHED,    // a trace began and the monitor is off
    DVE_MISSION_ACCEPTED,
    DVE_MISSION_DONE,
    DVE_PROMOTION,          // {1} new rating
    DVE_NEWS,               // {1} headline
    DVE_EMAIL,              // {1} sender
    DVE_MONEY_UP,
    DVE_MONEY_DOWN,
    DVE_PLOT,               // the story moved on
    DVE_IDLE,
    DVE_COUNT
};

struct DaemonVoiceLine
{
    const char *key;        // localization key
    const char *english;
};

int                    DaemonVoiceCount ( int event );
const DaemonVoiceLine *DaemonVoiceGet   ( int event, int index );

#endif
