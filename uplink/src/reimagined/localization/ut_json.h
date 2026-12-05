// ReImagined (D1-core): minimal JSON reader for locale files.
//
// Reads one JSON object and flattens it into "dotted.key" -> "UTF-8 string"
// pairs. Nested objects become key prefixes:
//
//     { "mainmenu": { "login": { "newuser": "Neuer Agent" } } }
//  -> mainmenu.login.newuser = "Neuer Agent"
//
// Values must be strings or objects. Numbers, booleans and null are accepted and
// ignored (with a warning), arrays are skipped. \uXXXX escapes (including
// surrogate pairs) are decoded to UTF-8. A UTF-8 byte order mark is skipped.

#ifndef _included_reimagined_ut_json_h
#define _included_reimagined_ut_json_h

#include <string>
#include <vector>
#include <utility>

typedef std::vector< std::pair<std::string, std::string> > UtJsonPairs;

// Returns true on success. On failure, error holds "line N: message".
// Warnings (non-fatal) are appended to warnings, one per entry.
bool UtJsonParseFlat ( const std::string &text, UtJsonPairs &out,
                       std::string &error, std::vector<std::string> *warnings = NULL );

// Escapes a UTF-8 string for writing inside JSON double quotes.
std::string UtJsonEscape ( const std::string &text );

#endif
