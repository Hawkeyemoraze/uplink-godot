// ReImagined (C3): Route Tap tool. Installs a packet mirror on a bounce server of
// the current route. Rules: reimagined/c3/taprules.h. Same window as IPLookup.

#ifndef _included_routetap_h
#define _included_routetap_h

#include "interface/taskmanager/iplookup.h"

class RouteTap : public IPLookup
{
public:
    RouteTap ();

    void Tick ( int n );
    void CreateInterface ();
};

#endif
