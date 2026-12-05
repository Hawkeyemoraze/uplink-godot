/*

  ReImagined: scheduling registered notification types (game side of
  notifyregistry.h; implemented in world/scheduler/notificationevent.cpp).

  */

#ifndef _included_reimagined_notifyschedule_h
#define _included_reimagined_notifyschedule_h

// Schedules a one-shot (or the next run of a recurring) notification
// 'minutesFromNow' game minutes after the current world date.
void RiScheduleNotification ( int type, int minutesFromNow );

// Number of pending events of this type in the scheduler.
int  RiCountPendingNotifications ( int type );

// Creates the missing pending event of every recurring registered type.
void RiEnsureRecurringNotifications ();

#endif
