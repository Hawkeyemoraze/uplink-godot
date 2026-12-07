// ReImagined (phase 2, mission texts): the contract text of the vanilla mission kinds, from
// data/missiontexts/*.json (base file uplink/content/data/missiontexts/vanilla.json, extracted from
// missiongenerator.cpp by tools/dev/extract-mission-texts.py).
//
// The generators in missiongenerator.cpp still decide everything (targets, payment, difficulty, the
// random choices, with the same rand () calls as before) and still build their own text. Just before
// the mission is posted they hand the values they used to an RiMissionText, which replaces each text
// field that has data:
//
//     RiMissionText ritext ( "steal_single" );
//     ritext.Set ( "payment", payment );               // {payment} in the data text
//     ritext.Pick ( "description", variant );          // which entry of a list the C++ chose (0-based)
//     ritext.Pick ( "encryption", encrypted ? 0 : -1 ); // a part: -1 = leave it out
//     ritext.Apply ( mission );
//
// Fields: description, details, fulldetails, whysomuchmoney, howsecure, whoisthetarget (the last
// three only when the C++ set them). Any other key of a kind is a part, used in a field as {name}.
// A field falls back to the C++ text when it has no data, names an unknown token, or picks a list
// entry that is not there (a mod can reword the entries of a list, not change how many there are).
// RI_MISSIONTEXT_FROM_CODE=1 always uses the C++ text.
//
// Translation: every piece of data text goes through UT ( "missions.text.<kind>.<name>[.<n>]", text )
// before the tokens are filled in, so a locale file can translate whole fields with the same {names}.
// Under a locale other than English, a field whose pieces are all unchanged from the base file and
// that has none of these keys keeps the C++ text, so the older fragment keys (missions.gen.*) and the
// qps pseudo-locale still work. Format: docs/reimagined/MODDING.md ("Mission texts").

#ifndef _included_reimagined_missiontext_h
#define _included_reimagined_missiontext_h

#include <string>
#include <vector>

class Mission;

class RiMissionText
{
public:
    explicit RiMissionText ( const char *kind );

    void Set  ( const char *token, const char *value );
    void Set  ( const char *token, int value );
    void Pick ( const char *name, int index );          // list entry of a field or part; -1 leaves a part out

    // Replaces the mission's text fields that have data (see above). Returns the number replaced.
    int  Apply ( Mission *m );

    // The text a field would get from data, without touching a mission. False (and 'why') when the
    // field would keep the C++ text.
    bool Field ( const char *field, std::string &out, std::string &why ) const;

private:
    std::string kind;
    std::vector< std::pair<std::string, std::string> > tokens;
    std::vector< std::pair<std::string, int> > picks;

    struct State { bool translate, translated, allbase; State () : translate ( true ), translated ( false ), allbase ( true ) {} };
    bool PickOf ( const std::string &name, int &index ) const;
    bool Render ( const std::string &name, int depth, std::string &out, std::string &why, State &st ) const;
    bool Expand ( const std::string &text, int depth, std::string &out, std::string &why, State &st ) const;
};

// RI_MISSIONTEXT_FROM_CODE=1, or a forced mode: -1 = follow the environment, 0 = data, 1 = code
// (the bot's parity check switches inside one process).
bool RiMissionTextFromCode ();
void RiMissionTextForce ( int mode );

// Loads data/missiontexts/ once (later calls return the cached count of kinds). Reload drops the cache.
int  RiMissionTextLoad ();
void RiMissionTextReload ();

// For the bot ("mission texts"): one line per kind with its fields and parts, and the counters of the run.
std::string RiMissionTextReport ();

// Bot: "mission texts [reload | set <kind> <name> <index|-1> <text>]" and "mission text-parity [seeds=N] [kind ...]"
// (missiontext_parity.cpp, docs/reimagined/BOT.md).
std::string RiMissionTextBot ( const std::string &args );
std::string RiMissionTextParity ( const std::string &args );

// For tests: replaces one text of the loaded data (list entry 'index', or the whole value when -1).
// Returns false if the kind or name is not there.
bool RiMissionTextOverride ( const char *kind, const char *name, int index, const char *text );

#endif
