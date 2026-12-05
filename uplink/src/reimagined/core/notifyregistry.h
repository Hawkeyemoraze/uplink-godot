/*

  ReImagined: notification-type registry (the scheduler follow-up to task F0-3)

  NotificationEvent::Run switches on vanilla types; every other type is
  looked up here. A feature registers its types in its own .cpp:

      static void MarketTick () { ... }
      RI_REGISTER_NOTIFICATION ( RI_NOTIFY_B5_MARKETTICK, "Market tick", MarketTick, 60 );

  recurMinutes
      0     one-shot. Schedule it yourself with RiScheduleNotification
            (reimagined/core/notifyschedule.h) whenever you need it.
      > 0   recurring. The scheduler keeps exactly one pending event of this
            type alive: it is created after a new game or a load if missing
            (so saves made before the feature existed pick it up), and
            re-armed after every run. After a long fast-forward the next run
            is scheduled from "now", so runs are never stacked up; a handler
            that must catch up reads the world date itself.

  A type found in a save but not registered (feature removed, newer build)
  is dropped with a warning instead of aborting the game.

  Types must lie in the feature's reserved range (RI_NOTIFYTYPE_FIRST(slot)).

  */

#ifndef _included_reimagined_notifyregistry_h
#define _included_reimagined_notifyregistry_h

#include "reimagined/core/registrar.h"


typedef void (*RiNotifyRunFn) ();

struct RiNotifyType
{
    int             type;
    const char     *name;               // for the event queue screen and logs
    RiNotifyRunFn   run;
    int             recurMinutes;       // 0 = one-shot
};


bool RiRegisterNotification ( int type, const char *name, RiNotifyRunFn run, int recurMinutes );

const RiNotifyType *RiFindNotification  ( int type );
int                 RiNotificationCount ();
const RiNotifyType *RiGetNotification   ( int index );

// Recurring types are checked (and created if missing) the next time the
// scheduler updates. Requested automatically at start-up; call it from a
// save-extension reset so every new game and load re-checks.
void RiNotifyRequestEnsure ();
bool RiNotifyTakeEnsureRequest ();      // scheduler only: returns and clears the request


struct RiNotifyRegistrar
{
    RiNotifyRegistrar ( int type, const char *name, RiNotifyRunFn run, int recurMinutes )
    {
        RiRegisterNotification ( type, name, run, recurMinutes );
    }
};

#define RI_REGISTER_NOTIFICATION(type, name, run, recurMinutes) \
    static RiNotifyRegistrar RI_UNIQUE_NAME(ri_notify_) ( type, name, run, recurMinutes )


#endif
