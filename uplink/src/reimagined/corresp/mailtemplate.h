// ReImagined (F-MAIL): {token} expansion for scripted mail, dialogue and story text.
// No engine dependencies, unit tested (ri_corresp_tests).
//
//   {player} {handle}        the player's agent handle          (game resolver)
//   {cast:role}              a storyline cast member's name     (story resolver)
//   {var:name}               a storyline variable               (story resolver)
//   {ip:Server Name}         that server's IP address           (game resolver)
//   {money:12000}            "12,000c"                          (built in)
//   {{                       a literal {
//
// A token nobody resolves is left in the text as it is, so mistakes are visible.

#ifndef _included_reimagined_mailtemplate_h
#define _included_reimagined_mailtemplate_h

#include <string>

// Returns true and fills 'out' if it knows the token (the text between the braces).
typedef bool (*RiTokenFn) ( const std::string &token, std::string &out, void *user );

// Expands with 'fn' first (may be NULL), then the fallback resolver, then the built-ins.
std::string RiTokenExpand ( const std::string &text, RiTokenFn fn = 0, void *user = 0 );

// The game installs one resolver for world tokens ({player}, {ip:...}); tests may install a fake.
void RiTokenSetFallback ( RiTokenFn fn, void *user = 0 );

std::string RiFormatMoney ( long long credits );        // 12000 -> "12,000c"

#endif
