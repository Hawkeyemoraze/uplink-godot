/*

  ReImagined: B2 Security v2 system definitions (the JSON files in data/security/).

  A *system* is one kind of security puzzle with its parameters, the
  cracking software that beats it, how it interacts with the trace, and the
  rules that place it on computers. The *kind* names the code that plays it
  ("lightsout", "progression"; more kinds register in code, see
  securityv2.h). Everything else is data, so mods can add systems, retune
  them, move them to other computers or remove them. Format and examples:
  docs/reimagined/SECURITY_V2.md.

  This file has no game dependencies (tests/reimagined uses it directly).

  */

#ifndef _included_reimagined_securitydefs_h
#define _included_reimagined_securitydefs_h

#include <map>
#include <string>
#include <vector>

class RiJson;

#define RI_SECV2_MAX_DIFFICULTY     5

// Placement modes
#define RI_SECV2_MODE_HIGHSECURITY  0       // one more entry on the computer's high-security screen(s)
#define RI_SECV2_MODE_AFTERLOGIN    1       // a gate between the first login screen and what it leads to

struct RiSecPlacement
{
    int computertypes;                      // COMPUTER_TYPE_* bit mask
    std::vector<std::string> companies;     // empty: any company
    std::vector<std::string> excludecompanies;
    int mode;                               // RI_SECV2_MODE_*
    int chance;                             // percent, 0..100
    int difficultymin, difficultymax;       // 1..5

    RiSecPlacement () : computertypes ( 0 ), mode ( RI_SECV2_MODE_HIGHSECURITY ), chance ( 100 ),
                        difficultymin ( 1 ), difficultymax ( 1 ) {}
};

struct RiSecSystemDef
{
    std::string id;                         // key, a-z 0-9 _ - .
    std::string kind;                       // puzzle code, e.g. "lightsout"
    std::string name;                       // caption in the high-security list
    std::string title;                      // subtitle on the puzzle screen
    std::vector<std::string> help;          // instruction lines under the title
    std::vector<std::string> software;      // cracker names that beat this system
    int grantlevel;                         // security level granted in high-security mode (1 = admin)

    // Trace interaction
    bool traceonopen;                       // opening the screen starts a trace (if the computer runs a monitor)
    bool traceontool;                       // running a cracker on it starts a trace (if the computer runs a monitor)
    int  lockoutseconds;                    // a manual lockout brings the next trace hop this much closer
                                            // (and starts a trace if none is running); 0 = no penalty
    int  toolticks;                         // base work per cracking step, divided by the software version

    std::map< std::string, std::vector<double> >      numbers;    // params: number or array per difficulty
    std::map< std::string, std::vector<std::string> > lists;      // params: arrays of strings

    std::vector<RiSecPlacement> placements;

    RiSecSystemDef () : grantlevel ( 1 ), traceonopen ( false ), traceontool ( true ),
                        lockoutseconds ( 15 ), toolticks ( 60 ) {}

    // Numeric parameter for a difficulty (1-based). An array gives one value per
    // difficulty and repeats its last value; a plain number applies to all.
    int Param ( const char *key, int difficulty, int def ) const;
    const std::vector<std::string> *List ( const char *key ) const;
    bool AcceptsSoftware ( const char *softwarename ) const;
};

// Clears every definition (start of a reload, tests).
void RiSecDefsClear ();

// Applies one parsed data file: adds new systems, patches existing ones by id
// ("remove": true deletes, "replace": true starts the entry over). Problems are
// appended to 'warnings' as "source line N: message" and the entry is skipped.
void RiSecDefsApplyFile ( const RiJson &root, const std::string &source, std::vector<std::string> &warnings );

int                   RiSecDefCount ();
const RiSecSystemDef *RiSecDefAt    ( int index );
const RiSecSystemDef *RiSecDefFind  ( const char *id );

// "bank" -> COMPUTER_TYPE_PUBLICBANKSERVER etc.; 0 for an unknown name.
int RiSecComputerTypeFromName ( const std::string &name );

#endif
