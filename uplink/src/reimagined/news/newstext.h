// ReImagined (phase 2, news texts): the text of the news stories NewsGenerator writes (computer hacked,
// computer destroyed, all files stolen, all files deleted, person arrested), from data/newstexts/*.json
// (base file uplink/content/data/newstexts/vanilla.json, extracted from newsgenerator.cpp by
// tools/dev/extract-news-texts.py).
//
// newsgenerator.cpp still decides everything (which story, which variant, with the same rand () calls
// as before) and still builds its own text. Just before the story is posted it hands the values it used
// to an RiNewsText, which replaces the headline and the details when they have data:
//
//     RiNewsText ritext ( "destroyed" );
//     ritext.Set ( "company", comp->companyname.c_str () );   // {company} in the data text
//     ritext.Pick ( "headline", variant );                    // which entry of a list the C++ chose (0-based)
//     ritext.Pick ( "recovery", filesdeleted ? 0 : 1 );
//     ritext.Apply ( news );
//
// Fields: headline, details. Any other key of a kind is a part, used in a field as {name}. A field falls
// back to the C++ text when it has no data, names an unknown token, or picks a list entry that is not
// there (a mod can reword the entries of a list, not change how many there are); a kind with no data
// at all keeps the C++ text with one "DATA :" warning. RI_NEWSTEXT_FROM_CODE=1 always uses the C++ text.
//
// Translation: every piece of data text goes through UT ( "news.text.<kind>.<name>[.<n>]", text ) before
// the tokens are filled in. Under a locale other than English, a field whose pieces are all unchanged
// from the base file and that has none of these keys keeps the C++ text (its world.news.* fragments, qps).
// Format: docs/reimagined/MODDING.md ("News texts").

#ifndef _included_reimagined_newstext_h
#define _included_reimagined_newstext_h

#include <string>
#include <vector>

class News;

class RiNewsText
{
public:
    explicit RiNewsText ( const char *kind );

    void Set  ( const char *token, const char *value );
    void Set  ( const char *token, int value );
    void Pick ( const char *name, int index );          // list entry of a field or part; -1 leaves it empty

    // Replaces the story's headline and details where they have data. Returns the number replaced.
    int  Apply ( News *news );

    // The text a field would get from data, without touching a story. False (and 'why') when the
    // field would keep the C++ text.
    bool Field ( const char *field, std::string &out, std::string &why ) const;

private:
    std::string kind;
    std::vector< std::pair<std::string, std::string> > tokens;
    std::vector< std::pair<std::string, int> > picks;

    struct State { bool translate, translated, allbase, record; State () : translate ( true ), translated ( false ), allbase ( true ), record ( false ) {} };
    bool PickOf ( const std::string &name, int &index ) const;
    bool Render ( const std::string &name, int depth, std::string &out, std::string &why, State &st ) const;
    bool Expand ( const std::string &text, int depth, std::string &out, std::string &why, State &st ) const;
};

// RI_NEWSTEXT_FROM_CODE=1, or a forced mode: -1 = follow the environment, 0 = data, 1 = code
// (the bot's parity check switches inside one process).
bool RiNewsTextFromCode ();
void RiNewsTextForce ( int mode );

// Loads data/newstexts/ once (later calls return the cached count of kinds). Reload drops the cache.
int  RiNewsTextLoad ();
void RiNewsTextReload ();

// For the bot ("news texts"): one line per kind with its fields and parts, and the counters of the run.
std::string RiNewsTextReport ();

// Which list entries (and plain texts) a story has really used from data since the last reset:
// 'unused' lists the ones never used, as kind.name[.n].
void RiNewsTextCoverageReset ();
void RiNewsTextCoverage ( int &used, int &total, std::string &unused );

// Bot: "news texts [reload | set <kind> <name> <index|-1> <text>]" and "news text-parity [seeds=N] [kind ...]"
// (newstext_parity.cpp, docs/reimagined/BOT.md).
std::string RiNewsTextBot ( const std::string &args );
std::string RiNewsTextParity ( const std::string &args );

// For tests: replaces one text of the loaded data (list entry 'index', or the whole value when -1).
// Returns false if the kind or name is not there.
bool RiNewsTextOverride ( const char *kind, const char *name, int index, const char *text );

#endif
