// ReImagined (F-MAIL): correspondence in the real game. See corresp.h for the rules.

#ifndef _included_reimagined_corresp_game_h
#define _included_reimagined_corresp_game_h

#include <string>

class Message;
class Person;

// Loads data/contacts/*.json. Called from RiStoryInit (before the storylines, which may add more).
void RiCorrespLoadData ();

// Hook in Message::Send. True when the mail was from the player to a contact and
// correspondence took it: the message has then been deleted and must not be delivered.
bool RiCorrespOnSend ( Message *msg );

// Delivers queued mail that is due. Called from RiStoryUpdate.
void RiCorrespUpdate ();

// The Person behind a contact, created on first use (so older saves gain it). NULL without a world.
Person *RiCorrespEnsurePerson ( const std::string &contactid );

// Opens the phone screen: the contact list, or straight into a call from 'contact' ("" for the list).
void RiCorrespOpenPhone ( const std::string &ringingContact );

#endif
