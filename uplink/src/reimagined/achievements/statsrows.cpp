// ReImagined (A10): see statsrows.h

#include <stdio.h>
#include <string.h>

#include "reimagined/achievements/statsrows.h"

struct Known { const char *key, *label; };

static const Known KNOWN [] = {
    { "a10.seconds_played",         "Time played (h:mm)" },
    { "a3.profiles_created",        "Agents created" },
    { "a3.hardcore_profiles_created","Hardcore agents created" },
    { "a3.deaths_normal",           "Agents lost (normal)" },
    { "a3.deaths_hardcore",         "Agents lost (hardcore)" },
    { "a3.saves",                   "Saves" },
    { "a3.slot_saves",              "Slot saves" },
    { "a3.slot_loads",              "Slot loads" },
    { "a4.connections",             "Connections made" },
    { "a4.longest_route",           "Longest route (hops)" },
    { "a4.reconnects",              "Reconnects" },
    { "a4.routes_saved",            "Routes saved" },
    { "a4.routes_connected",        "Saved routes used" },
    { "a4.credentials_remembered",  "Logins remembered" },
    { "a5.lines_added",             "Note lines written" },
    { "a5.checklist_items_done",    "Checklist items done" },
    { "a5.pastes",                  "Pastes into notes" },
    { "a10.best_uplink_score",      "Best Uplink score" },
    { "a10.best_neuromancer_score", "Best Neuromancer score" },
    { "a10.best_balance",           "Best bank balance" },
    { "a10.most_systems_hacked",    "Most systems hacked (one agent)" },
    { "a10.most_people_hurt",       "Most people hurt (one agent)" },
    { "a10.most_high_security_hacks","Most high security hacks (one agent)" },
    { "c7.ransom_locked",           "Systems held for ransom" },
    { "c7.ransom_paid",             "Ransoms paid" },
    { "c7.ransom_credits",          "Ransom credits" },
    { "c7.botnet_recruited",        "Botnet nodes recruited" },
    { "c7.botnet_most_nodes",       "Largest botnet" },
    { "c7.botnet_floods",           "Botnet floods" },
    { "c7.botnet_rent_credits",     "Botnet rent credits" },
    { "c7.implant_shipped",         "Implanted updates shipped" },
    { "c7.implant_sale_credits",    "Access list sales (credits)" },
    { 0, 0 }
};

const char *RiStatsKnownLabel ( const char *key )
{
    for ( int i = 0; KNOWN [i].key; ++i ) if ( key && strcmp ( KNOWN [i].key, key ) == 0 ) return KNOWN [i].label;
    return 0;
}

std::string RiStatsFormatTime ( long long seconds )
{
    if ( seconds < 0 ) seconds = 0;
    char b [48];
    snprintf ( b, sizeof ( b ), "%lld:%02lld", seconds / 3600, ( seconds / 60 ) % 60 );
    return b;
}

static std::string Value ( const char *key, long long v )
{
    if ( strcmp ( key, "a10.seconds_played" ) == 0 ) return RiStatsFormatTime ( v );
    char b [32];
    snprintf ( b, sizeof ( b ), "%lld", v );
    return b;
}

void RiStatsBuildRows ( const std::map<std::string, long long> &stats, bool includezero, std::vector<RiStatRow> &rows )
{
    for ( int i = 0; KNOWN [i].key; ++i ) {
        std::map<std::string, long long>::const_iterator it = stats.find ( KNOWN [i].key );
        long long v = it == stats.end () ? 0 : it->second;
        if ( v == 0 && !includezero ) continue;
        RiStatRow r; r.label = KNOWN [i].label; r.value = Value ( KNOWN [i].key, v );
        rows.push_back ( r );
    }
    for ( std::map<std::string, long long>::const_iterator it = stats.begin (); it != stats.end (); ++it ) {
        if ( it->first.compare ( 0, 4, "ach." ) == 0 || RiStatsKnownLabel ( it->first.c_str () ) ) continue;
        if ( it->second == 0 && !includezero ) continue;
        RiStatRow r; r.label = it->first; r.value = Value ( it->first.c_str (), it->second );
        rows.push_back ( r );
    }
}
