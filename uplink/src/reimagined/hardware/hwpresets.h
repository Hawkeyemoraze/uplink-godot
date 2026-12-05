// ReImagined (HW): CPU presets - named splits of the processor between tools.
//
// Spec: docs/reimagined/design/HW_HARDWARE_OVERHAUL.md section 9. Player guide:
// docs/reimagined/HARDWARE.md, "CPU presets".
//
// A preset remembers, per tool name, the share of the CPU it had. Applying one holds the
// running tools that it names at those shares (the A7 floor and ceiling pins) and lets every
// other tool share what is left; it stays active, so the split is worked out again whenever
// a tool starts or stops. Up to RI_CPU_PRESET_MAX presets, saved with the agent ("HW.presets").
//
// The first half of this header is the store: pure, unit tested (ri_hw_tests). The second
// half is the game side (hwpresets_game.cpp).

#ifndef _included_reimagined_hwpresets_h
#define _included_reimagined_hwpresets_h

#include <stdio.h>
#include <string>
#include <vector>

#define RI_CPU_PRESET_MAX       6
#define RI_CPU_PRESET_NAMELEN   16

struct RiCpuPresetEntry
{
    std::string tool;           // task name, e.g. "Password_Breaker"
    double share;               // 0..1: what all copies of the tool had together
    RiCpuPresetEntry () : share ( 0 ) {}
};

struct RiCpuPreset
{
    std::string name;
    std::vector<RiCpuPresetEntry> entries;
    const RiCpuPresetEntry *Find ( const std::string &tool ) const;
};

// A usable preset name: 1..16 of a-z 0-9 _ -, lower-cased, spaces become '-'. "" if nothing is left.
std::string RiCpuPresetCleanName ( const std::string &typed );

// "Password Breaker 70%, Trace Tracker 20%" (biggest first, at most 'maxtools' tools).
std::string RiCpuPresetSummary ( const RiCpuPreset &p, int maxtools );

class RiCpuPresetStore
{
public:
    std::vector<RiCpuPreset> list;
    int active;                 // index into list, -1 = none (the Task Manager's own split)

    RiCpuPresetStore () : active ( -1 ) {}
    void Clear ();

    int  Find ( const std::string &name ) const;        // by cleaned name; also "1".."6" by position; -1
    // Adds, or replaces the preset of the same name. False if the name is unusable, the
    // preset is empty or the store is full; 'error' says which (English).
    bool Put ( const RiCpuPreset &p, std::string *error );
    bool Remove ( int index );                           // keeps 'active' pointing at the same preset
    std::string FreeName () const;                       // "preset-1" ... the first not taken

    void Save ( FILE *file ) const;
    bool Load ( FILE *file );
};

// One running task as the store sees it.
struct RiCpuTaskView
{
    int pid;
    std::string tool;
    double share;
    RiCpuTaskView () : pid ( 0 ), share ( 0 ) {}
};

// What to do to one task when a preset is applied.
struct RiCpuTaskOrder
{
    int pid;
    bool clear;                 // not in the preset: remove pins, share what is left
    double hold;                // in the preset: hold at this share
    RiCpuTaskOrder () : pid ( 0 ), clear ( true ), hold ( 0 ) {}
};

// Captures the running tasks as a preset (copies of one tool are added up).
RiCpuPreset RiCpuPresetCapture ( const std::string &name, const std::vector<RiCpuTaskView> &tasks );

// Orders for every running task. A tool's share is divided between its copies. When only
// tools of the preset are running their shares are scaled to use the whole CPU (a preset
// saved as 60 / 20 / 20 runs two of them at 75 / 25); when other tools are running too, room
// is kept for them: what the preset leaves, and at least RI_CPU_PRESET_RESERVE each (up to half).
#define RI_CPU_PRESET_RESERVE   0.06        // SVB_STARVE_SHARE: below this a task is starved
std::vector<RiCpuTaskOrder> RiCpuPresetPlan ( const RiCpuPreset &p, const std::vector<RiCpuTaskView> &tasks );

// ---- game side -----------------------------------------------------------------------

const RiCpuPresetStore &RiHwPresets ();
bool RiHwPresetsAllowed ();                                              // needs a Task Manager Scheduler (tier 1)
bool RiHwPresetSave   ( const std::string &name, std::string *error );   // the current split; error is localized
bool RiHwPresetApply  ( const std::string &name, std::string *error );   // by name or number
bool RiHwPresetDelete ( const std::string &name );
void RiHwPresetOff ();                                                   // back to the Task Manager's own split
void RiHwPresetPanelToggle ();

#endif
