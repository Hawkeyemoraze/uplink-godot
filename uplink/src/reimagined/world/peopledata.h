// ReImagined (phase 2, people): the tables and texts of people and agent generation, from
// data/people/*.json (base file uplink/content/data/people/vanilla.json, extracted from
// worldgenerator.cpp, recordgenerator.cpp, namegenerator.cpp and data.h by tools/dev/extract-people.py).
//
// WorldGenerator::GeneratePerson / GenerateAgent, RecordGenerator::GenerateRecords /
// GenerateRecords_Player and NameGenerator::LoadNames call the hooks below first. The data path keeps
// the C++ logic and draws exactly the same random numbers in the same order; only the tables, texts
// and ranges come from data, so a world is the same either way (tools/ci/people-parity.sh).
//
// Sections ("names", "person", "agent", "social_security", "criminal", "academic", "financial",
// "player") fall back to the C++ one by one when they are missing, removed or invalid (one
// "DATA : people:" warning each). RI_PEOPLE_FROM_CODE=1 uses the C++ everywhere.
// Format: docs/reimagined/MODDING.md ("People and agents").

#ifndef _included_reimagined_peopledata_h
#define _included_reimagined_peopledata_h

#include <string>

class Person;
class Agent;
template <class T> class LList;

// Loads data/people/ (later calls are no-ops until RiPeopleReload). Called from the data start-up.
void RiPeopleLoad ();
void RiPeopleReload ();

// RI_PEOPLE_FROM_CODE=1, or a forced mode: -1 = follow the environment, 0 = data, 1 = code.
bool RiPeopleFromCode ();
void RiPeopleForce ( int mode );

// --- generation hooks (NULL / false: run the C++) ---------------------------------------------

Person *RiPeopleGeneratePerson ();                          // WorldGenerator::GeneratePerson
Agent  *RiPeopleGenerateAgent ();                           // WorldGenerator::GenerateAgent
bool    RiPeopleGenerateRecords ( const char *personname ); // RecordGenerator::GenerateRecords
bool    RiPeopleGeneratePlayerRecords ( const char *playername );   // RecordGenerator::GenerateRecords_Player
// NameGenerator::LoadNames, for an empty list: "forenames", "surnames" or "agent_handles".
// Fills 'list' and returns true, or returns false (and leaves it alone) for the C++ loader.
bool    RiPeopleLoadNames ( const char *which, LList<char *> &list );

// NameGenerator's name lists (its friend): "forenames", "surnames", "agent_handles"; Load = LoadNames.
struct RiPeopleNames
{
    static LList<char *> *List ( const std::string &which );
    static void Load ();
};

// --- bot ---------------------------------------------------------------------------------------

// "people=<sections> from_code=0|1", one line per section (data / code), the build counters.
std::string RiPeopleReport ();
// Bot "world people-parity [seeds=N] [kind ...]" (peopleparity.cpp).
std::string RiPeopleParity ( const std::string &args );
// Bot "world describe-people": every person and every record of every computer (whole-world checks).
std::string RiPeopleDescribeAll ();
// For the parity check: how many people, agents, record sets, player record sets and name lists the
// data path has built since start.
int RiPeopleDataBuilds ();

#endif
