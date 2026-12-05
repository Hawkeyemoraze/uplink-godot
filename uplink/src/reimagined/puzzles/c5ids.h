// ReImagined: C5 one-off puzzle hack ids (slot C5).
//   OIDs            3400..3499
//   remote screens   580..599
#ifndef _included_reimagined_c5ids_h
#define _included_reimagined_c5ids_h

#include "reimagined/core/ids.h"

// The ComputerScreen subclass that hosts every C5 puzzle (saved inside computers).
#define OID_RI_C5_PUZZLESCREEN      ( RI_OID_FIRST(RI_SLOT_C5) + 0 )

// ScreenID() of its remote interface screen.
#define SCREEN_RI_C5_PUZZLE         ( RI_REMOTESCREEN_FIRST(RI_SLOT_C5) + 0 )

#endif
