// ReImagined (B8): rules for the DNS Lookup tool. Pure functions, unit tested.
//
//   DNS Lookup V1   asks DNS Root Server A (public systems only).
//   DNS Lookup V2   asks Root A and then Root B (the master zone), so it also
//                   resolves unlisted systems such as LANs.
//
// A query is a host name ("www.acme-systems.net") or a system name; case,
// spaces, "http://" and a trailing "/" or "." are ignored.

#ifndef _included_reimagined_dnsrules_h
#define _included_reimagined_dnsrules_h

#define RI_DNS_ROOT_A   "DNS Root Server A"
#define RI_DNS_ROOT_B   "DNS Root Server B"

// Lower-cased, trimmed query; "" when there is nothing left. buffer is always terminated.
void RiDnsNormalise ( const char *query, char *buffer, int buffersize );

// How many root servers a tool of this version asks: 1 below V2, 2 from V2.
int  RiDnsRootCount ( float version );

// True if the (already normalised) query names this record's host name or system name.
bool RiDnsMatches ( const char *normalisedquery, const char *hostname, const char *systemname );

#endif
