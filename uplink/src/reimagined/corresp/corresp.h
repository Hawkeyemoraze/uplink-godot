// ReImagined (F-MAIL): correspondence. Contacts who mail the player, answer the
// player's mail and can be phoned. See docs/reimagined/CORRESPONDENCE.md.
//
//   data/contacts/*.json   { "contacts": [...], "dialogues": [...], "mails": [...] }
//   (a storyline file may carry the same three lists; they then belong to that storyline)
//
// This header, corresp.cpp and phonecall.cpp have no engine dependencies (unit
// tested in ri_corresp_tests). corresp_game.cpp implements RiCorrespHost for the
// real game; phone_interface.cpp is the contact list and call screen.

#ifndef _included_reimagined_corresp_h
#define _included_reimagined_corresp_h

#include <stdio.h>

#include <string>
#include <vector>

#include "reimagined/cond/cond.h"
#include "reimagined/corresp/replies.h"
#include "reimagined/data/rijson.h"
#include "reimagined/story/actions.h"

// ---- definitions ---------------------------------------------------------------------

struct RiExpectation
{
    std::string id;
    RiJson      when;           // see replies.h
    RiJson      actions;
    bool        once;
};

struct RiContactCall
{
    RiContactCall () : when ( 0 ) {}
    std::string dialogue;
    RiCond     *when;           // NULL: always
};

struct RiContactDef
{
    RiContactDef () : photo ( 0 ), voice ( 0 ), exclusive ( true ), knownAtStart ( false ), answersCalls ( 0 ) {}

    std::string id;             // "lattice.wren"
    std::string name;           // shown in the contact list
    std::string address;        // the Person's name, e.g. "wren@lattice.net"
    std::string phone;          // number, or "auto"
    int         photo, voice;
    std::string storyline;      // context for {cast:}, {var:} and mission ids
    std::string source;
    bool        exclusive;      // true: every mail from the player is answered here (default reply if nothing matches);
                                // false: unmatched mail goes on to the vanilla handling (internal@Arunmor.net)
    bool        knownAtStart;
    RiCond     *answersCalls;   // NULL: always
    std::vector<RiExpectation> expects;
    RiJson      defaultReply;   // mail spec; null: built-in text
    std::vector<RiContactCall> calls;       // first whose 'when' holds is the dialogue for an outgoing call
    std::string idleLine;       // said when no dialogue applies
};

struct RiDialogueChoice
{
    RiDialogueChoice () : end ( false ), when ( 0 ) {}
    std::string text;
    std::string next;
    bool        end;
    RiJson      actions;
    RiCond     *when;           // NULL: always offered
};

struct RiDialogueLine
{
    RiDialogueLine () : end ( false ) {}
    std::string id;
    std::string say;
    std::string next;           // line id after "Continue" when there are no choices
    bool        end;
    RiJson      actions;        // run when the line is spoken
    std::vector<RiDialogueChoice> choices;
};

struct RiDialogueDef
{
    std::string id;
    std::string contact;        // who speaks (contact id); needed for the "call" action
    std::string storyline;
    std::string source;
    std::vector<RiDialogueLine> lines;
    int LineIndex ( const std::string &lineid ) const;
};

void RiCorrespClearDefs ();
// Adds the "contacts", "dialogues" and "mails" lists of a data file. Entries with the
// same id replace earlier ones; "remove": true deletes. Returns the number of entries added.
int  RiCorrespAddFromJson ( const RiJson &root, const std::string &source, const std::string &storyline = "" );
int  RiContactCount ();
const RiContactDef  *RiContactAt   ( int index );
const RiContactDef  *RiContactFind ( const std::string &id );
const RiContactDef  *RiContactByAddress ( const std::string &address );
const RiDialogueDef *RiDialogueFind ( const std::string &id );
const RiJson        *RiMailTemplateFind ( const std::string &id, std::string *storyline = 0 );
// A contact id, or already an address: the address.
std::string RiContactAddress ( const std::string &idOrAddress );
// Checks references (dialogue ids, line ids, actions). Returns the number of problems.
int  RiCorrespValidate ();


