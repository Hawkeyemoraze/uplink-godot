// ReImagined (B8): DNS Lookup tool. Resolves a host name through the DNS root
// servers (Global Name Registry) and adds the system to the player's links.
// Rules: reimagined/taskmanager/dnsrules.h. Based on IPLookup (same window).

#ifndef _included_dnslookup_h
#define _included_dnslookup_h

#include <string>

#include <string>

#include "interface/taskmanager/iplookup.h"

// What a DNS Lookup of this version answers for the query: the address, or "" (the bot's tool
// commands use it to report the answer).
std::string RiDnsResolve ( const char *query, float version );

// What a DNS Lookup of this version answers for the query: the address, or "" (also used by the
// bot's tool commands to report the answer).
std::string RiDnsResolve ( const char *query, float version );

class DNSLookup : public IPLookup
{
public:
    DNSLookup ();

    void Tick ( int n );
    void CreateInterface ();
};

#endif
