// ReImagined (C1): ids in the C1 slot (reimagined/core/ids.h).
#ifndef _included_defense_ids_h
#define _included_defense_ids_h

#include "reimagined/core/ids.h"

#define SCREEN_RI_C1_MONITOR    ( RI_LOCALSCREEN_FIRST ( RI_SLOT_C1 ) + 0 )     // Gateway Monitor (local screen)
#define RI_NOTIFY_C1_DAILY      ( RI_NOTIFYTYPE_FIRST ( RI_SLOT_C1 ) + 0 )      // once a game day: heat decay, backup, threat roll

#define RI_HW_TYPE_DEFENSE      8       // hardware table type "defense" (data/hardware/c1defense.json)

#endif