// ---- mail -----------------------------------------------------------------------------

struct RiBuiltMail
{
    RiBuiltMail () : hasAttachment ( false ), attachSize ( 1 ), attachEncrypted ( 0 ), attachProgram ( false ), attachVersion ( 1.0 ) {}
    std::string from;                       // address
    std::string subject, body;
    bool        hasAttachment;
    std::string attachTitle;
    int         attachSize, attachEncrypted;
    bool        attachProgram;
    double      attachVersion;
    std::vector<std::string> links;         // server names or IPs
    std::vector< std::pair<std::string, std::string> > codes;      // server, account name (the host looks up the password)
};

// Builds a mail from a spec: a template id, or an object
//   { "template": "id",                         optional: start from data "mails" entry
//     "from": "lattice.wren", "subject": "...", "body": "..." or [lines],
//     "attach": { "title", "size", "encrypted", "program", "version" },
//     "give_link": "Server" or [..], "give_code": { "server", "account" } or [..],
//     "delay": "+20m" }
// Text is token-expanded with the context. Returns false if there is no sender or text.
bool RiMailBuild ( const RiJson &spec, RiActionContext &ctx, RiBuiltMail &out, long long &delayMinutes );


// ---- host -------------------------------------------------------------------------------

struct RiCorrespHost
{
    virtual ~RiCorrespHost () {}
    virtual long long Now () { return 0; }
    virtual void Deliver ( const RiBuiltMail & ) {}                                  // into the player's inbox
    virtual void Ring ( const RiContactDef &, const std::string & /*dialogue*/ ) {}  // the contact phones the player
    virtual int  PersonStatus ( const std::string & /*address*/ ) { return 0; }       // PERSON_STATUS_*
    virtual std::string Text ( const char * /*key*/, const char *english ) { return english; }   // localized UI / fallback text
};

void RiCorrespSetHost ( RiCorrespHost *host );
RiCorrespHost *RiCorrespGetHost ();


// ---- behaviour ----------------------------------------------------------------------------

// Sends now, or queues when the spec has a delay. Marks the sender as a known contact.
bool RiCorrespSendMail ( const RiJson &spec, RiActionContext &ctx );
void RiCorrespTick ();                                              // delivers queued mail that is due
int  RiCorrespPendingMails ();

// The player sent a mail. Returns true if correspondence handled it (the caller then
// drops the message): the address is a contact and a story mission, an expectation or
// (for exclusive contacts) the default reply took it.
bool RiCorrespOnPlayerMail ( const RiOutgoingMail &mail );

// Other features may look at the player's mail to a contact first (the story engine
// registers its mission replies here). Return true to take the mail.
typedef bool (*RiCorrespMailFn) ( const RiOutgoingMail &mail );
void RiCorrespAddMailHandler ( RiCorrespMailFn fn );

bool RiCorrespKnown      ( const std::string &contact );
void RiCorrespSetKnown   ( const std::string &contact, bool known );
bool RiCorrespIsHostile  ( const std::string &contact );            // a hostile contact stops answering mail and calls
void RiCorrespSetHostile ( const std::string &contact, bool hostile );
// A call the contact wants to have with the player (set by the "call" action until answered).
std::string RiCorrespPendingCall    ( const std::string &contact );
void        RiCorrespSetPendingCall ( const std::string &contact, const std::string &dialogue );

RiActionContext RiCorrespContext ( const std::string &storyline, const std::string &what, const std::string &source );


// ---- save block "CORRESP.state" -------------------------------------------------------

#define RI_CORRESP_SAVE_VERSION 1
void RiCorrespStateReset ();
void RiCorrespStateSave  ( FILE *file );
bool RiCorrespStateLoad  ( FILE *file, int version );

#endif
