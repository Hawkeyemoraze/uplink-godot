// ReImagined (F-COND): per-agent counters. Like the lifetime counters of lifestats.h,
// but they belong to one agent and live in that agent's save (block "CORE.agentstats"),
// for conditions where a lifetime total is wrong ("this agent hacked 5 banks").

#ifndef _included_reimagined_agentstats_h
#define _included_reimagined_agentstats_h

void      RiAgentStatAdd ( const char *key, long long amount = 1 );
long long RiAgentStatGet ( const char *key );

#endif
