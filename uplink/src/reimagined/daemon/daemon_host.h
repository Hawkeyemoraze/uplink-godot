/*

  ReImagined: Script Daemon (C3-AI). The only door between the daemon and the game.

  The executor in daemon_core.cpp can do nothing to the world except call
  these verbs. None of them takes a server, a file, a password or a person:
  that is what keeps the daemon from playing the game for the player.
  See docs/reimagined/DAEMON.md.

  */

#ifndef _included_reimagined_daemon_host_h
#define _included_reimagined_daemon_host_h

#include <string>
#include <vector>

struct DaemonProgram
{
    std::string name;       // software name as stored in memory, e.g. "Trace_Tracker"
    float       version;
};

struct DaemonRunning
{
    int         pid;
    std::string name;
    float       version;
    double      share;      // fraction of the CPU, 0..1
};

struct DaemonTrace
{
    bool active;            // a trace is running against the player's connection
    bool traced;            // it has finished
    bool imminent;          // two hops or fewer left (what Trace Tracker v1 can tell)
    int  percent;           // 0..100
    int  seconds;           // estimated seconds left
    int  tracker;           // best Trace Tracker version installed, 0 = none
    DaemonTrace () : active ( false ), traced ( false ), imminent ( false ), percent ( 0 ), seconds ( 0 ), tracker ( 0 ) {}
};

struct DaemonHost
{
    virtual ~DaemonHost () {}

    // Installed Script Daemon version: 0 (not installed), 1, 2 or 3.
    virtual int  Tier () = 0;

    // Runnable software in the gateway's memory (every installed version).
    virtual void OwnedSoftware   ( std::vector<DaemonProgram> &out ) = 0;
    virtual void RunningPrograms ( std::vector<DaemonRunning> &out ) = 0;

    // Starts a program exactly as the software menu would. err: why not.
    virtual bool Run  ( const char *name, float version, std::string &err ) = 0;
    virtual bool Stop ( int pid ) = 0;

    virtual bool HoldCpu    ( int pid, double share ) = 0;
    virtual void ReleaseCpu ( int pid ) = 0;

    // (HW) CPU presets saved in the game's presets panel. name "" lists them. 'said' is
    // what the daemon should say (in its voice); false if the preset could not be applied.
    virtual bool CpuPreset    ( const char *name, std::string &said ) { (void) name; said.clear (); return false; }
    virtual void CpuPresetOff () {}

    virtual bool Connected () = 0;
    virtual bool ReconnectLast ( std::string &err ) = 0;                    // the player's last route
    virtual bool ConnectRoute  ( const char *name, std::string &err ) = 0;  // a route the player saved
    virtual bool Disconnect () = 0;

    virtual DaemonTrace Trace () = 0;

    virtual bool        AddNote ( const char *text ) = 0;
    virtual std::string Hint () = 0;        // "" when there is nothing to say
};

#endif
