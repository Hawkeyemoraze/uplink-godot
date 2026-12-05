// ReImagined: B2 Security v2 ids (slot B2).
//   OIDs            2400..2499
//   remote screens   380..399
#ifndef _included_reimagined_securityv2_ids_h
#define _included_reimagined_securityv2_ids_h

#include "reimagined/core/ids.h"

// The ComputerScreen subclass that hosts every Security v2 puzzle (saved inside computers).
#define OID_RI_SECURITYPUZZLESCREEN     ( RI_OID_FIRST(RI_SLOT_B2) + 0 )

// ScreenID() of the remote interface screen for it (not a GenericScreen type).
#define SCREEN_RI_SECURITYPUZZLE        ( RI_REMOTESCREEN_FIRST(RI_SLOT_B2) + 0 )

#endif
