// ReImagined (F-MAIL): phone calls as small dialogue trees. No engine dependencies,
// unit tested. The screen (phone_interface.cpp) only draws what this returns.
//
//   { "id": "wren.first_call", "lines": [
//     { "id": "a", "say": "You got my message. Do you want in or not?",
//       "choices": [ { "text": "I'm in.",         "next": "b", "actions": [ { "set_flag": "b3.lattice.joined" } ] },
//                    { "text": "Not interested.", "end": true, "actions": [ { "set_flag": "b3.lattice.refused" } ] } ] },
//     { "id": "b", "say": "Good. Check your mail in an hour.", "end": true } ] }
//
// A line without choices offers "Continue" (to "next", or the following line) or,
// with "end": true or as the last line, "Hang up".

#ifndef _included_reimagined_phonecall_h
#define _included_reimagined_phonecall_h

#include <string>
#include <vector>

#include "reimagined/corresp/corresp.h"

#define RI_CALL_ANSWERED    0
#define RI_CALL_NOANSWER    1       // rings out: contact unknown, hostile, or "answers_calls" is false
#define RI_CALL_CUSTODY     2       // in jail (B8 phone rules)
#define RI_CALL_NOSERVICE   3       // dead: number not in service
#define RI_CALL_NOTHING     4       // answered, but the contact has nothing to say (idle line)

struct RiCallView
{
    bool                     active;
    std::string              contact;       // contact id
    std::string              text;          // what the contact says (expanded)
    std::vector<std::string> choices;       // what the player can answer (expanded); empty when the call is over
    bool                     over;          // only "Hang up" is left
};

// The player phones a contact ('incoming' false) or answers a call from one (true).
// Returns RI_CALL_*; with RI_CALL_ANSWERED or RI_CALL_NOTHING a call is active.
int  RiCallBegin  ( const std::string &contact, bool incoming );
// Starts a specific dialogue (tests, smoke test, "call" action answered).
bool RiCallBeginDialogue ( const std::string &contact, const std::string &dialogue );
bool RiCallActive ();
RiCallView RiCallCurrent ();
// Picks choice 'index' of RiCallCurrent ().choices. Runs its actions and moves on.
void RiCallChoose ( int index );
void RiCallHangUp ();

// Which dialogue an outgoing call to this contact would start now ("" for none).
std::string RiCallDialogueFor ( const RiContactDef &contact );

#endif
