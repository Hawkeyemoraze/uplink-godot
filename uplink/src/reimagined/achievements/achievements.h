// ReImagined (A10): achievements framework. Definitions come from data files
// (data/achievements/*.json, merged by id in layer order, "remove": true drops one);
// unlocks are stored in the profile-wide lifetime stats (key "ach.<id>"), so they
// outlive any agent. This part has no engine dependencies and is unit tested.
//
//   { "format": 1, "achievements": [
//       { "id": "award.backfire", "title": "Backfire", "description": "...", "award": 0 },
//       { "id": "net.connected",  "title": "Well connected", "description": "...",
//         "stat": "a4.connections", "min": 100 } ] }
//
// "award": bit of the plot's special missions bitfield (the 12 Special Awards).
// "stat": a lifetime stat key, unlocked when its value reaches "min".

#ifndef _included_achievements_h
#define _included_achievements_h

#include <string>
#include <vector>

class RiJson;

#define RI_ACH_AWARD    0
#define RI_ACH_STAT     1

struct RiAchDef
{
    std::string id, title, description;
    int         kind;
    int         award;          // RI_ACH_AWARD: bit number 0..31
    std::string key;            // RI_ACH_STAT
    long long   min;
};

void RiAchClear ();
// Adds, patches (same id) or removes ("remove": true) one definition. Returns false and
// fills error if the entry is unusable (it is then skipped).
bool RiAchAddFromJson ( const RiJson &entry, std::string &error );
int  RiAchCount ();
const RiAchDef *RiAchAt ( int index );
const RiAchDef *RiAchFind ( const char *id );

bool RiAchUnlocked ( const char *id );
int  RiAchUnlockedCount ();

// Unlocks every achievement whose condition holds (awardmask: completed special missions).
// Appends the indexes of newly unlocked ones to newly. Returns how many.
int  RiAchEvaluate ( unsigned awardmask, std::vector<int> &newly );

#endif
