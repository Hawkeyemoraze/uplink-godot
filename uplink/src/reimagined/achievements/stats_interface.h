// ReImagined (A10): Statistics and Achievements screen. A local screen in the
// right-hand panel (toolbar button "Stats"): page 1 the lifetime counters,
// page 2 the achievements with locked/unlocked state.

#ifndef _included_ri_stats_interface_h
#define _included_ri_stats_interface_h

#include "interface/localinterface/localinterfacescreen.h"

class RiStatsInterface : public LocalInterfaceScreen
{
public:
    RiStatsInterface ();
    ~RiStatsInterface ();

    void Create ();
    void Remove ();
    void Update ();
    bool IsVisible ();
    int  ScreenID ();
};

#endif
