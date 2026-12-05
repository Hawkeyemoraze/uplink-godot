// ReImagined: Script Daemon game glue shared between daemon_game.cpp and the panel (C3-AI).

#ifndef _included_reimagined_daemon_game_h
#define _included_reimagined_daemon_game_h

#include <string>

// Hands a typed line to the daemon (counts it in the lifetime stats).
void RiDaemonSubmit ( const std::string &line );

// The panel reports whether it is on screen, so unread lines are only counted while it is closed.
void RiDaemonPanelShown ( bool shown );

#endif
