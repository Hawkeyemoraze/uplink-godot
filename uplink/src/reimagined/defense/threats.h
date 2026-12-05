/*

  ReImagined (C1): defensive gameplay, the saved state.

  One active threat at most, the rivals met so far, the Gateway Monitor log,
  the damage list, the nightly backup and a few clocks. No engine
  dependencies; the save block "C1.defense" is this struct (threats.cpp),
  unit tested for the round trip. Times are game minutes (RiDefenseNow).

  */

#ifndef _included_threats_h
#define _included_threats_h

#include <stdio.h>
#include <string>
#include <vector>

#include "reimagined/defense/defenserules.h"

#define RI_STAGE_NONE       0
#define RI_STAGE_RECON      1       // warning signs are arriving
#define RI_STAGE_STRIKE     2       // the strike is running

// Gateway Monitor log entry types (saved; the text is built when shown).
#define RI_DEFLOG_PROBE             1       // arg = source address
#define RI_DEFLOG_INFORMANT         2       // arg = "" (a mail arrived)
#define RI_DEFLOG_INBOUND           3       // arg = ""
#define RI_DEFLOG_INTRUSION_START   4       // arg = attacker label
#define RI_DEFLOG_INTRUSION_BLOCKED 5
#define RI_DEFLOG_INTRUSION_LANDED  6
#define RI_DEFLOG_FILE_LOST         7       // arg = file title
#define RI_DEFLOG_CORRUPTED         8       // arg = software title
#define RI_DEFLOG_FLOOD_START       9
#define RI_DEFLOG_FLOOD_END         10
#define RI_DEFLOG_BACKTRACE_START   11
#define RI_DEFLOG_BACKTRACE_HOP     12      // arg = node address
#define RI_DEFLOG_BACKTRACE_STOPPED 13      // arg = node address
#define RI_DEFLOG_BACKTRACE_LANDED  14
#define RI_DEFLOG_FRAME_PLANTED     15
#define RI_DEFLOG_FRAME_CLEARED     16
#define RI_DEFLOG_FRAME_STUCK       17
#define RI_DEFLOG_BOUNTY_POSTED     18      // arg = company
#define RI_DEFLOG_BOUNTY_TAKEN      19      // arg = agent
#define RI_DEFLOG_BOUNTY_GONE       20
#define RI_DEFLOG_REPAIR_START      21      // arg = title
#define RI_DEFLOG_REPAIR_DONE       22      // arg = title
#define RI_DEFLOG_RESTORED          23      // arg = title
#define RI_DEFLOG_BACKUP            24
#define RI_DEFLOG_TRACED            25      // arg = what Counter_Trace found
#define RI_DEFLOG_FEUD_OVER         26      // arg = rival
#define RI_DEFLOG_RIVAL_JAILED      27      // arg = rival
#define RI_DEFLOG_SCAN_CLEAN        28
#define RI_DEFLOG_SCAN_FOUND        29      // arg = what
#define RI_DEFLOG_HARDWARE          30      // arg = hardware name

#define RI_DEFLOG_PROXIMITY         31      // someone is near the gateway
#define RI_DEFLOG_RAID              32      // federal agents are on their way
#define RI_DEFLOG_RAID_OFF          33      // the raid was called off
#define RI_DEFLOG_BOUNTY_SELF       34      // the player took the bounty on themselves

#define RI_DEFLOG_MAX       60

#define RI_DAMAGE_CORRUPTED 0       // software that will not run until repaired
#define RI_DAMAGE_LOST      1       // a file taken or deleted from the gateway

struct RiDefFile
{
    std::string title;
    int   type, size, encrypted, compressed, softwareType;
    float version;
    RiDefFile () : type ( 0 ), size ( 1 ), encrypted ( 0 ), compressed ( 0 ), softwareType ( 0 ), version ( 1.0f ) {}
};

struct RiDefDamage
{
    int         type;               // RI_DAMAGE_*
    RiDefFile   file;
    long long   repairDoneAt;       // < 0: no repair running
    RiDefDamage () : type ( RI_DAMAGE_CORRUPTED ), repairDoneAt ( -1 ) {}
};

struct RiDefLog
{
    long long   minute;
    int         type;
    std::string arg;
};

struct RiThreat
{
    bool        active;
    std::string attacker;           // heat key: "agent:<name>", "corp:<name>", "feds"
    std::string alias;              // who the player sees
    int         strike;             // RI_STRIKE_*
    int         stage;              // RI_STAGE_*
    int         signs;              // RI_SIGN_* shown so far
    long long   reconStart;
    int         warningMinutes;
    long long   strikeAt;           // earliest strike time
    long long   strikeStart;
    double      progress;           // 0 .. 1 (intrusion), hop index (backtrace)
    int         lossesApplied;
    int         traceLevel;         // what Counter_Trace has found: 0 .. 3
    double      traceProgress;      // 0 .. 1 towards the next level
    std::string probeAddress;       // the fake source the probes come from

    RiThreat () { Clear (); }
    void Clear ();
};

struct RiRival
{
    std::string key;                // heat key
    std::string alias;
    std::string ip;                 // their gateway, "" until known
    int         encounters;
    bool        jailed;
    bool        feudOver;           // their tools were wiped
    RiRival () : encounters ( 0 ), jailed ( false ), feudOver ( false ) {}
};

struct RiDefState
{
    RiThreat                    threat;
    std::vector<RiRival>        rivals;
    std::vector<RiDefLog>       log;            // oldest first
    std::vector<RiDefDamage>    damage;
    std::vector<RiDefFile>      backup;         // the gateway's files at the last nightly backup
    long long                   backupMinute;   // < 0: never
    long long                   agentStart;     // < 0: not seen yet
    long long                   lastThreatEnd;  // < 0: never
    long long                   lastNow;        // clock at the previous update (time-jump detection)
    long long                   floodUntil;     // < 0: none
    long long                   inboundUntil;   // HUD shows an inbound trace until then
    bool                        gatewayKnown;   // a backtrace landed: the next threat skips recon
    long long                   framePlantedAt; // < 0: no planted record
    std::string                 frameBy;        // heat key
    long long                   bountyUntil;    // < 0: none
    std::string                 bountyBy;       // heat key
    bool                        plantedFile;    // an intruder left an evidence file behind
    bool                        bountyHunted;   // v2: an agent took the bounty off the BBS and has not struck yet
    int                         threatsSeen;

    RiDefState () { Reset (); }
    void Reset ();

    void     AddLog ( long long minute, int type, const char *arg = NULL );
    RiRival *FindRival ( const char *key );
    RiRival *FindRivalByIp ( const char *ip );
    RiRival *TouchRival ( const char *key, const char *alias );     // creates it if missing
    int      FindDamage ( int type, const char *title, float version = -1.0f ) const;   // index or -1

    void Save ( FILE *file ) const;
    bool Load ( FILE *file, int version );
};

#define RI_DEFSTATE_VERSION     2

RiDefState &RiDefStateGet ();

#endif
