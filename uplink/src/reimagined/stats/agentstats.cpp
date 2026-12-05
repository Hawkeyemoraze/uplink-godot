// ReImagined (F-COND): see agentstats.h

#include <map>
#include <string>

#include "reimagined/core/saveext.h"
#include "reimagined/core/saveio.h"
#include "reimagined/stats/agentstats.h"

static std::map<std::string, long long> g_stats;

void RiAgentStatAdd ( const char *key, long long amount )
{
    if ( key && *key ) g_stats [key] += amount;
}

long long RiAgentStatGet ( const char *key )
{
    std::map<std::string, long long>::iterator it = g_stats.find ( key ? key : "" );
    return it == g_stats.end () ? 0 : it->second;
}

static void Stats_Reset () { g_stats.clear (); }

static void Stats_Save ( FILE *f )
{
    RiWriteInt ( f, (int32_t) g_stats.size () );
    for ( std::map<std::string, long long>::const_iterator it = g_stats.begin (); it != g_stats.end (); ++it ) { RiWriteStr ( f, it->first ); RiWriteI64 ( f, it->second ); }
}

static bool Stats_Load ( FILE *f, int )
{
    int32_t n = 0;
    if ( !RiReadCount ( f, n ) ) return false;
    for ( int32_t i = 0; i < n; ++i ) {
        std::string k; int64_t v = 0;
        if ( !RiReadStr ( f, k, 256 ) || !RiReadI64 ( f, v ) ) return false;
        g_stats [k] = v;
    }
    return true;
}

static bool Stats_ShouldSave () { return !g_stats.empty (); }

static RiSaveExtRegistrar g_agentStatsExt ( "CORE.agentstats", 1, Stats_Save, Stats_Load, Stats_Reset, Stats_ShouldSave );
