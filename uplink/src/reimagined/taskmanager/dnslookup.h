// ReImagined (B8): DNS Lookup tool. Resolves a host name through the DNS root
// servers (Global Name Registry) and adds the system to the player's links.
// Rules: reimagined/taskmanager/dnsrules.h. Based on IPLookup (same window).

#ifndef _included_dnslookup_h
#define _included_dnslookup_h

#include "interface/taskmanager/iplookup.h"

class DNSLookup : public IPLookup
{
public:
    DNSLookup ();

    void Tick ( int n );
    void CreateInterface ();
};

#endif
