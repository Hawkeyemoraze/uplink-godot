// ReImagined (HW): modern hardware model - pure rules, no game dependencies (unit tested).
//
// Spec: docs/reimagined/design/HW_HARDWARE_OVERHAUL.md. Player guide: docs/reimagined/HARDWARE.md.
//
// Parts are ordinary hardware rows (data/hardware/*.json) with a "spec" object; the rules and
// the gateway platforms come from data/hwmodel/*.json. RiHwModel holds both, parsed from RiJson
// so the tests can load the shipped files. The game side (reimagined/hardware/hwgame.cpp) asks
// this model what the player's gateway can do.

#ifndef _included_reimagined_hwmodel_h
#define _included_reimagined_hwmodel_h

#include <map>
#include <string>
#include <vector>

class RiJson;

// Hardware types (GATEWAYUPGRADETYPE_*). 1..8 are the original ones plus A7 and C1.
#define RI_HW_TYPE_CPU      1
#define RI_HW_TYPE_GPU      9
#define RI_HW_TYPE_RAM      10
#define RI_HW_TYPE_STORAGE  11      // drive technology (SSD, NVMe); the Gq banks themselves stay type 4 "memory"
#define RI_HW_TYPE_COOLING  3       // the original (never sold) cooling and power types, real since the running-cost pass
#define RI_HW_TYPE_PSU      6

enum RiHwPartKind { RI_HW_OTHER = 0, RI_HW_CPU, RI_HW_GPU, RI_HW_RAM, RI_HW_STORAGE, RI_HW_COOLING, RI_HW_PSU };

struct RiHwPart
{
    std::string name;
    RiHwPartKind kind;
    int    value;           // row "value": CPU rating, GPU cracking power, GB of one RAM stick, drive speed x10,
                            // watts a cooler can remove, watts a power supply delivers
    int    cost;
    bool   legacy;          // old "CPU ( n Ghz )" rows: never sold, replaced on load
    // CPU
    std::string socket;
    int    cores, threads;
    double ghz, ipc;
    // GPU
    int    vram;
    // RAM
    int    gen, mts;
    // power
    int    watts;           // CPU, GPU: draw at full load
    int    upkeep;          // cooling: credits a day to keep it running

    RiHwPart () : kind ( RI_HW_OTHER ), value ( 0 ), cost ( 0 ), legacy ( false ), cores ( 0 ), threads ( 0 ),
                  ghz ( 0 ), ipc ( 0 ), vram ( 0 ), gen ( 0 ), mts ( 0 ), watts ( 0 ), upkeep ( 0 ) {}
};

struct RiHwPlatform
{
    std::string name;
    std::vector<std::string> sockets;
    int ramgen;             // the one DDR generation this gateway takes (0 = any)
    int ramslots;           // RAM sticks it holds
    int gpuslots;           // 0 = one per two CPU slots, at least 1
    RiHwPlatform () : ramgen ( 4 ), ramslots ( 4 ), gpuslots ( 0 ) {}
};

struct RiHwTool
{
    std::string cls;        // thread class name
    bool gpu;
    RiHwTool () : gpu ( false ) {}
};

struct RiHwRules
{
    double corerate;        // per GHz x IPC
    double smt;
    double rambasemts, ramexp;
    double rambasegb, ramslotsperdoubling;
    int    ramminbonus;
    std::string defaultclass;
    double copynet;         // share of a download's time that is the network (the rest is the drive)
    // power and heat
    double basewatts;       // board, drives, RAM: always drawn
    double idleshare;       // share of a CPU's or GPU's watts drawn when it has nothing to do
    double stockcooling;    // watts the cooler every gateway comes with removes
    double stockpsu;        // watts the power supply every gateway comes with delivers
    double kwhcost;         // credits per kWh
    double freekwh;         // kWh a day included in the gateway rental
    double throttlemin;     // an overheating gateway never runs slower than this
    double throttledelay;   // game seconds over the cooler's capacity before it slows down
    RiHwRules () : corerate ( 4.4118 ), smt ( 0.25 ), rambasemts ( 1333 ), ramexp ( 0.15 ), rambasegb ( 8 ),
                   ramslotsperdoubling ( 2 ), ramminbonus ( -2 ), defaultclass ( "light" ), copynet ( 0.7 ),
                   basewatts ( 15 ), idleshare ( 0.2 ), stockcooling ( 200 ), stockpsu ( 450 ), kwhcost ( 20 ),
                   freekwh ( 2 ), throttlemin ( 0.4 ), throttledelay ( 60 ) {}
};

// What the gateway's installed parts add up to.
struct RiHwRig
{
    double cputotal;            // sum of CPU totals x RAM factor ("CPU rating")
    double ramfactor;
    int    cores, threads;
    double gputotal;            // cracking power of all graphics cards
    int    ramgb;               // all sticks together
    int    ramsticks;
    int    rammts;              // speed of the sticks (the slowest, if a save ever mixes them)
    int    rambonus;            // extra programs from RAM
    double storage;             // drive speed factor: 1.0 = hard disk (no drive item installed)
    std::vector<double> slots;  // core slots, best first (already x RAM factor)
    double cpuwatts, gpuwatts;  // full-load draw of the processors / the graphics cards
    double cooling;             // watts the cooler removes (the stock cooler if none is fitted)
    double psu;                 // watts the power supply delivers (the stock one if none is fitted)
    int    upkeep;              // cooling upkeep, credits a day
    RiHwRig () : cputotal ( 0 ), ramfactor ( 1 ), cores ( 0 ), threads ( 0 ), gputotal ( 0 ), ramgb ( 0 ), ramsticks ( 0 ), rammts ( 0 ), rambonus ( 0 ), storage ( 1.0 ),
                 cpuwatts ( 0 ), gpuwatts ( 0 ), cooling ( 0 ), psu ( 0 ), upkeep ( 0 ) {}
};

