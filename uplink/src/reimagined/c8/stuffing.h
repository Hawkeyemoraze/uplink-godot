// ReImagined (C8): user databases on company file servers and the Cred_Stuffer.
// See docs/reimagined/design/C8_UNDERGROUND.md section 3.

#ifndef _included_reimagined_stuffing_h
#define _included_reimagined_stuffing_h

#include <string>

#include "reimagined/c8/c8rules.h"

class Computer;

void RiC8OnNewGame ();                          // game.cpp: placement is for new profiles only
void RiC8OnPlayerConnect ( Computer *comp );    // connection.cpp: place user DBs on first visit

// Places what the rules say on this computer (idempotent). force: ignore the new-profile rule.
int  RiC8PlaceOn ( Computer *comp, bool force );

// What the player could throw at this computer right now.
RiStuffPool RiC8StuffPool ( Computer *comp );
int         RiC8MaxSecurityLevel ( Computer *comp );
unsigned    RiC8Salt ();

// Lockout after a failed run.
bool RiC8StuffLockedOut ( const char *ip );
void RiC8StuffLockOut ( const char *ip );

// One attempt as the program makes it: true = in. Leaves the log and lockout on failure.
bool RiC8StuffAttempt ( Computer *comp, int version );

#endif
