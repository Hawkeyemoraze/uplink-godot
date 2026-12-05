// ReImagined (D1-core): internals shared by localization.cpp (core, no game
// dependencies), localization_files.cpp (finds files through the game's archives
// and folders) and the unit tests.

#ifndef _included_reimagined_localization_internal_h
#define _included_reimagined_localization_internal_h

#include <string>
#include <vector>

// Reads the JSON text of locales/<code>.json. origin describes where it came
// from (for log messages). Returns false if there is no such file.
typedef bool (*UtReadLocaleFn)  ( const char *code, std::string &text, std::string &origin );

// Appends the codes of every locale file that can be found.
typedef void (*UtListLocalesFn) ( std::vector<std::string> &codes );

// Saves the chosen locale code (locale.cfg).
typedef void (*UtPersistFn)     ( const char *code );

void UtSetProviders ( UtReadLocaleFn reader, UtListLocalesFn lister, UtPersistFn persist );

// The pseudo-locale transform, exposed for tests.
std::string UtPseudoLocalise ( const char *english );

// Whether the pseudo-locale appears in UtNumLocales()/UtNextLocale().
void UtSetPseudoListed ( bool listed );

// Drops every loaded table and listener (tests only: invalidates UT() results).
void UtResetForTests ();

// Active locale before UtInitialise picked one from config/command line.
extern std::string ut_commandline_locale;

#endif
