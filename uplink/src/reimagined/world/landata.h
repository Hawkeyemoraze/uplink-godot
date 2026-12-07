// ReImagined (phase 2, random LANs): the random LAN every company gets, from data/lantemplates/*.json.
//
//   computers  the LAN computer (name, trace, security, files, logs, admin account, difficulty by size)
//   systems    one entry per LAN system type (router, hub, terminal, ...): its screens and texts
//   layouts    the cluster shapes (level0 ... level4) and what each difficulty adds (router, main server)
//
// Each C++ function of LanGenerator (GenerateLAN, GenerateLANCluster, GenerateLAN_Level<N>Cluster,
// Generate<System>) and WorldGenerator::GenerateLAN first calls the matching hook below; when it returns
// true (non-NULL) the data built it and the C++ returns at once. The builder draws random numbers in
// exactly the order the C++ did, so a world is the same either way (tools/ci/lan-parity.sh). A missing,
// removed or disabled entry falls back to its C++ function with one "DATA :" warning; RI_LANS_FROM_CODE=1
// uses the C++ for everything. Format: docs/reimagined/MODDING.md, "Random LANs".

#ifndef _included_reimagined_landata_h
#define _included_reimagined_landata_h

#include <stddef.h>
#include <string>

class Computer;
class LanComputer;
class LanCluster;
template <class T> class LList;

// Loads data/lantemplates/ (called from RiWorldDataLoad).
void RiLanDataLoad ();

// LanGenerator::GenerateLAN: the whole LAN computer (entry "random" of "computers").
Computer *RiLanBuildLan ( const char *company, int difficulty );
// WorldGenerator::GenerateLAN: the difficulty for a company of this size ("difficulty_by_size").
bool RiLanDifficultyForSize ( int size, int &difficulty );
// LanGenerator::GenerateLANCluster: layout "difficulty<N>" into a new cluster, merged into comp.
bool RiLanBuildRoot ( LanComputer *comp, int difficulty );
// LanGenerator::GenerateLAN_Level<N>Cluster: layout "level<N>" into 'cluster' with this box.
bool RiLanBuildLayout ( const char *id, LanComputer *comp, LanCluster *cluster, LList <int> *usedRadioFrequencies,
                        int x, int y, int width, int height );
// LanGenerator::Generate<System>: the system's screens and LAN system. 'phone' (may be NULL): a dial-up
// number to use if it starts with '0', and gets the number used (modems).
bool RiLanBuildSystem ( const char *id, LanComputer *comp, LanCluster *cluster, int x, int y, int security,
                        char *phone, size_t phonesize, int &index );

// Parity check: 1 forces the C++ everywhere, 0 the data, -1 normal (RI_LANS_FROM_CODE).
void RiLanForce ( int mode );
// "lans from_code=0|1 computers=N systems=N layouts=N", then one line per entry: "lan[<part>:<id>] data=N code=N".
std::string RiLanReport ();
// How many times the data path built anything (every part), for the parity check.
int RiLanDataBuilds ();
// "layout id -> variant -> times chosen" as lines "variant[<layout>] <i>=<n> ...", for coverage.
std::string RiLanVariantReport ();
void RiLanResetVariants ();
// Bot "world lan-parity [seeds=N] [part ...]" (lanparity.cpp).
std::string RiLanParity ( const std::string &args );

#endif
