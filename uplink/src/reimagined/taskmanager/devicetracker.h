// ReImagined (C3): Device Tracker tool. Locates a person's phone from the Meridian
// Telecom Call Records while connected to it. Rules: devicerules.h. Same window as IPLookup.

#ifndef _included_devicetracker_h
#define _included_devicetracker_h

#include "interface/taskmanager/iplookup.h"

class DeviceTracker : public IPLookup
{
public:
    DeviceTracker ();

    void Tick ( int n );
    void CreateInterface ();
};

#endif