class RiHwModel
{
public:
    RiHwRules rules;
    std::map<std::string, int> classes;        // class -> slots
    std::map<std::string, RiHwTool> tools;
    std::vector<RiHwPlatform> platforms;       // [0] is "default" if present
    std::vector<RiHwPart> parts;

    void Clear ();

    // Loading. A hardware file is { "hardware": [ rows ] }; a model file has rules/classes/
    // tools/platforms. Both merge by name in call order. Problems go to 'warnings'.
    void AddHardwareFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings );
    void AddModelFile    ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings );

    const RiHwPart     *FindPart     ( const std::string &name ) const;
    const RiHwPlatform &PlatformFor  ( const std::string &gatewayname ) const;    // never fails

    // CPU arithmetic
    double CoreRate ( const RiHwPart &cpu ) const;
    double CpuTotal ( const RiHwPart &cpu ) const;          // a legacy row: its value
    double RamFactor ( int mts ) const;                     // 0: 1.0
    int    RamBonus  ( int gb ) const;

    // Builds the rig from installed part names (unknown names are ignored).
    RiHwRig Rig ( const std::vector<std::string> &installed ) const;

    // Tools
    int    ToolSlots ( const std::string &tool ) const;
    bool   ToolUsesGpu ( const std::string &tool ) const;
    double ToolCap ( const RiHwRig &rig, const std::string &tool ) const;      // CPU rate one copy can use

    // Storage and bandwidth. 'baseticks' is what the original game charged for the whole job
    // at 1 Gq/s (TICKSREQUIRED_COPY x size). A download waits on the network for 'copynet'
    // of that and on the drive for the rest; a local copy, a local delete or a defrag waits
    // on the drive only. With a hard disk and the 1 Gq/s modem both equal the original.
    int CopyTicks  ( int baseticks, int bandwidth, double storage, bool remote ) const;
    int LocalTicks ( int baseticks, double storage ) const;

    // Power and heat. Loads are 0..1: the share of the processors in use, and whether the
    // graphics cards are working. Draw is in watts.
    double Draw     ( const RiHwRig &rig, double cpuload, double gpuload ) const;
    double FullDraw ( const RiHwRig &rig ) const { return Draw ( rig, 1.0, 1.0 ); }
    // Speed factor of a rig that has been drawing 'draw' for longer than the delay: 1.0 while
    // the cooler keeps up, otherwise cooling / draw (never below throttle_min).
    double Throttle ( const RiHwRig &rig, double draw ) const;
    // Credits for 'wh' watt-hours used over 'days' game days: energy above the free
    // allowance, plus the cooler's upkeep.
    int    Bill     ( const RiHwRig &rig, double wh, double days ) const;
    // What the gateway holds after the engineer fits 'part': a processor or graphics card
    // takes a free slot or replaces the weakest; a drive, cooler or power supply replaces
    // the one installed. (RAM: see AddRam.)
    std::vector<std::string> AfterInstall ( const std::vector<std::string> &installed, const RiHwPart &part,
                                            const RiHwPlatform &p, int maxcpus ) const;
    // Fits the smallest power supply (and, if 'cooling', cooler) that covers the rig at
    // full load, replacing a smaller one. Used once for gateways built before power
    // mattered. Returns true if anything changed.
    bool   PowerFit ( std::vector<std::string> &installed, bool cooling,
                      std::vector<std::string> *added, std::vector<std::string> *removed ) const;

    // Compatibility. 'reason' gets a short English reason (the game localises the frame).
    bool   Fits ( const RiHwPart &part, const RiHwPlatform &p, std::string *reason ) const;
    int    GpuSlots ( const RiHwPlatform &p, int maxcpus ) const;

    // Old saves and gateway changes
    const RiHwPart *LegacyReplacement ( int legacyghz, const RiHwPlatform &p ) const;
    const RiHwPart *DefaultRam        ( const RiHwPlatform &p, int gatewaycost ) const;    // the stick; two are fitted if there is room

    // RAM sticks. Adding a stick: it must be the gateway's generation. If it matches the
    // installed sticks' speed it takes a free slot, or replaces the smallest stick when the
    // slots are full (refused if it is not bigger). A stick of another speed replaces the
    // whole set (sticks must all match). Returns false + reason if refused; otherwise
    // 'installed' is updated and 'removed' lists the sticks taken out.
    bool AddRam ( std::vector<std::string> &installed, const RiHwPart &stick, const RiHwPlatform &p,
                  std::vector<std::string> *removed, std::string *reason ) const;
    const RiHwPart *CheapestCpu       ( const RiHwPlatform &p ) const;
};

// Given the installed part names on a gateway, returns the names it should have instead:
// legacy CPUs replaced (count chosen to keep the total), CPUs/GPUs/RAM that do not fit the
// platform removed, too many GPUs trimmed (weakest first), RAM sticks reduced to one speed
// and to the slot count (smallest go first), missing CPU or RAM supplied.
// 'removed' and 'added' list what changed (for the mail). Pure; idempotent.
struct RiHwFixResult
{
    std::vector<std::string> installed;
    std::vector<std::string> removed;
    std::vector<std::string> added;
    bool changed;
    RiHwFixResult () : changed ( false ) {}
};

RiHwFixResult RiHwFixGateway ( const RiHwModel &m, const std::vector<std::string> &installed,
                               const std::string &gatewayname, int maxcpus, int gatewaycost );

// Splits GPU power between running GPU tools: returns the bonus rate for each entry of
// 'tools' (0 for non-GPU tools). Equal split.
std::vector<double> RiHwGpuSplit ( const RiHwModel &m, const RiHwRig &rig, const std::vector<std::string> &tools );

#endif
