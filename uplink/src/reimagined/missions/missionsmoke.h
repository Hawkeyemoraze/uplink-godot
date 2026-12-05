// ReImagined (D2-c/B6): checks used by the smoke test's "missions" mode.

#ifndef _included_reimagined_missionsmoke_h
#define _included_reimagined_missionsmoke_h

#include <string>

// After a new agent is registered: random contracts, an investigation, a
// timed contract running out, a chain advancing to stage 2 (left open).
bool RiMissionSmokeRun ( std::string &log, std::string &error );

// After the real save -> load: the open chain and its stage came back.
bool RiMissionSmokeCheckAfterLoad ( std::string &error );

#endif
