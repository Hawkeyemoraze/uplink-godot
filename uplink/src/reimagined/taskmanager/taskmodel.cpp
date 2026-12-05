// ReImagined (A7): Task Manager v2 rules, see taskmodel.h

#include <string.h>

#include "reimagined/taskmanager/taskmodel.h"

static const char *ONE_SHOT [] = {
    "Trace_Tracker", "IP_Lookup", "DNS_Lookup", "Device_Tracker", "Route_Tap", "Social_Engineer", "Ransomware", "Botnet_Controller", "Update_Implant", "IP_Probe", "Tutorial", "Revelation", "Revelation_Tracker",
    "Uplink_Agent_List", "Faith", "Voice_Analyser", "Gateway_Nuke", "Motion_Sensor",
    "LAN_Scan", "Proxy_Disable", "Firewall_Disable", "Defrag", NULL
};

static const char *PAIRS [] = {
    "Password_Breaker", "Dictionary_Hacker", "Decrypter", "Decypher",
    "Proxy_Bypass", "Firewall_Bypass", "Encryption_Bypass", "Monitor_Bypass",
    "LAN_Probe", "LAN_Spoof", "LAN_Force", NULL
};

// Started by the plot or the tutorial, not by the player: never refused.
static const char *SYSTEM_TASKS [] = { "Tutorial", "Revelation", NULL };

static bool InList ( const char **list, const char *name )
{
    for ( int i = 0; list [i]; ++i )
        if ( strcmp ( list [i], name ) == 0 ) return true;
    return false;
}

RiTaskTier RiTaskTierInfo ( int tier )
{
    if ( tier < 0 ) tier = 0;
    if ( tier > RI_TASKMGR_MAXTIER ) tier = RI_TASKMGR_MAXTIER;

    static const int maxtasks [RI_TASKMGR_MAXTIER + 1] = { 8, 10, 13, 16 };

    RiTaskTier t;
    t.maxtasks      = maxtasks [tier];
    t.extracopies   = tier;
    t.limitcontrols = ( tier >= 1 );
    return t;
}

int RiTaskMaxCopies ( const char *toolname, int tier )
{
    RiTaskTier t = RiTaskTierInfo ( tier );
    if ( !toolname ) return 3 + t.extracopies;
    if ( InList ( ONE_SHOT, toolname ) ) return 1;
    if ( InList ( PAIRS, toolname ) )    return 2 + t.extracopies;
    return 3 + t.extracopies;
}

int RiTaskCanStart ( const char *toolname, int tier, int numtasks, int numcopies )
{
    if ( toolname && InList ( SYSTEM_TASKS, toolname ) ) return 0;
    if ( numtasks >= RiTaskTierInfo ( tier ).maxtasks ) return 1;
    if ( numcopies >= RiTaskMaxCopies ( toolname, tier ) ) return 2;
    return 0;
}
