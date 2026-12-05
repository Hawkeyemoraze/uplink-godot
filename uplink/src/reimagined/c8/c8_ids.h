// ReImagined (C8): ids for credential stuffing, the crypto tumbler and the exchange.
// Slot RI_SLOT_C8 (30). See docs/reimagined/design/C8_UNDERGROUND.md.

#ifndef _included_reimagined_c8_ids_h
#define _included_reimagined_c8_ids_h

#include "reimagined/core/ids.h"

#define RI_NOTIFY_C8_DAILY      ( RI_NOTIFYTYPE_FIRST ( RI_SLOT_C8 ) + 0 )      // once a game day: dirty-money heat, exchange stock
#define RI_NOTIFY_C8_HOURLY     ( RI_NOTIFYTYPE_FIRST ( RI_SLOT_C8 ) + 1 )      // every game hour: tumbler batches settle

#endif
