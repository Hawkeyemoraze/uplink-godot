/*

  ReImagined: Script Daemon, the part other features may call (C3-AI).

  World events, stock crashes, gateway attacks and story beats can make the
  daemon remark on them:

      #include "reimagined/daemon/daemon_api.h"
      RiDaemonSay ( "b4.blackout", UT ( "reimagined.b4.daemon_blackout", "half the grid just went dark." ) );

  The line appears in the daemon's chat log, in its voice (write it lower
  case, short and dry). It is dropped when the daemon is not installed, when
  the player has told it to be quiet, or when it spoke less than 20 seconds
  ago, so call it freely. urgent=true skips the last two checks: keep that
  for things the player must not miss (an attack on the gateway).

  topic is a stable id for the kind of event ("<slot>.<event>"); the same
  topic is not repeated within two minutes.

  */

#ifndef _included_reimagined_daemon_api_h
#define _included_reimagined_daemon_api_h

// Returns true if the line was said.
bool RiDaemonSay ( const char *topic, const char *text, bool urgent = false );

// Installed tier: 0 none, 1 basic, 2 automation, 3 loadouts.
int  RiDaemonTier ();

// Opens the chat panel (does nothing when the daemon is not installed).
void RiDaemonOpenPanel ();

#endif
