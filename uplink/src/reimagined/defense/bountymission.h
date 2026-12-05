// ReImagined (C1): the bounty as a real contract on the Uplink BBS.
//
// A company with a grudge posts "Find the agent who attacked <company>"
// (mission kind "c1_bounty", its own TYPE in the C1 range). NPC agents take
// BBS contracts as they always did; when this one leaves the board, an agent
// is hunting the player. The player can read it, and even accept it, which
// the company does not find funny.

#ifndef _included_bountymission_h
#define _included_bountymission_h

#include "reimagined/missions/missionregistry.h"

#define MISSION_RI_C1_BOUNTY    ( RI_MISSIONTYPE_FIRST ( RI_SLOT_C1 ) + 0 )

#define RI_BOUNTY_GONE      0       // not on the BBS and not with the player: an NPC agent took it
#define RI_BOUNTY_POSTED    1       // on the BBS
#define RI_BOUNTY_PLAYER    2       // the player accepted it

class Mission;

Mission *RiDefenseBountyPost     ( const char *company );       // NULL if the company does not exist
int      RiDefenseBountyState    ( const char *company );       // RI_BOUNTY_*
void     RiDefenseBountyWithdraw ( const char *company );       // off the BBS and out of the player's missions

#endif
